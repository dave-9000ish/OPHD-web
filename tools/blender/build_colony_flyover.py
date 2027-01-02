#!/usr/bin/env python3
"""30-second one-take Martian Colony Flyover (Surface -> Air Shaft Dive -> Underground Cavern).

Uses OutpostHD's real procedural 3D assets exported by tools/blender/export_colony_assets.py
and auto-enables discrete AMD HIP GPU rendering via tools/blender/iso_studio.py.

CLI usage (after `--`):
  ./tools/blender/blender_gpu.sh --background --python tools/blender/build_colony_flyover.py -- --keyframes-only
  ./tools/blender/blender_gpu.sh --background --python tools/blender/build_colony_flyover.py -- --start 1 --end 720
"""

from __future__ import annotations

import argparse
import math
import random
import re
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso  # noqa: E402

REPO_ROOT = SCRIPT_DIR.parent.parent
ASSETS_DIR = REPO_ROOT / ".build" / "colony_assets"
FLYOVER_DIR = REPO_ROOT / ".build" / "colony_flyover"
KEYFRAMES_DIR = FLYOVER_DIR / "keyframes"
FRAMES_DIR = FLYOVER_DIR / "frames"
DIORAMA_BLEND = FLYOVER_DIR / "colony_diorama.blend"

FPS = 24
TOTAL_FRAMES = 720  # 30.0 seconds

# Exact world center of surface Air Shaft (2, 1) circular intake fan pit (-0.26, -0.26 local)
SHAFT_X = 1.74
SHAFT_Y = 0.74
SHAFT_R = 0.175
UG_Z = -4.0


def _base_name(name: str) -> str:
    return re.sub(r"\.\d{3}$", "", name)


def _smoothstep(edge0: float, edge1: float, x: float) -> float:
    t = max(0.0, min(1.0, (x - edge0) / max(1e-6, edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def _eval_timed_catmull_rom(keys: list[tuple[float, tuple[float, float, float]]], frame: float) -> Vector:
    """Evaluate a smooth non-uniform Catmull-Rom curve over (frame, xyz) waypoints."""
    if frame <= keys[0][0]:
        return Vector(keys[0][1])
    if frame >= keys[-1][0]:
        return Vector(keys[-1][1])
    n = len(keys)
    i = 0
    for idx in range(n - 1):
        if keys[idx][0] <= frame <= keys[idx + 1][0]:
            i = idx
            break
    t0, p0 = keys[max(0, i - 1)][0], Vector(keys[max(0, i - 1)][1])
    t1, p1 = keys[i][0], Vector(keys[i][1])
    t2, p2 = keys[i + 1][0], Vector(keys[i + 1][1])
    t3, p3 = keys[min(n - 1, i + 2)][0], Vector(keys[min(n - 1, i + 2)][1])

    dt = max(1e-6, t2 - t1)
    u = (frame - t1) / dt
    # Clamp tangents gently to avoid overshoot on tight shaft entry/exit bends
    m1 = (p2 - p0) / max(1e-6, t2 - t0) * dt if i > 0 else (p2 - p1)
    m2 = (p3 - p1) / max(1e-6, t3 - t1) * dt if (i + 2) < n else (p2 - p1)
    # Hermite basis
    u2 = u * u
    u3 = u2 * u
    h00 = 2.0 * u3 - 3.0 * u2 + 1.0
    h10 = u3 - 2.0 * u2 + u
    h01 = -2.0 * u3 + 3.0 * u2
    h11 = u3 - u2
    return h00 * p1 + h10 * m1 + h01 * p2 + h11 * m2


def _eval_timed_scalar(keys: list[tuple[float, float]], frame: float) -> float:
    if frame <= keys[0][0]:
        return keys[0][1]
    if frame >= keys[-1][0]:
        return keys[-1][1]
    for i in range(len(keys) - 1):
        t0, v0 = keys[i]
        t1, v1 = keys[i + 1]
        if t0 <= frame <= t1:
            u = _smoothstep(t0, t1, frame)
            return v0 + (v1 - v0) * u
    return keys[-1][1]


def _hash2(ix: int, iy: int) -> float:
    v = math.sin(ix * 127.1 + iy * 311.7) * 43758.5453123
    return v - math.floor(v)


def _vnoise(x: float, y: float) -> float:
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    ux = fx * fx * (3.0 - 2.0 * fx)
    uy = fy * fy * (3.0 - 2.0 * fy)
    a = _hash2(ix, iy)
    b = _hash2(ix + 1, iy)
    c = _hash2(ix, iy + 1)
    d = _hash2(ix + 1, iy + 1)
    return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy


def _fbm(x: float, y: float, octaves: int = 5) -> float:
    val = 0.0
    amp = 0.5
    freq = 1.0
    for _ in range(octaves):
        val += amp * _vnoise(x * freq, y * freq)
        freq *= 2.05
        amp *= 0.48
    return val


def _terrain_height(x: float, y: float) -> float:
    """Strictly flat z=-0.002 basin inside colony; low sculpted distant mesas."""
    dx = max(0.0, -4.5 - x, x - 5.5)
    dy = max(0.0, -4.5 - y, y - 4.5)
    dist = math.hypot(dx, dy)
    if dist <= 0.0:
        return -0.002

    blend = _smoothstep(0.0, 7.5, dist)
    far_blend = _smoothstep(5.5, 24.0, dist)

    n_low = _fbm(x * 0.14 + 3.1, y * 0.14 - 1.7, octaves=4)
    n_ridge = abs(_fbm(x * 0.075 - 5.4, y * 0.075 + 2.8, octaves=5) * 2.0 - 1.0)
    ridged = (1.0 - n_ridge) ** 2.2

    raw_h = n_low * 0.55 + ridged * 2.4 * far_blend
    terrace = math.floor(raw_h * 1.1) / 1.1
    terraced = raw_h * 0.68 + terrace * 0.32

    cdx, cdy = x + 14.0, y - 24.0
    cr = math.hypot(cdx, cdy)
    crater_rim = 1.6 * math.exp(-((cr - 9.5) / 3.4) ** 2)
    crater_bowl = -0.9 * math.exp(-((cr) / 7.2) ** 2)
    h = terraced + max(0.0, crater_rim + crater_bowl)

    se_mask = _smoothstep(-1.0, 5.0, x) * _smoothstep(1.5, -5.5, y)
    s_mask = _smoothstep(-2.0, -9.0, y) * _smoothstep(-6.0, 2.0, x)
    fg_atten = 1.0 - 0.88 * max(se_mask, s_mask * 0.85)
    bg_boost = 0.70 + 0.45 * _smoothstep(4.0, 22.0, y)
    return -0.002 + h * blend * fg_atten * bg_boost


def _cavern_ceil_z(x: float, y: float) -> float:
    """Smooth vaulted basalt dome ceiling arching cleanly over the underground city."""
    sx = abs(x) / 6.2
    sy = abs(y) / 5.2
    s = min(1.0, math.hypot(sx * 0.88, sy * 0.88) ** 1.15)
    base_h = 2.08 * math.sqrt(max(0.0, 1.0 - s * s * 0.96))
    # Subtle craggy rock strata displacement (kept small near shaft opening)
    shaft_d = math.hypot(x - SHAFT_X, y - SHAFT_Y)
    rock_fade = _smoothstep(0.45, 1.4, shaft_d)
    crag = (_fbm(x * 0.75 + 4.3, y * 0.75 - 2.1, octaves=4) - 0.5) * 0.28 * rock_fade
    return (UG_Z - 0.02) + base_h + crag


def _make_dense_axis(vmin: float, vmax: float, count: int, center: float, half_span: float, fine_step: float) -> list[float]:
    """Uniform axis with fine subdivision inserted around a circular cutout center."""
    pts = [vmin + (vmax - vmin) * (i / float(count)) for i in range(count + 1)]
    pts = [p for p in pts if abs(p - center) > half_span]
    k = -half_span
    while k <= half_span + 1e-6:
        pts.append(center + k)
        k += fine_step
    pts.sort()
    dedup = [pts[0]]
    for p in pts[1:]:
        if p - dedup[-1] > 1e-4:
            dedup.append(p)
    return dedup


def _make_martian_regolith_mat() -> bpy.types.Material:
    mat = bpy.data.materials.new("mat_mars_regolith")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    geom = nt.nodes.new("ShaderNodeNewGeometry")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")

    n_macro = nt.nodes.new("ShaderNodeTexNoise")
    n_macro.inputs["Scale"].default_value = 0.28
    n_macro.inputs["Detail"].default_value = 8.0
    n_macro.inputs["Roughness"].default_value = 0.65

    n_rip = nt.nodes.new("ShaderNodeTexNoise")
    n_rip.inputs["Scale"].default_value = 2.6
    n_rip.inputs["Detail"].default_value = 10.0
    n_rip.inputs["Roughness"].default_value = 0.72

    n_micro = nt.nodes.new("ShaderNodeTexNoise")
    n_micro.inputs["Scale"].default_value = 16.0
    n_micro.inputs["Detail"].default_value = 8.0
    n_micro.inputs["Roughness"].default_value = 0.75

    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = 3.8

    mix_n = nt.nodes.new("ShaderNodeMix")
    mix_n.data_type = "FLOAT"
    mix_n.inputs["Factor"].default_value = 0.42
    f_in = [i for i in mix_n.inputs if i.type == "VALUE"]
    f_out = [o for o in mix_n.outputs if o.type == "VALUE"][0]

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    elems = ramp.color_ramp.elements
    elems[0].position = 0.22
    elems[0].color = (0.11, 0.042, 0.022, 1.0)
    elems[1].position = 0.78
    elems[1].color = (0.42, 0.165, 0.072, 1.0)
    mid = ramp.color_ramp.elements.new(0.50)
    mid.color = (0.25, 0.095, 0.042, 1.0)

    h_map = nt.nodes.new("ShaderNodeMapRange")
    h_map.clamp = True
    h_map.inputs["From Min"].default_value = 0.35
    h_map.inputs["From Max"].default_value = 3.5
    h_map.inputs["To Min"].default_value = 0.0
    h_map.inputs["To Max"].default_value = 0.42

    mix_rock = nt.nodes.new("ShaderNodeMix")
    mix_rock.data_type = "RGBA"
    mix_rock.blend_type = "MIX"
    r_in = [i for i in mix_rock.inputs if i.type == "RGBA"]
    r_out = [o for o in mix_rock.outputs if o.type == "RGBA"][0]
    r_in[1].default_value = (0.13, 0.055, 0.036, 1.0)

    basin_map = nt.nodes.new("ShaderNodeMapRange")
    basin_map.clamp = True
    basin_map.inputs["From Min"].default_value = 0.0
    basin_map.inputs["From Max"].default_value = 0.18
    basin_map.inputs["To Min"].default_value = 0.24
    basin_map.inputs["To Max"].default_value = 0.0

    mix_basin = nt.nodes.new("ShaderNodeMix")
    mix_basin.data_type = "RGBA"
    mix_basin.blend_type = "MULTIPLY"
    b_in = [i for i in mix_basin.inputs if i.type == "RGBA"]
    b_out = [o for o in mix_basin.outputs if o.type == "RGBA"][0]
    b_in[1].default_value = (0.68, 0.62, 0.56, 1.0)

    bump1 = nt.nodes.new("ShaderNodeBump")
    bump1.inputs["Strength"].default_value = 0.28
    bump1.inputs["Distance"].default_value = 0.05
    bump2 = nt.nodes.new("ShaderNodeBump")
    bump2.inputs["Strength"].default_value = 0.22
    bump2.inputs["Distance"].default_value = 0.02

    bsdf.inputs["Roughness"].default_value = 0.90
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.25

    nt.links.new(geom.outputs["Position"], n_macro.inputs["Vector"])
    nt.links.new(geom.outputs["Position"], n_rip.inputs["Vector"])
    nt.links.new(geom.outputs["Position"], n_micro.inputs["Vector"])
    nt.links.new(geom.outputs["Position"], vor.inputs["Vector"])
    nt.links.new(geom.outputs["Position"], sep.inputs["Vector"])

    nt.links.new(n_macro.outputs["Fac"], f_in[1])
    nt.links.new(n_rip.outputs["Fac"], f_in[2])
    nt.links.new(f_out, ramp.inputs["Fac"])

    nt.links.new(sep.outputs["Z"], h_map.inputs["Value"])
    nt.links.new(h_map.outputs["Result"], mix_rock.inputs["Factor"])
    nt.links.new(ramp.outputs["Color"], r_in[0])
    nt.links.new(r_out, b_in[0])

    nt.links.new(sep.outputs["Z"], basin_map.inputs["Value"])
    nt.links.new(basin_map.outputs["Result"], mix_basin.inputs["Factor"])
    nt.links.new(b_out, bsdf.inputs["Base Color"])

    nt.links.new(n_micro.outputs["Fac"], bump1.inputs["Height"])
    nt.links.new(vor.outputs["Distance"], bump2.inputs["Height"])
    nt.links.new(bump1.outputs["Normal"], bump2.inputs["Normal"])
    nt.links.new(bump2.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def _make_basalt_cavern_mat(name: str = "mat_cavern_basalt", floor: bool = False) -> bpy.types.Material:
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    geom = nt.nodes.new("ShaderNodeNewGeometry")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 3.2 if floor else 1.8
    noise.inputs["Detail"].default_value = 9.0
    noise.inputs["Roughness"].default_value = 0.72

    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = 4.6 if floor else 2.2

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    if floor:
        ramp.color_ramp.elements[0].position = 0.22
        ramp.color_ramp.elements[0].color = (0.048, 0.036, 0.032, 1.0)
        ramp.color_ramp.elements[1].position = 0.78
        ramp.color_ramp.elements[1].color = (0.145, 0.088, 0.062, 1.0)
    else:
        ramp.color_ramp.elements[0].position = 0.22
        ramp.color_ramp.elements[0].color = (0.055, 0.034, 0.026, 1.0)
        ramp.color_ramp.elements[1].position = 0.78
        ramp.color_ramp.elements[1].color = (0.195, 0.098, 0.062, 1.0)

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.28 if floor else 0.44
    bump.inputs["Distance"].default_value = 0.035

    bsdf.inputs["Roughness"].default_value = 0.88 if floor else 0.92
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.30

    nt.links.new(geom.outputs["Position"], noise.inputs["Vector"])
    nt.links.new(geom.outputs["Position"], vor.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(vor.outputs["Distance"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def _make_boulder_mat() -> bpy.types.Material:
    mat = bpy.data.materials.new("mat_mars_boulder")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    geom = nt.nodes.new("ShaderNodeNewGeometry")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 9.0
    noise.inputs["Detail"].default_value = 8.0
    noise.inputs["Roughness"].default_value = 0.72
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.25
    ramp.color_ramp.elements[0].color = (0.10, 0.045, 0.028, 1.0)
    ramp.color_ramp.elements[1].position = 0.78
    ramp.color_ramp.elements[1].color = (0.28, 0.125, 0.064, 1.0)
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.34
    bump.inputs["Distance"].default_value = 0.02
    bsdf.inputs["Roughness"].default_value = 0.88
    nt.links.new(geom.outputs["Position"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def _add_flat_boulder(name: str, loc: tuple[float, float, float], rx: float, ry: float, rz: float, yaw: float, seed_a: float, mat: bpy.types.Material) -> bpy.types.Object:
    bm_b = bmesh.new()
    bmesh.ops.create_icosphere(bm_b, subdivisions=2, radius=1.0)
    for vert in bm_b.verts:
        nx_v, ny_v, nz_v = vert.co.x, vert.co.y, vert.co.z
        facet = 0.84 + 0.24 * math.sin(nx_v * 2.9 + seed_a) * math.cos(ny_v * 3.1 - seed_a)
        z_flat = min(nz_v, 0.62) if nz_v > 0 else max(nz_v, -0.55)
        vert.co = Vector((nx_v * rx * facet, ny_v * ry * facet, z_flat * rz * facet))
    bmesh.ops.recalc_face_normals(bm_b, faces=bm_b.faces)
    m_b = bpy.data.meshes.new(f"{name}_Mesh")
    bm_b.to_mesh(m_b)
    bm_b.free()
    b_obj = bpy.data.objects.new(name, m_b)
    b_obj.location = loc
    b_obj.rotation_euler = (0.04 * math.sin(seed_a), 0.04 * math.cos(seed_a), yaw)
    b_obj.data.materials.append(mat)
    bpy.context.scene.collection.objects.link(b_obj)
    return b_obj


def _build_terrain_and_boulders() -> None:
    xs = _make_dense_axis(-42.0, 28.0, 140, SHAFT_X, 0.30, 0.05)
    ys = _make_dense_axis(-22.0, 44.0, 140, SHAFT_Y, 0.30, 0.05)

    bm = bmesh.new()
    grid = []
    for y in ys:
        row = []
        for x in xs:
            row.append(bm.verts.new((x, y, _terrain_height(x, y))))
        grid.append(row)

    for j in range(len(ys) - 1):
        for i in range(len(xs) - 1):
            cx = 0.5 * (xs[i] + xs[i + 1])
            cy = 0.5 * (ys[j] + ys[j + 1])
            # Punch clean circular opening right inside the Air Shaft collar
            if math.hypot(cx - SHAFT_X, cy - SHAFT_Y) < 0.168:
                continue
            bm.faces.new((grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new("MarsTerrainMesh")
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True

    obj = bpy.data.objects.new("MarsTerrain", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(_make_martian_regolith_mat())

    boulder_mat = _make_boulder_mat()
    rng = random.Random(202701)
    candidate_zones = [
        (-4.8, -0.5, 12),
        (0.0, -3.4, 10),
        (5.4, 0.8, 12),
        (-1.5, 5.2, 14),
    ]
    b_idx = 0
    for zx, zy, count in candidate_zones:
        for _ in range(count):
            px = zx + rng.uniform(-3.6, 3.6)
            py = zy + rng.uniform(-1.6, 1.6)
            if -3.6 < px < 3.6 and -2.35 < py < 3.55:
                continue
            if -2.8 < px < 2.8 and -4.0 < py < -2.1:
                continue
            if 3.2 < px < 4.7 and -0.7 < py < 0.7:
                continue
            if -2.6 < px < -0.5 and -3.6 < py < -2.4:
                continue
            rx = rng.uniform(0.08, 0.30)
            ry = rx * rng.uniform(0.68, 1.25)
            rz = rx * rng.uniform(0.28, 0.54)
            _add_flat_boulder(
                f"MarsBoulder_{b_idx:02d}",
                (px, py, _terrain_height(px, py) + rz * 0.14),
                rx, ry, rz,
                rng.uniform(0.0, math.pi * 2.0),
                rng.uniform(0.0, 20.0),
                boulder_mat,
            )
            b_idx += 1


def _build_air_shaft_borehole_and_blades(air_shaft_root: bpy.types.Object, as_objs: dict[str, bpy.types.Object]) -> bpy.types.Object:
    """Open the surface Air Shaft fan pit and connect an armored ribbed borehole down to cavern."""
    # Remove solid pit blockers from the surface air_shaft asset
    for rem_name in ("FanPad", "FanPit", "FanGlow", "FanHub", "FanCyanGlow"):
        obj = as_objs.get(rem_name)
        if obj is not None:
            bpy.data.objects.remove(obj, do_unlink=True)
    for k in range(6):
        fb = as_objs.get(f"FanBlade_{k}")
        if fb is not None:
            bpy.data.objects.remove(fb, do_unlink=True)

    # Widen FanWall & FanLip cleanly around their own mesh origin (0, 0) and open cone caps
    for collar_name in ("FanWall", "FanLip"):
        obj = as_objs.get(collar_name)
        if obj is not None and obj.type == "MESH":
            for v in obj.data.vertices:
                v.co.x *= 1.48
                v.co.y *= 1.48
            if collar_name == "FanWall":
                bm_w = bmesh.new()
                bm_w.from_mesh(obj.data)
                cap_faces = [f for f in bm_w.faces if abs(f.normal.z) > 0.72]
                bmesh.ops.delete(bm_w, geom=cap_faces, context="FACES")
                bm_w.to_mesh(obj.data)
                bm_w.free()
            obj.data.update()

    # Materials for borehole lining & glowing dive rings
    m_wall = iso.make_metal_material("mat_bore_wall", (0.08, 0.09, 0.11), metallic=0.62, roughness=0.44, noise_scale=28.0, bump_strength=0.18, dust_factor=0.0)
    m_rib = iso.make_metal_material("mat_bore_rib", (0.04, 0.045, 0.055), metallic=0.58, roughness=0.50, dust_factor=0.0)
    m_blade = iso.make_metal_material("mat_bore_blade", (0.14, 0.16, 0.19), metallic=0.68, roughness=0.38, dust_factor=0.0)
    m_cyan = iso.make_emissive_material("mat_bore_cyan", (0.18, 0.80, 1.0), strength=3.4)[0]
    m_amber = iso.make_emissive_material("mat_bore_amber", (1.0, 0.56, 0.12), strength=3.2)[0]

    # Spinning radial turbine blades around an open central throat
    fan_pivot = bpy.data.objects.new("AirShaftFanPivot", None)
    fan_pivot.location = (SHAFT_X, SHAFT_Y, 0.088)
    bpy.context.scene.collection.objects.link(fan_pivot)
    for bi in range(6):
        ang = math.radians(bi * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        blade = iso.add_cube(
            f"OpenFanBlade_{bi}",
            scale=(0.110, 0.024, 0.008),
            location=(ca * 0.112, sa * 0.112, 0.0),
            rotation=(0.32, 0.0, ang),
            mat=m_blade,
            bevel=0.001,
        )
        blade.parent = fan_pivot
        blade.matrix_parent_inverse = Matrix.Identity(4)

    # Armored cylinder + trumpet diffuser bell merging cleanly into vaulted cavern ceiling
    z_top = 0.095
    z_flare = -1.85
    z_bot = _cavern_ceil_z(SHAFT_X, SHAFT_Y) - 0.14
    n_seg = 40
    stations = [
        (z_top, SHAFT_R),
        (-0.55, SHAFT_R),
        (-1.20, SHAFT_R),
        (z_flare, SHAFT_R),
        (z_flare - 0.12, SHAFT_R + 0.08),
        (z_flare - 0.24, SHAFT_R + 0.20),
        (z_bot, 0.52),
    ]
    bm = bmesh.new()
    rings = []
    for zv, rv in stations:
        ring = []
        for s in range(n_seg):
            ang = 2.0 * math.pi * s / n_seg
            ring.append(bm.verts.new((SHAFT_X + math.cos(ang) * rv, SHAFT_Y + math.sin(ang) * rv, zv)))
        rings.append(ring)
    for ri in range(len(rings) - 1):
        a, b = rings[ri], rings[ri + 1]
        for s in range(n_seg):
            sn = (s + 1) % n_seg
            # Reverse winding so normals face INWARD toward shaft interior
            bm.faces.new((a[sn], a[s], b[s], b[sn]))
    mesh = bpy.data.meshes.new("AirShaftBoreMesh")
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    bore = bpy.data.objects.new("AirShaftBore", mesh)
    bore.data.materials.append(m_wall)
    bpy.context.scene.collection.objects.link(bore)

    # Structural rib rings + glowing cyan/amber kinetic depth rings
    for idx in range(10):
        zr = -0.10 - idx * 0.20
        iso.add_torus(
            f"BoreRib_{idx}",
            major_radius=SHAFT_R - 0.008,
            minor_radius=0.011,
            location=(SHAFT_X, SHAFT_Y, zr),
            major_segments=32,
            minor_segments=6,
            mat=m_rib,
        )
    for idx in range(9):
        zl = -0.20 - idx * 0.20
        l_mat = m_cyan if idx % 2 == 0 else m_amber
        iso.add_torus(
            f"BoreGlow_{idx}",
            major_radius=SHAFT_R - 0.012,
            minor_radius=0.006,
            location=(SHAFT_X, SHAFT_Y, zl),
            major_segments=32,
            minor_segments=6,
            mat=l_mat,
        )

    # 4 vertical ladder/conduit guide rails inside borehole
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        rx = SHAFT_X + math.cos(ang) * (SHAFT_R - 0.012)
        ry = SHAFT_Y + math.sin(ang) * (SHAFT_R - 0.012)
        iso.add_cylinder(
            f"BoreRail_{k}",
            radius=0.007,
            depth=z_top - z_flare,
            location=(rx, ry, 0.5 * (z_top + z_flare)),
            vertices=8,
            mat=m_rib,
        )

    # Internal practical shaft lights so walls read crisply during the plunge
    for li, (lz, lcol, lerg) in enumerate((
        (-0.50, (0.35, 0.82, 1.0), 0.75),
        (-1.20, (1.0, 0.68, 0.30), 0.85),
        (-1.88, (0.32, 0.82, 1.0), 1.45),
    )):
        ld = bpy.data.lights.new(f"BoreLight_{li}", type="POINT")
        ld.color = lcol
        ld.energy = lerg
        ld.shadow_soft_size = 0.08
        lo = bpy.data.objects.new(f"BoreLight_{li}", ld)
        lo.location = (SHAFT_X, SHAFT_Y, lz)
        bpy.context.scene.collection.objects.link(lo)

    return fan_pivot


def _build_underground_cavern() -> None:
    """Enclosed vaulted subterranean Martian basalt cavern centered at z = UG_Z."""
    m_floor = _make_basalt_cavern_mat("mat_cavern_floor", floor=True)
    m_wall = _make_basalt_cavern_mat("mat_cavern_wall", floor=False)
    m_rib = iso.make_metal_material("mat_cavern_rib", (0.06, 0.07, 0.085), metallic=0.55, roughness=0.48, dust_factor=0.0)
    m_boulder = _make_boulder_mat()

    # 1. Flat excavated basalt floor at z = UG_Z - 0.002
    bm_f = bmesh.new()
    v0 = bm_f.verts.new((-6.5, -5.5, UG_Z - 0.002))
    v1 = bm_f.verts.new((6.5, -5.5, UG_Z - 0.002))
    v2 = bm_f.verts.new((6.5, 5.5, UG_Z - 0.002))
    v3 = bm_f.verts.new((-6.5, 5.5, UG_Z - 0.002))
    bm_f.faces.new((v0, v1, v2, v3))
    mesh_f = bpy.data.meshes.new("CavernFloorMesh")
    bm_f.to_mesh(mesh_f)
    bm_f.free()
    floor_obj = bpy.data.objects.new("CavernFloor", mesh_f)
    floor_obj.data.materials.append(m_floor)
    bpy.context.scene.collection.objects.link(floor_obj)

    # 2. Vaulted dome ceiling with cutout around Air Shaft diffuser bell at (SHAFT_X, SHAFT_Y)
    cxs = _make_dense_axis(-6.4, 6.4, 48, SHAFT_X, 0.65, 0.14)
    cys = _make_dense_axis(-5.4, 5.4, 44, SHAFT_Y, 0.65, 0.14)
    bm_c = bmesh.new()
    cgrid = []
    for y in cys:
        row = []
        for x in cxs:
            row.append(bm_c.verts.new((x, y, _cavern_ceil_z(x, y))))
        cgrid.append(row)
    for j in range(len(cys) - 1):
        for i in range(len(cxs) - 1):
            cx = 0.5 * (cxs[i] + cxs[i + 1])
            cy = 0.5 * (cys[j] + cys[j + 1])
            if math.hypot(cx - SHAFT_X, cy - SHAFT_Y) < 0.48:
                continue
            # Reverse winding so normals face DOWN into cavern interior
            bm_c.faces.new((cgrid[j][i], cgrid[j + 1][i], cgrid[j + 1][i + 1], cgrid[j][i + 1]))

    # Perimeter skirt walls dropping straight down below floor so zero outside light leaks in
    def _drop_edge(edge_verts):
        bot_verts = [bm_c.verts.new((v.co.x, v.co.y, UG_Z - 0.15)) for v in edge_verts]
        for k in range(len(edge_verts) - 1):
            bm_c.faces.new((edge_verts[k], edge_verts[k + 1], bot_verts[k + 1], bot_verts[k]))

    _drop_edge(cgrid[0])
    _drop_edge(list(reversed(cgrid[-1])))
    _drop_edge([cgrid[j][-1] for j in range(len(cys))])
    _drop_edge(list(reversed([cgrid[j][0] for j in range(len(cys))])))

    mesh_c = bpy.data.meshes.new("CavernVaultMesh")
    bm_c.to_mesh(mesh_c)
    bm_c.free()
    for p in mesh_c.polygons:
        p.use_smooth = True
    vault_obj = bpy.data.objects.new("CavernVault", mesh_c)
    vault_obj.data.materials.append(m_wall)
    bpy.context.scene.collection.objects.link(vault_obj)

    # 3. Structural dark-steel overhead cavern arch ribs + glowing worklight strips
    m_strip_a = iso.make_emissive_material("mat_arch_strip_a", (1.0, 0.72, 0.34), strength=2.6)[0]
    m_strip_c = iso.make_emissive_material("mat_arch_strip_c", (0.34, 0.80, 1.0), strength=2.4)[0]
    for ri, ry in enumerate((-2.35, -0.95, 0.45, 1.85, 3.15)):
        pts = []
        for s in range(17):
            u = -1.0 + 2.0 * (s / 16.0)
            px = u * 5.2
            pz = _cavern_ceil_z(px, ry) - 0.045
            pts.append((px, ry, pz))
        iso.add_tube_curve(f"CavernArchRib_{ri}", pts, bevel_depth=0.055, mat=m_rib, resolution=4)
        # Subtle glowing rib sconce markers along rock wall springing lines & crown
        smat = m_strip_a if ri % 2 == 0 else m_strip_c
        for sx in (-3.6, -1.8, 0.0, 1.8, 3.6):
            if math.hypot(sx - SHAFT_X, ry - SHAFT_Y) < 0.75:
                continue
            sz = _cavern_ceil_z(sx, ry) - 0.095
            iso.add_cube(f"ArchLamp_{ri}_{sx:+.1f}", scale=(0.24, 0.045, 0.025), location=(sx, ry, sz), mat=smat, bevel=0.004)

    # 4. Soft cavern ceiling AREA worklights + upward bounce + wall-grazing rim lights
    area_specs = [
        ((0.0, 0.0, UG_Z + 1.72), (1.0, 0.86, 0.68), 34.0, 2.8, (0.0, 0.0, 0.0)),
        ((1.6, 0.7, UG_Z + 1.66), (0.62, 0.86, 1.0), 24.0, 2.2, (0.0, 0.0, 0.0)),
        ((-1.8, 0.4, UG_Z + 1.66), (0.76, 0.84, 1.0), 22.0, 2.4, (0.0, 0.0, 0.0)),
        ((1.2, -1.1, UG_Z + 1.65), (1.0, 0.78, 0.48), 28.0, 2.2, (0.0, 0.0, 0.0)),
        ((-2.2, -1.0, UG_Z + 1.56), (1.0, 0.72, 0.42), 20.0, 2.0, (0.0, 0.0, 0.0)),
        # Upward warm rock-vault bounce so cavern ceiling & steel arches glow dramatically
        ((-0.8, 1.2, UG_Z + 0.55), (1.0, 0.62, 0.36), 44.0, 4.2, (math.pi, 0.0, 0.0)),
        ((1.2, 2.2, UG_Z + 0.60), (0.48, 0.74, 1.0), 34.0, 3.6, (math.pi, 0.0, 0.0)),
    ]
    for ai, (loc, col, energy, sz, rot) in enumerate(area_specs):
        ld = bpy.data.lights.new(f"CavernArea_{ai}", type="AREA")
        ld.color = col
        ld.energy = energy
        ld.size = sz
        lo = bpy.data.objects.new(f"CavernArea_{ai}", ld)
        lo.location = loc
        lo.rotation_euler = rot
        bpy.context.scene.collection.objects.link(lo)

    # Back-wall grazing POINT lights revealing sculpted basalt strata behind the underground skyline
    wall_lights = [
        ((-3.6, 3.6, UG_Z + 0.92), (1.0, 0.58, 0.30), 65.0),
        ((0.0, 4.0, UG_Z + 1.02), (0.45, 0.72, 1.0), 58.0),
        ((3.4, 3.5, UG_Z + 0.90), (1.0, 0.64, 0.36), 62.0),
        ((-4.6, 0.8, UG_Z + 0.88), (1.0, 0.52, 0.26), 52.0),
    ]
    for wi, (loc, col, energy) in enumerate(wall_lights):
        ld = bpy.data.lights.new(f"CavernWall_{wi}", type="POINT")
        ld.color = col
        ld.energy = energy
        ld.shadow_soft_size = 0.45
        lo = bpy.data.objects.new(f"CavernWall_{wi}", ld)
        lo.location = loc
        bpy.context.scene.collection.objects.link(lo)

    # 5. Low excavated basalt rubble boulders around outer cavern perimeter & RoboDigger rock face
    rng = random.Random(9001)
    rubble_spots = [
        (-4.2, -1.8), (-4.0, 0.6), (-3.7, 2.2), (-2.6, 3.0),
        (-0.8, 3.1), (1.4, 3.0), (3.1, 2.2), (3.5, 0.6),
        (3.4, -0.6), (2.75, -1.25), (2.85, -0.85), (2.6, -1.65),
        (-1.4, -2.2), (-2.8, -2.0), (0.8, -2.1), (3.8, -1.4),
    ]
    for bi, (rx_p, ry_p) in enumerate(rubble_spots):
        rx = rng.uniform(0.11, 0.28)
        ry = rx * rng.uniform(0.70, 1.20)
        rz = rx * rng.uniform(0.32, 0.56)
        _add_flat_boulder(
            f"CavernBoulder_{bi:02d}",
            (rx_p, ry_p, UG_Z + rz * 0.16),
            rx, ry, rz,
            rng.uniform(0.0, math.pi * 2.0),
            rng.uniform(0.0, 20.0),
            m_boulder,
        )


def _build_sky_and_phobos(scene: bpy.types.Scene) -> None:
    world = bpy.data.worlds.new("MarsTwilightWorld")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    tex_coord = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")

    z_map = nt.nodes.new("ShaderNodeMapRange")
    z_map.clamp = True
    z_map.inputs["From Min"].default_value = -0.02
    z_map.inputs["From Max"].default_value = 0.24
    z_map.inputs["To Min"].default_value = 0.0
    z_map.inputs["To Max"].default_value = 1.0

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    elems = ramp.color_ramp.elements
    elems[0].position = 0.0
    elems[0].color = (0.46, 0.19, 0.095, 1.0)
    elems[1].position = 1.0
    elems[1].color = (0.008, 0.011, 0.024, 1.0)
    e1 = ramp.color_ramp.elements.new(0.24)
    e1.color = (0.28, 0.095, 0.055, 1.0)
    e2 = ramp.color_ramp.elements.new(0.54)
    e2.color = (0.055, 0.032, 0.048, 1.0)

    vor_stars = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_stars.inputs["Scale"].default_value = 260.0
    star_ramp = nt.nodes.new("ShaderNodeValToRGB")
    star_ramp.color_ramp.elements[0].position = 0.0
    star_ramp.color_ramp.elements[0].color = (1.6, 1.7, 2.0, 1.0)
    star_ramp.color_ramp.elements[1].position = 0.068
    star_ramp.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)

    star_mask = nt.nodes.new("ShaderNodeMapRange")
    star_mask.clamp = True
    star_mask.inputs["From Min"].default_value = 0.08
    star_mask.inputs["From Max"].default_value = 0.20
    star_mask.inputs["To Min"].default_value = 0.0
    star_mask.inputs["To Max"].default_value = 1.0

    mix_stars = nt.nodes.new("ShaderNodeMix")
    mix_stars.data_type = "RGBA"
    mix_stars.blend_type = "ADD"
    s_in = [i for i in mix_stars.inputs if i.type == "RGBA"]
    s_out = [o for o in mix_stars.outputs if o.type == "RGBA"][0]

    bg.inputs["Strength"].default_value = 1.05

    nt.links.new(tex_coord.outputs["Generated"], sep.inputs["Vector"])
    nt.links.new(tex_coord.outputs["Generated"], vor_stars.inputs["Vector"])
    nt.links.new(sep.outputs["Z"], z_map.inputs["Value"])
    nt.links.new(z_map.outputs["Result"], ramp.inputs["Fac"])
    nt.links.new(vor_stars.outputs["Distance"], star_ramp.inputs["Fac"])
    nt.links.new(sep.outputs["Z"], star_mask.inputs["Value"])
    nt.links.new(star_mask.outputs["Result"], mix_stars.inputs["Factor"])
    nt.links.new(ramp.outputs["Color"], s_in[0])
    nt.links.new(star_ramp.outputs["Color"], s_in[1])
    nt.links.new(s_out, bg.inputs["Color"])
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])

    bm_m = bmesh.new()
    bmesh.ops.create_icosphere(bm_m, subdivisions=4, radius=1.0)
    craters = [
        (Vector((0.65, -0.55, 0.35)).normalized(), 0.42, 0.16),
        (Vector((0.20, -0.88, -0.15)).normalized(), 0.24, 0.09),
        (Vector((-0.35, -0.78, 0.48)).normalized(), 0.19, 0.08),
    ]
    for v in bm_m.verts:
        d = v.co.normalized()
        rad = 1.0 + 0.045 * math.sin(d.x * 5.0) * math.cos(d.y * 4.5 + d.z * 3.0)
        for cdir, crad, cdepth in craters:
            ang = d.angle(cdir)
            if ang < crad:
                u = ang / crad
                rad -= cdepth * (1.0 - u * u)
        v.co = Vector((d.x * 1.85 * rad, d.y * 1.55 * rad, d.z * 1.40 * rad))
    bmesh.ops.recalc_face_normals(bm_m, faces=bm_m.faces)
    m_mesh = bpy.data.meshes.new("PhobosMesh")
    bm_m.to_mesh(m_mesh)
    bm_m.free()
    for p in m_mesh.polygons:
        p.use_smooth = True

    phobos = bpy.data.objects.new("Phobos", m_mesh)
    phobos.location = (-56.0, 31.0, 7.2)
    phobos.rotation_euler = (0.25, -0.18, 0.42)
    bpy.context.scene.collection.objects.link(phobos)

    p_mat = bpy.data.materials.new("mat_phobos")
    p_mat.use_nodes = True
    pnt = p_mat.node_tree
    pnt.nodes.clear()
    p_out = pnt.nodes.new("ShaderNodeOutputMaterial")
    p_bsdf = pnt.nodes.new("ShaderNodeBsdfPrincipled")
    p_noise = pnt.nodes.new("ShaderNodeTexNoise")
    p_noise.inputs["Scale"].default_value = 4.5
    p_noise.inputs["Detail"].default_value = 8.0
    p_ramp = pnt.nodes.new("ShaderNodeValToRGB")
    p_ramp.color_ramp.elements[0].position = 0.28
    p_ramp.color_ramp.elements[0].color = (0.14, 0.11, 0.095, 1.0)
    p_ramp.color_ramp.elements[1].position = 0.78
    p_ramp.color_ramp.elements[1].color = (0.36, 0.28, 0.24, 1.0)
    p_bump = pnt.nodes.new("ShaderNodeBump")
    p_bump.inputs["Strength"].default_value = 0.45
    p_bsdf.inputs["Roughness"].default_value = 0.94
    pnt.links.new(p_noise.outputs["Fac"], p_ramp.inputs["Fac"])
    pnt.links.new(p_ramp.outputs["Color"], p_bsdf.inputs["Base Color"])
    pnt.links.new(p_noise.outputs["Fac"], p_bump.inputs["Height"])
    pnt.links.new(p_bump.outputs["Normal"], p_bsdf.inputs["Normal"])
    pnt.links.new(p_bsdf.outputs["BSDF"], p_out.inputs["Surface"])
    phobos.data.materials.append(p_mat)


def _setup_lighting(scene: bpy.types.Scene) -> None:
    sun_d = bpy.data.lights.new("MarsKeySun", type="SUN")
    sun_d.energy = 4.6
    sun_d.color = (1.0, 0.78, 0.56)
    sun_d.angle = math.radians(2.0)
    sun = bpy.data.objects.new("MarsKeySun", sun_d)
    sun.rotation_euler = Vector((-0.68, -0.58, -0.34)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(sun)

    fill_d = bpy.data.lights.new("TwilightCoolFill", type="SUN")
    fill_d.energy = 0.24
    fill_d.color = (0.50, 0.64, 0.92)
    fill_d.angle = math.radians(42.0)
    fill = bpy.data.objects.new("TwilightCoolFill", fill_d)
    fill.rotation_euler = Vector((0.82, 0.42, -0.78)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(fill)

    bounce_d = bpy.data.lights.new("RegolithBounce", type="SUN")
    bounce_d.energy = 0.24
    bounce_d.color = (0.74, 0.30, 0.14)
    bounce_d.angle = math.radians(65.0)
    bounce = bpy.data.objects.new("RegolithBounce", bounce_d)
    bounce.rotation_euler = Vector((0.1, 0.1, 1.0)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(bounce)


def _shift_dust_skirt_for_ug(objs: dict[str, bpy.types.Object], tz: float) -> None:
    """Shift iso_studio's world-Z ground dust MapRange node down to UG_Z for underground assets."""
    cloned: dict[bpy.types.Material, bpy.types.Material] = {}
    for obj in objs.values():
        if obj.type not in ("MESH", "CURVE") or not obj.data:
            continue
        for slot in obj.material_slots:
            mat = slot.material
            if not mat or not mat.use_nodes:
                continue
            if mat in cloned:
                slot.material = cloned[mat]
                continue
            needs_shift = False
            for node in mat.node_tree.nodes:
                if node.type == "MAP_RANGE":
                    fmin = node.inputs["From Min"].default_value
                    fmax = node.inputs["From Max"].default_value
                    if -0.01 <= fmin <= 0.01 and 0.06 <= fmax <= 0.12:
                        needs_shift = True
                        break
            if needs_shift:
                mat_copy = mat.copy()
                for node in mat_copy.node_tree.nodes:
                    if node.type == "MAP_RANGE":
                        fmin = node.inputs["From Min"].default_value
                        fmax = node.inputs["From Max"].default_value
                        if -0.01 <= fmin <= 0.01 and 0.06 <= fmax <= 0.12:
                            node.inputs["From Min"].default_value = fmin + tz
                            node.inputs["From Max"].default_value = fmax + tz
                cloned[mat] = mat_copy
                slot.material = mat_copy


def _place_asset(key: str, tx: float, ty: float, tz: float = 0.0, yaw_deg: float = 0.0, tag: str = "") -> tuple[bpy.types.Object, dict[str, bpy.types.Object]]:
    blend_path = ASSETS_DIR / f"{key}.blend"
    col_name = f"Asset_{key}"
    if not blend_path.exists():
        raise FileNotFoundError(f"Missing exported asset: {blend_path}")

    with bpy.data.libraries.load(str(blend_path), link=False) as (data_from, data_to):
        if col_name not in data_from.collections:
            raise RuntimeError(f"Collection '{col_name}' not found in {blend_path}")
        data_to.collections = [col_name]

    appended_col = data_to.collections[0]
    bpy.context.scene.collection.children.link(appended_col)

    label = tag or f"{key}_{tx:.1f}_{ty:.1f}_{tz:.1f}"
    root = bpy.data.objects.new(f"Tile_{label}", None)
    root.location = (float(tx), float(ty), float(tz))
    root.rotation_euler = (0.0, 0.0, math.radians(yaw_deg))
    bpy.context.scene.collection.objects.link(root)

    by_base: dict[str, bpy.types.Object] = {}
    for obj in list(appended_col.objects):
        if obj.parent is None:
            obj.parent = root
            obj.matrix_parent_inverse = Matrix.Identity(4)
        by_base[_base_name(obj.name)] = obj

    if abs(tz) > 0.1:
        _shift_dust_skirt_for_ug(by_base, tz)
    return root, by_base


def _find_bsdf(mat: bpy.types.Material | None):
    if not mat or not mat.use_nodes:
        return None
    for node in mat.node_tree.nodes:
        if node.type == "BSDF_PRINCIPLED":
            return node
    return None


def _collect_materials_by_prefix(objs: dict[str, bpy.types.Object], prefix: str) -> list[tuple[str, bpy.types.Material, bpy.types.Node]]:
    seen: set[str] = set()
    found: list[tuple[str, bpy.types.Material, bpy.types.Node]] = []
    for obj in objs.values():
        if obj.type != "MESH" or not obj.data:
            continue
        for mat in obj.data.materials:
            if not mat or mat.name in seen:
                continue
            bn = _base_name(mat.name)
            if bn.startswith(prefix):
                bsdf = _find_bsdf(mat)
                if bsdf is not None:
                    seen.add(mat.name)
                    found.append((bn, mat, bsdf))
    return found


def _set_emit(bsdf, strength: float) -> None:
    if "Emission Strength" in bsdf.inputs:
        bsdf.inputs["Emission Strength"].default_value = strength


def _attach_truck_headlights(root: bpy.types.Object, label: str) -> None:
    for side_i, sy in enumerate((-0.036, 0.036)):
        ld = bpy.data.lights.new(f"{label}_HeadSpot_{side_i}", type="SPOT")
        ld.energy = 2.6
        ld.color = (1.0, 0.90, 0.72)
        ld.spot_size = math.radians(46.0)
        ld.spot_blend = 0.55
        ld.shadow_soft_size = 0.015
        lo = bpy.data.objects.new(f"{label}_HeadSpot_{side_i}", ld)
        lo.location = (0.145, sy, 0.048)
        lo.rotation_euler = Vector((1.0, 0.0, -0.22)).to_track_quat("-Z", "Y").to_euler()
        lo.parent = root
        lo.matrix_parent_inverse = Matrix.Identity(4)
        bpy.context.scene.collection.objects.link(lo)


def _animate_colony(placed: dict[str, tuple[bpy.types.Object, dict[str, bpy.types.Object]]], fan_pivot: bpy.types.Object) -> None:
    # Surface actors
    t1_root, t1_objs = placed["truck_loaded"]
    _attach_truck_headlights(t1_root, "Truck1")
    t1_wheels = [o for n, o in t1_objs.items() if n.startswith("WP_")]
    t1_body = t1_objs.get("TruckBody")
    t1_amber = [b for _n, _m, b in _collect_materials_by_prefix(t1_objs, "m_h_amber")]

    t2_root, t2_objs = placed["truck_empty"]
    _attach_truck_headlights(t2_root, "Truck2")
    t2_wheels = [o for n, o in t2_objs.items() if n.startswith("WP_")]
    t2_body = t2_objs.get("TruckBody")
    t2_amber = [b for _n, _m, b in _collect_materials_by_prefix(t2_objs, "m_h_amber")]

    rd_root, _rd_objs = placed["robodozer"]

    _cc_root, cc_objs = placed["command_center"]
    cc_dish = cc_objs.get("TowerDishPivot")
    cc_beacon_lt = cc_objs.get("CCBeaconLight") or cc_objs.get("BeaconLight")
    cc_beacon_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(cc_objs, "m_beacon")]

    _ag_root, ag_objs = placed["agridome"]
    ag_gantry = ag_objs.get("GantryPivot")
    ag_core_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(ag_objs, "mat_uv_core_")]

    _fr_root, fr_objs = placed["fusion_reactor"]
    fr_outer = fr_objs.get("OuterTurretPivot")
    fr_inner = fr_objs.get("InnerPlasmaPivot")
    fr_cyan = [b for _n, _m, b in _collect_materials_by_prefix(fr_objs, "mat_fusion_cyan")]
    fr_core_lt = next((o for n, o in fr_objs.items() if o.type == "LIGHT" and "Core" in n), None)

    _sm_root, sm_objs = placed["smelter"]
    sm_furnace_lt = sm_objs.get("FurnaceRedLight")
    sm_sw_lt = sm_objs.get("SwBayRedSpill")
    sm_ember_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(sm_objs, "m_ember_core")]

    _mf_root, mf_objs = placed["mine_facility"]
    mf_beacon_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(mf_objs, "m_red_beacon")]
    _ct_root, ct_objs = placed["communications_tower"]
    ct_beacon_lt = ct_objs.get("BeaconGlintLight")
    ct_beacon_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(ct_objs, "m_beacon")]

    _md_root, md_objs = placed["mass_driver"]
    md_coils_raw = _collect_materials_by_prefix(md_objs, "m_coil_")
    md_coils_raw.sort(key=lambda item: int(re.search(r"(\d+)$", item[0]).group(1)) if re.search(r"(\d+)$", item[0]) else 0)
    md_muzzle_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(md_objs, "m_muzzle")]
    md_slug_bsdfs = [b for _n, _m, b in _collect_materials_by_prefix(md_objs, "m_slug")]
    md_fire_lt = md_objs.get("RailFireLight")

    _cs_root, cs_objs = placed["construction_01"]
    cs_crane = cs_objs.get("CranePivot")

    # Underground actors
    _asug_root, asug_objs = placed["ug_air_shaft"]
    asug_lift = asug_objs.get("LiftCarRoot")

    _nur_root, nur_objs = placed["ug_nursery"]
    nur_mobile = nur_objs.get("MobilePivot")

    _dg_root, dg_objs = placed["ug_robodigger"]
    dg_rover = dg_objs.get("RoverPivot")
    dg_cutter = dg_objs.get("CutterPivot")
    dg_strobe = [b for _n, _m, b in _collect_materials_by_prefix(dg_objs, "m_dg_strobe")]

    _rc_root, rc_objs = placed["ug_rec_center"]
    rc_cyan = [b for _n, _m, b in _collect_materials_by_prefix(rc_objs, "m_cyan")]
    rc_wina = [b for _n, _m, b in _collect_materials_by_prefix(rc_objs, "m_rc_win_a")]
    rc_winb = [b for _n, _m, b in _collect_materials_by_prefix(rc_objs, "m_rc_win_b")]

    _med_root, med_objs = placed["ug_medical"]
    med_lt = med_objs.get("MedCrossLight")

    _rl_root, rl_objs = placed["ug_red_light"]
    rl_lights = [o for n, o in rl_objs.items() if o.type == "LIGHT"]

    # Add small warm worklight pointing onto the RoboDigger excavation face
    dg_work_d = bpy.data.lights.new("DiggerWorkSpot", type="POINT")
    dg_work_d.color = (1.0, 0.78, 0.42)
    dg_work_d.energy = 1.6
    dg_work_d.shadow_soft_size = 0.08
    dg_work = bpy.data.objects.new("DiggerWorkSpot", dg_work_d)
    dg_work.location = (3.05, 0.55, UG_Z + 0.28)
    bpy.context.scene.collection.objects.link(dg_work)

    step = 6
    sample_frames = sorted(set(list(range(1, TOTAL_FRAMES + 1, step)) + [TOTAL_FRAMES]))
    for f in sample_frames:
        u = (f - 1) / float(TOTAL_FRAMES - 1)
        sec = (f - 1) / float(FPS)
        phase_2pi = u * 2.0 * math.pi

        # Air Shaft intake turbine continuously spinning (~9 deg/frame -> sleek motion blur)
        fan_pivot.rotation_euler = (0.0, 0.0, math.radians((f - 1) * 9.0))
        fan_pivot.keyframe_insert("rotation_euler", frame=f)

        # Ore Truck 1 drives East steadily during surface acts (f1..f340), parks softly past Smelter
        u_t1 = min(1.0, (f - 1) / 340.0)
        x1 = -1.15 + (2.35 - (-1.15)) * u_t1
        t1_root.location = (x1, -2.0, 0.0)
        t1_root.keyframe_insert("location", frame=f)
        for wp in t1_wheels:
            wp.rotation_euler = (0.0, (x1 - (-1.15)) / 0.025, 0.0)
            wp.keyframe_insert("rotation_euler", frame=f)
        if t1_body:
            t1_body.location = (0.0, 0.0, 0.0020 * math.sin(f * 0.9))
            t1_body.keyframe_insert("location", frame=f)
        strobe1 = 4.8 if ((f // 10) % 2 == 0) else 0.7
        for b in t1_amber:
            _set_emit(b, strobe1)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        # Ore Truck 2 drives South along x=3.0
        u_t2 = min(1.0, (f - 1) / 360.0)
        y2 = 0.55 + (-1.75 - 0.55) * u_t2
        t2_root.location = (3.0, y2, 0.0)
        t2_root.keyframe_insert("location", frame=f)
        for wp in t2_wheels:
            wp.rotation_euler = (0.0, (0.55 - y2) / 0.025, 0.0)
            wp.keyframe_insert("rotation_euler", frame=f)
        if t2_body:
            t2_body.location = (0.0, 0.0, 0.0020 * math.cos(f * 0.85))
            t2_body.keyframe_insert("location", frame=f)
        strobe2 = 4.8 if (((f + 5) // 10) % 2 == 0) else 0.7
        for b in t2_amber:
            _set_emit(b, strobe2)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        # RoboDozer grading pass
        grade = 0.18 * math.sin(sec * 0.7)
        rd_ang = math.radians(22.0)
        rd_root.location = (-1.85 + grade * math.cos(rd_ang), -2.85 + grade * math.sin(rd_ang), 0.0)
        rd_root.keyframe_insert("location", frame=f)

        # Surface structures
        if cc_dish:
            cc_dish.rotation_euler = (0.0, 0.0, sec * 1.1)
            cc_dish.keyframe_insert("rotation_euler", frame=f)
        cc_pulse = 0.5 + 0.5 * math.sin(sec * 3.1)
        if cc_beacon_lt and cc_beacon_lt.type == "LIGHT":
            cc_beacon_lt.data.energy = 0.12 + 0.45 * cc_pulse
            cc_beacon_lt.data.keyframe_insert("energy", frame=f)
        for b in cc_beacon_bsdfs:
            _set_emit(b, 0.8 + 2.4 * cc_pulse)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        if ag_gantry:
            ag_gantry.rotation_euler = (0.0, 0.0, sec * 0.65)
            ag_gantry.keyframe_insert("rotation_euler", frame=f)
        ag_pulse = 0.5 + 0.5 * math.sin(sec * 1.8)
        for b in ag_core_bsdfs:
            _set_emit(b, 0.95 + 1.45 * ag_pulse)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        if fr_outer:
            fr_outer.rotation_euler = (0.0, 0.0, sec * 0.8)
            fr_outer.keyframe_insert("rotation_euler", frame=f)
        if fr_inner:
            fr_inner.rotation_euler = (0.0, 0.0, -sec * 1.6)
            fr_inner.keyframe_insert("rotation_euler", frame=f)
        fr_p = 0.5 + 0.5 * math.sin(sec * 2.5)
        for b in fr_cyan:
            _set_emit(b, 1.8 + 1.8 * fr_p)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        if fr_core_lt and fr_core_lt.type == "LIGHT":
            fr_core_lt.data.energy = 0.45 + 0.75 * fr_p
            fr_core_lt.data.keyframe_insert("energy", frame=f)

        flick = 0.72 + 0.28 * (0.6 * math.sin(f * 0.47) + 0.4 * math.sin(f * 1.13 + 1.2))
        if sm_furnace_lt and sm_furnace_lt.type == "LIGHT":
            sm_furnace_lt.data.energy = 1.65 * flick
            sm_furnace_lt.data.keyframe_insert("energy", frame=f)
        if sm_sw_lt and sm_sw_lt.type == "LIGHT":
            sm_sw_lt.data.energy = 0.55 * flick
            sm_sw_lt.data.keyframe_insert("energy", frame=f)
        for b in sm_ember_bsdfs:
            _set_emit(b, 1.8 + 1.4 * flick)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        mf_on = 4.2 if ((f // 12) % 3 == 0) else 0.3
        for b in mf_beacon_bsdfs:
            _set_emit(b, mf_on)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        ct_p = 0.5 + 0.5 * math.sin(sec * 2.2 + 0.9)
        if ct_beacon_lt and ct_beacon_lt.type == "LIGHT":
            ct_beacon_lt.data.energy = 0.14 + 0.42 * ct_p
            ct_beacon_lt.data.keyframe_insert("energy", frame=f)
        for b in ct_beacon_bsdfs:
            _set_emit(b, 1.0 + 2.2 * ct_p)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        # Mass Driver rail coil charge pulses (hero firing right during Act 2 vista f215..260!)
        n_coils = max(1, len(md_coils_raw))
        wave_pos = -1.0
        flash = 0.0
        if 75 <= f <= 125:
            wave_pos = ((f - 75) / 50.0) * (n_coils + 1.5)
            flash = math.exp(-((f - 122) / 4.0) ** 2)
        elif 210 <= f <= 258:
            wave_pos = ((f - 210) / 48.0) * (n_coils + 1.5)
            flash = math.exp(-((f - 255) / 4.0) ** 2)
        for ci, (_bn, _mat, cb) in enumerate(md_coils_raw):
            glow = 1.65
            if wave_pos >= 0.0:
                glow += 4.0 * math.exp(-((ci - wave_pos) / 1.15) ** 2)
            _set_emit(cb, glow)
            cb.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        for b in md_muzzle_bsdfs + md_slug_bsdfs:
            _set_emit(b, 6.8 * flash)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        if md_fire_lt and md_fire_lt.type == "LIGHT":
            md_fire_lt.data.energy = 3.5 * flash
            md_fire_lt.data.keyframe_insert("energy", frame=f)

        if cs_crane:
            cs_crane.rotation_euler = (0.0, 0.0, math.radians(-18.0 + 36.0 * (0.5 + 0.5 * math.sin(phase_2pi * 2.0))))
            cs_crane.keyframe_insert("rotation_euler", frame=f)

        # Underground animations
        if asug_lift:
            asug_lift.location = (0.255, 0.255, 0.25 + 0.115 * math.sin(sec * 0.85))
            asug_lift.keyframe_insert("location", frame=f)
        if nur_mobile:
            nur_mobile.rotation_euler = (0.0, 0.0, sec * 0.9)
            nur_mobile.keyframe_insert("rotation_euler", frame=f)
        if dg_cutter:
            dg_cutter.rotation_euler = (sec * math.pi * 2.0, 0.0, 0.0)
            dg_cutter.keyframe_insert("rotation_euler", frame=f)
        if dg_rover:
            dg_rover.location = (0.002 * math.sin(f * 1.4), 0.0, 0.002 * math.cos(f * 1.7))
            dg_rover.keyframe_insert("location", frame=f)
        for b in dg_strobe:
            _set_emit(b, 4.8 if ((f // 12) % 2 == 0) else 0.5)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)

        wa = 0.5 + 0.5 * math.sin(sec * 1.6)
        wb = 0.5 + 0.5 * math.cos(sec * 1.6)
        for b in rc_cyan:
            _set_emit(b, 1.55 + 1.05 * wa)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        for b in rc_wina:
            _set_emit(b, 2.2 + 1.1 * wa)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        for b in rc_winb:
            _set_emit(b, 2.2 + 1.1 * wb)
            b.inputs["Emission Strength"].keyframe_insert("default_value", frame=f)
        if med_lt and med_lt.type == "LIGHT":
            med_lt.data.energy = 0.25 + 0.25 * wa
            med_lt.data.keyframe_insert("energy", frame=f)
        for li, lo in enumerate(rl_lights):
            lo.data.energy = 0.14 + 0.18 * (0.5 + 0.5 * math.sin(sec * 2.2 + li * 1.5))
            lo.data.keyframe_insert("energy", frame=f)


def _setup_camera_and_flight(scene: bpy.types.Scene) -> None:
    """5-act continuous one-take flight: Surface -> Air Shaft Dive -> Underground Cavern."""
    cam_keys = [
        (1.0, (-1.10, -4.15, 0.46)),      # Act 1: Roadside Ore Truck + Smelter
        (120.0, (1.45, -3.50, 0.64)),     # Act 1b: Smelter close-up + Tube spine
        (230.0, (4.25, -1.55, 1.42)),     # Act 2: Grand surface vista (Mass Driver firing + Phobos)
        (305.0, (2.85, -0.05, 0.92)),     # Act 3a: Banking inward toward surface Air Shaft
        (336.0, (1.79, 0.69, 0.44)),      # Act 3b: Hovering over spinning fan blades
        (366.0, (1.74, 0.74, -0.75)),     # Act 3c: Mid-shaft vertical plunge
        (398.0, (1.74, 0.74, -2.25)),     # Act 3d: Bursting out of diffuser bell into cavern
        (436.0, (2.35, -0.15, -3.32)),    # Act 4a: Leveling off beside UG Air Shaft & Park
        (515.0, (2.45, -1.65, -3.34)),    # Act 4b: Gliding past Rec Center golden arches, Park, Nursery, RoboDigger
        (615.0, (1.05, -2.55, -3.28)),    # Act 5a: Commercial, Police, Residences, Medical, Factory, Mine Shaft
        (720.0, (3.35, -2.55, -2.85)),    # Act 5b: Grand vaulted cavern establishing pullback
    ]
    tgt_keys = [
        (1.0, (-0.20, -1.60, 0.24)),
        (120.0, (0.30, -0.50, 0.28)),
        (230.0, (-0.25, 1.05, 0.54)),
        (305.0, (1.74, 0.74, 0.12)),
        (336.0, (1.73, 0.75, -0.35)),
        (366.0, (1.71, 0.78, -1.85)),     # Slight ~3 deg NW offset avoids TRACK_TO gimbal flip
        (398.0, (1.52, 0.85, -3.45)),
        (436.0, (1.25, 0.65, -3.72)),
        (515.0, (0.55, 0.25, -3.74)),
        (615.0, (-0.45, 0.45, -3.72)),
        (720.0, (-0.15, 0.50, -3.70)),
    ]
    lens_keys = [
        (1.0, 35.0),
        (230.0, 35.0),
        (305.0, 32.0),
        (336.0, 28.0),
        (366.0, 28.0),
        (398.0, 30.0),
        (436.0, 34.0),
        (615.0, 34.0),
        (720.0, 32.0),
    ]

    cam_target = bpy.data.objects.new("CamTarget", None)
    scene.collection.objects.link(cam_target)

    cam_d = bpy.data.cameras.new("FlyoverCamera")
    cam_d.lens = 35.0
    cam_d.clip_start = 0.015
    cam_d.clip_end = 250.0
    cam_d.dof.use_dof = True
    cam_d.dof.focus_object = cam_target
    cam_d.dof.aperture_fstop = 8.0
    cam = bpy.data.objects.new("FlyoverCamera", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam

    track = cam.constraints.new(type="TRACK_TO")
    track.target = cam_target
    track.track_axis = "TRACK_NEGATIVE_Z"
    track.up_axis = "UP_Y"

    for f in range(1, TOTAL_FRAMES + 1):
        cam.location = _eval_timed_catmull_rom(cam_keys, float(f))
        cam_target.location = _eval_timed_catmull_rom(tgt_keys, float(f))
        cam_d.lens = _eval_timed_scalar(lens_keys, float(f))
        cam.keyframe_insert("location", frame=f)
        cam_target.keyframe_insert("location", frame=f)
        cam_d.keyframe_insert("lens", frame=f)


def _apply_material_speedups() -> None:
    for mat in bpy.data.materials:
        if mat.use_nodes and mat.node_tree:
            for node in mat.node_tree.nodes:
                if node.type == "AMBIENT_OCCLUSION":
                    node.samples = 1
        if hasattr(mat, "cycles") and hasattr(mat.cycles, "emission_sampling"):
            mat.cycles.emission_sampling = "NONE"


def _configure_render(scene: bpy.types.Scene, width: int, height: int, samples: int, force_cpu: bool = False) -> None:
    _apply_material_speedups()
    scene.render.engine = "CYCLES"
    if force_cpu:
        scene.cycles.device = "CPU"
        dev_info = "CPU"
    else:
        dev_info = iso.enable_cycles_gpu(scene)
    print(f"CYCLES_DEVICE={dev_info}", flush=True)

    is_gpu = dev_info.startswith("GPU:")
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    if is_gpu:
        scene.cycles.adaptive_threshold = 0.030
        scene.cycles.adaptive_min_samples = 10
        scene.cycles.max_bounces = 4
        scene.cycles.diffuse_bounces = 2
        scene.cycles.glossy_bounces = 2
        scene.cycles.transparent_max_bounces = 6
    else:
        scene.cycles.adaptive_threshold = 0.048
        scene.cycles.adaptive_min_samples = 6
        scene.cycles.max_bounces = 3
        scene.cycles.diffuse_bounces = 1
        scene.cycles.glossy_bounces = 2
        scene.cycles.transparent_max_bounces = 4
    scene.cycles.use_denoising = False
    scene.cycles.volume_bounces = 0
    scene.cycles.caustics_reflective = False
    scene.cycles.caustics_refractive = False
    scene.cycles.sample_clamp_indirect = 4.0

    scene.render.use_persistent_data = True
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.resolution_percentage = 100
    scene.render.fps = FPS
    scene.render.film_transparent = False
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.image_settings.color_depth = "8"
    scene.render.use_motion_blur = True
    scene.render.motion_blur_shutter = 0.35

    scene.frame_start = 1
    scene.frame_end = TOTAL_FRAMES

    for vt in ("AgX", "Filmic", "Standard"):
        try:
            scene.view_settings.view_transform = vt
            break
        except Exception:
            pass
    if scene.view_settings.view_transform == "AgX":
        for lk in ("AgX - Medium High Contrast", "None"):
            try:
                scene.view_settings.look = lk
                break
            except Exception:
                pass
    scene.view_settings.exposure = -0.15


def build_diorama_scene(width: int, height: int, samples: int, force_cpu: bool = False) -> bpy.types.Scene:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene

    _build_sky_and_phobos(scene)
    _setup_lighting(scene)
    _build_terrain_and_boulders()
    _build_underground_cavern()

    # 100% lore-accurate Surface colony (z = 0.0)
    surface_layout = [
        ("command_center", 0, 0, 0.0, "command_center"),
        ("tube_int", 0, 1, 0.0, "tube_0_1"),
        ("agridome", -1, 1, 0.0, "agridome"),
        ("labo_surface", -2, 1, 0.0, "labo_surface"),
        ("chap", 1, 1, 0.0, "chap"),
        ("air_shaft", 2, 1, 0.0, "air_shaft"),
        # Northern Energy & Space Program Crown
        ("tube_int", 0, 2, 0.0, "tube_0_2"),
        ("solar_array1", -1, 2, 0.0, "solar_m1_2"),
        ("solar_array1", -2, 2, 0.0, "solar_m2_2"),
        ("fusion_reactor", 1, 2, 0.0, "fusion_reactor"),
        ("communications_tower", 2, 2, 0.0, "communications_tower"),
        ("mass_driver", 0, 3, 0.0, "mass_driver"),
        ("solar_plant", -1, 3, 0.0, "solar_plant"),
        ("solar_array1", 1, 3, 0.0, "solar_1_3"),
        # Industrial & Southern Logistics Wing
        ("tube_ew", -1, 0, 0.0, "tube_m1_0"),
        ("factory_surface", -2, 0, 0.0, "factory_surface"),
        ("warehouse", -2, -1, 0.0, "warehouse"),
        ("tube_int", 1, 0, 0.0, "tube_1_0"),
        ("storage_tanks", 2, 0, 0.0, "storage_tanks"),
        ("smelter", 1, -1, 0.0, "smelter"),
        ("mine_facility", -3, -1, 0.0, "mine_facility"),
        # Paved Ore Haul Road Network
        ("road_bend_ne", -3, -2, 0.0, "road_m3_m2"),
        ("road_ew", -2, -2, 0.0, "road_m2_m2"),
        ("road_ew", -1, -2, 0.0, "road_m1_m2"),
        ("road_ew", 0, -2, 0.0, "road_0_m2"),
        ("road_ew", 1, -2, 0.0, "road_1_m2"),
        ("road_ew", 2, -2, 0.0, "road_2_m2"),
        ("road_bend_wn", 3, -2, 0.0, "road_3_m2"),
        ("road_ns", 3, -1, 0.0, "road_3_m1"),
        ("road_ns", 3, 0, 0.0, "road_3_0"),
        # Outskirts & Expansion
        ("construction_01", -2, -3, 0.0, "construction_01"),
        ("robodozer_rover", -1.85, -2.85, 22.0, "robodozer"),
        ("lander_0", 4, 0, 0.0, "lander_0"),
        # Moving Ore Haulers
        ("ore_truck_loaded", -1.15, -2.0, 0.0, "truck_loaded"),
        ("ore_truck_empty", 3.0, 0.55, -90.0, "truck_empty"),
    ]

    # 100% lore-accurate Underground colony (z = UG_Z = -4.0)
    ug_layout = [
        ("air_shaft_ug", 2, 1, 0.0, "ug_air_shaft"),
        ("park", 1, 1, 0.0, "ug_park"),
        ("nursery_01", 0, 1, 0.0, "ug_nursery"),
        ("medical", -1, 1, 0.0, "ug_medical"),
        ("recreation_center", 1, 0, 0.0, "ug_rec_center"),
        ("red_light_district", 2, 0, 0.0, "ug_red_light"),
        ("ug_tube_int", 0, 0, 0.0, "ug_hub_0_0"),
        ("residential_1", -1, 0, 0.0, "ug_res_m1_0"),
        ("factory_underground", -2, 0, 0.0, "ug_factory"),
        ("police_underground", 0, -1, 0.0, "ug_police"),
        ("commercial", 1, -1, 0.0, "ug_commercial"),
        ("residential_1", -1, -1, 0.0, "ug_res_m1_m1"),
        ("ug_tube_tee_wne", -2, -1, 0.0, "ug_tube_m2_m1"),
        ("mine_shaft", -3, -1, 0.0, "ug_mine_shaft"),
        ("university", 1, 2, 0.0, "ug_university"),
        ("residential_1", 0, 2, 0.0, "ug_res_0_2"),
        ("laboratory_underground", -1, 2, 0.0, "ug_lab"),
        ("robodigger", 2.95, 0.45, 14.0, "ug_robodigger"),
    ]

    placed: dict[str, tuple[bpy.types.Object, dict[str, bpy.types.Object]]] = {}
    for key, tx, ty, yaw, tag in surface_layout:
        placed[tag] = _place_asset(key, tx, ty, tz=0.0, yaw_deg=yaw, tag=tag)
    for key, tx, ty, yaw, tag in ug_layout:
        placed[tag] = _place_asset(key, tx, ty, tz=UG_Z, yaw_deg=yaw, tag=tag)

    as_root, as_objs = placed["air_shaft"]
    fan_pivot = _build_air_shaft_borehole_and_blades(as_root, as_objs)

    _animate_colony(placed, fan_pivot)
    _setup_camera_and_flight(scene)
    _configure_render(scene, width, height, samples, force_cpu=force_cpu)

    FLYOVER_DIR.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(DIORAMA_BLEND))
    print(f"Saved 30s diorama scene -> {DIORAMA_BLEND} (view_transform={scene.view_settings.view_transform})", flush=True)
    return scene


def _parse_args() -> argparse.Namespace:
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1 :]
    else:
        argv = []
    parser = argparse.ArgumentParser()
    parser.add_argument("--keyframes-only", action="store_true")
    parser.add_argument("--rebuild", action="store_true")
    parser.add_argument("--cpu", action="store_true")
    parser.add_argument("--start", type=int, default=1)
    parser.add_argument("--end", type=int, default=TOTAL_FRAMES)
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=720)
    parser.add_argument("--samples", type=int, default=44)
    return parser.parse_args(argv)


def main() -> int:
    args = _parse_args()
    if args.keyframes_only or args.rebuild or not DIORAMA_BLEND.exists():
        scene = build_diorama_scene(args.width, args.height, args.samples, force_cpu=args.cpu)
    else:
        bpy.ops.wm.open_mainfile(filepath=str(DIORAMA_BLEND))
        scene = bpy.context.scene
        _configure_render(scene, args.width, args.height, args.samples, force_cpu=args.cpu)

    if args.keyframes_only:
        KEYFRAMES_DIR.mkdir(parents=True, exist_ok=True)
        key_frames = [316, 428, 505, 600, 710]
        for f in key_frames:
            scene.frame_set(f)
            out_path = KEYFRAMES_DIR / f"frame_{f:04d}.png"
            scene.render.filepath = str(out_path)
            bpy.ops.render.render(write_still=True)
            print(f"[KEYFRAME] rendered {out_path.name}", flush=True)
        return 0

    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    for f in range(args.start, args.end + 1):
        scene.frame_set(f)
        out_path = FRAMES_DIR / f"frame_{f:04d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
        if f == args.start or f == args.end or f % 10 == 0:
            print(f"[FRAME] {f:03d}/{TOTAL_FRAMES} -> {out_path.name}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
