#!/usr/bin/env python3
"""Calibrated 256x128 HD Blender 4.0 builder for OutpostHD Roads (intact, decayed, destroyed).

Renders all 15 road shapes (intersection, right, left, 4 bends, 4 diagonals, 4 tees) x 3 wear states
at 512x512 (bottom half cropped and downscaled to 256x128) using the exact iso_studio.py camera,
directional sunlight, and gritty industrial asphalt + Mars-dust weathering.

Outputs:
  - .build/blender_frames/roads_hd/<state>_<variant>.png
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bmesh
import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "roads_hd")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 24

DIR_VEC = {
    "E": (1.0, 0.0, 0.0),
    "N": (0.0, 1.0, math.pi * 0.5),
    "W": (-1.0, 0.0, math.pi),
    "S": (0.0, -1.0, math.pi * 1.5),
}

ROAD_HALF_W = 0.135
ROAD_H = 0.010

VARIANTS: list[tuple[str, str, tuple[str, ...]]] = [
    ("intersection", "straight", ("N", "E", "S", "W")),
    ("right", "straight", ("W", "E")),
    ("left", "straight", ("N", "S")),
    ("bend-ne", "bend", ("N", "E")),
    ("bend-es", "bend", ("E", "S")),
    ("bend-sw", "bend", ("S", "W")),
    ("bend-wn", "bend", ("W", "N")),
    ("diagonal-ne", "diagonal", ("N", "E")),
    ("diagonal-es", "diagonal", ("E", "S")),
    ("diagonal-sw", "diagonal", ("S", "W")),
    ("diagonal-wn", "diagonal", ("W", "N")),
    ("tee-nes", "straight", ("N", "E", "S")),
    ("tee-esw", "straight", ("E", "S", "W")),
    ("tee-swn", "straight", ("S", "W", "N")),
    ("tee-wne", "straight", ("W", "N", "E")),
]


def make_asphalt_material(state: str) -> bpy.types.Material:
    """Gritty Factorio-style industrial asphalt with procedural cracks & alpha-cutout rubble for wear states."""
    mat = bpy.data.materials.new(name=f"mat_road_{state}")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise_grain = nt.nodes.new("ShaderNodeTexNoise")
    noise_patch = nt.nodes.new("ShaderNodeTexNoise")
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    bump = nt.nodes.new("ShaderNodeBump")

    noise_grain.inputs["Scale"].default_value = 95.0
    noise_grain.inputs["Detail"].default_value = 8.0
    noise_grain.inputs["Roughness"].default_value = 0.78

    noise_patch.inputs["Scale"].default_value = 14.0
    noise_patch.inputs["Detail"].default_value = 6.0
    noise_patch.inputs["Roughness"].default_value = 0.65

    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = 9.0 if state == "decayed" else 7.5

    ramp.color_ramp.elements[0].position = 0.22
    ramp.color_ramp.elements[0].color = (0.048, 0.050, 0.058, 1.0)
    ramp.color_ramp.elements[1].position = 0.80
    ramp.color_ramp.elements[1].color = (0.125, 0.128, 0.136, 1.0)

    bump.inputs["Strength"].default_value = 0.22 if state == "intact" else 0.38
    bump.inputs["Distance"].default_value = 0.009

    iso.set_input(bsdf, ("Metallic",), 0.06)
    iso.set_input(bsdf, ("Roughness",), 0.86)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.22)

    nt.links.new(tc.outputs["Object"], noise_grain.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], noise_patch.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])
    nt.links.new(noise_grain.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(noise_grain.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

    if state == "intact":
        # Subtle Mars-dust weathering patches on intact asphalt for cohesion with terrain
        dust_mix = nt.nodes.new("ShaderNodeMix")
        dust_mix.data_type = "RGBA"
        dust_ramp = nt.nodes.new("ShaderNodeValToRGB")
        dust_ramp.color_ramp.elements[0].position = 0.56
        dust_ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        dust_ramp.color_ramp.elements[1].position = 0.86
        dust_ramp.color_ramp.elements[1].color = (0.24, 0.24, 0.24, 1.0)
        nt.links.new(noise_patch.outputs["Fac"], dust_ramp.inputs["Fac"])
        rgba_in = [i for i in dust_mix.inputs if i.type == "RGBA"]
        rgba_out = [o for o in dust_mix.outputs if o.type == "RGBA"][0]
        rgba_in[1].default_value = (0.22, 0.11, 0.065, 1.0)
        nt.links.new(dust_ramp.outputs["Color"], dust_mix.inputs["Factor"])
        nt.links.new(ramp.outputs["Color"], rgba_in[0])
        nt.links.new(rgba_out, bsdf.inputs["Base Color"])
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        return mat

    # Decayed & Destroyed: mix Mars dust into cracks AND cut organic potholes/rubble
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix_sh = nt.nodes.new("ShaderNodeMixShader")

    if state == "decayed":
        # Dark dusty fracture lines (NOT transparent chicken-wire!) + organic broken-out potholes
        crack_col_ramp = nt.nodes.new("ShaderNodeValToRGB")
        crack_col_ramp.color_ramp.elements[0].position = 0.015
        crack_col_ramp.color_ramp.elements[0].color = (1.0, 1.0, 1.0, 1.0)
        crack_col_ramp.color_ramp.elements[1].position = 0.065
        crack_col_ramp.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)
        nt.links.new(vor.outputs["Distance"], crack_col_ramp.inputs["Fac"])

        # Mix dark Mars-filled cracks + dusty patches into asphalt color
        dust_mix = nt.nodes.new("ShaderNodeMix")
        dust_mix.data_type = "RGBA"
        dust_mix.inputs["Factor"].default_value = 0.30
        rgba_in = [i for i in dust_mix.inputs if i.type == "RGBA"]
        rgba_out = [o for o in dust_mix.outputs if o.type == "RGBA"][0]
        rgba_in[1].default_value = (0.24, 0.12, 0.07, 1.0)
        nt.links.new(ramp.outputs["Color"], rgba_in[0])

        crack_mix = nt.nodes.new("ShaderNodeMix")
        crack_mix.data_type = "RGBA"
        c_in = [i for i in crack_mix.inputs if i.type == "RGBA"]
        c_out = [o for o in crack_mix.outputs if o.type == "RGBA"][0]
        c_in[1].default_value = (0.14, 0.065, 0.038, 1.0)
        nt.links.new(crack_col_ramp.outputs["Color"], crack_mix.inputs["Factor"])
        nt.links.new(rgba_out, c_in[0])
        nt.links.new(c_out, bsdf.inputs["Base Color"])

        # Only sparse organic potholes open through to Mars soil
        pothole_ramp = nt.nodes.new("ShaderNodeValToRGB")
        pothole_ramp.color_ramp.elements[0].position = 0.30
        pothole_ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        pothole_ramp.color_ramp.elements[1].position = 0.36
        pothole_ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        nt.links.new(noise_patch.outputs["Fac"], pothole_ramp.inputs["Fac"])
        nt.links.new(pothole_ramp.outputs["Color"], mix_sh.inputs["Fac"])
    else:
        # Destroyed: bold scattered broken chunks of dark dusty asphalt rubble
        rubble_ramp = nt.nodes.new("ShaderNodeValToRGB")
        rubble_ramp.color_ramp.elements[0].position = 0.49
        rubble_ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        rubble_ramp.color_ramp.elements[1].position = 0.54
        rubble_ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        nt.links.new(noise_patch.outputs["Fac"], rubble_ramp.inputs["Fac"])

        dust_mix = nt.nodes.new("ShaderNodeMix")
        dust_mix.data_type = "RGBA"
        dust_mix.inputs["Factor"].default_value = 0.36
        rgba_in = [i for i in dust_mix.inputs if i.type == "RGBA"]
        rgba_out = [o for o in dust_mix.outputs if o.type == "RGBA"][0]
        rgba_in[1].default_value = (0.22, 0.11, 0.06, 1.0)
        nt.links.new(ramp.outputs["Color"], rgba_in[0])
        nt.links.new(rgba_out, bsdf.inputs["Base Color"])

        nt.links.new(rubble_ramp.outputs["Color"], mix_sh.inputs["Fac"])

    nt.links.new(transp.outputs["BSDF"], mix_sh.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs["Shader"], out.inputs["Surface"])
    return mat


def make_paint_material(state: str) -> bpy.types.Material:
    mat = bpy.data.materials.new(name=f"mat_paint_{state}")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 18.0
    noise.inputs["Detail"].default_value = 6.0

    rgb = (0.72, 0.56, 0.06, 1.0) if state == "intact" else (0.56, 0.44, 0.08, 1.0)
    iso.set_input(bsdf, ("Base Color",), rgb)
    iso.set_input(bsdf, ("Roughness",), 0.72)

    if state == "intact":
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        return mat

    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix_sh = nt.nodes.new("ShaderNodeMixShader")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    lo = 0.44 if state == "decayed" else 0.64
    ramp.color_ramp.elements[0].position = lo
    ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp.color_ramp.elements[1].position = lo + 0.08
    ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mix_sh.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix_sh.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs["Shader"], out.inputs["Surface"])
    return mat


def build_ribbon(
    name: str,
    centerline: list[tuple[float, float]],
    half_w: float,
    height: float,
    z_base: float,
    mat: bpy.types.Material,
) -> bpy.types.Object:
    """Extrude a beveled flat asphalt ribbon along a 2D XY centerline."""
    bm = bmesh.new()
    n_pts = len(centerline)
    # 4-vertex cross-section per centerline point: outer-left bottom, inner-left top, inner-right top, outer-right bottom
    bevel = min(0.016, half_w * 0.25)
    rings: list[list[bmesh.types.BMVert]] = []

    for i, (px, py) in enumerate(centerline):
        if i == 0:
            tx, ty = centerline[1][0] - px, centerline[1][1] - py
        elif i == n_pts - 1:
            tx, ty = px - centerline[i - 1][0], py - centerline[i - 1][1]
        else:
            tx, ty = centerline[i + 1][0] - centerline[i - 1][0], centerline[i + 1][1] - centerline[i - 1][1]
        tlen = math.hypot(tx, ty) or 1.0
        tx /= tlen
        ty /= tlen
        rx, ry = -ty, tx

        profile = [
            (-half_w, z_base),
            (-(half_w - bevel), z_base + height),
            ((half_w - bevel), z_base + height),
            (half_w, z_base),
        ]
        rings.append([bm.verts.new((px + rx * u, py + ry * u, z)) for u, z in profile])

    for i in range(n_pts - 1):
        a = rings[i]
        b = rings[i + 1]
        for k in range(3):
            bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
        # Bottom face
        bm.faces.new((a[3], a[0], b[0], b[3]))

    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(f"{name}Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    return obj


def add_dashed_centerline(
    prefix: str,
    centerline: list[tuple[float, float]],
    mat_paint: bpy.types.Material,
    dash_len: float = 0.068,
    gap_len: float = 0.068,
    z_top: float = ROAD_H + 0.002,
    skip_center_r: float = 0.0,
) -> None:
    cum = [0.0]
    for i in range(1, len(centerline)):
        cum.append(cum[-1] + math.hypot(centerline[i][0] - centerline[i - 1][0], centerline[i][1] - centerline[i - 1][1]))
    total = cum[-1]
    step = dash_len + gap_len
    s = gap_len * 0.5
    idx = 0
    while s + dash_len * 0.5 < total:
        sc = s + dash_len * 0.5
        for j in range(1, len(centerline)):
            if cum[j] >= sc:
                seg = max(1e-6, cum[j] - cum[j - 1])
                frac = (sc - cum[j - 1]) / seg
                px = centerline[j - 1][0] + (centerline[j][0] - centerline[j - 1][0]) * frac
                py = centerline[j - 1][1] + (centerline[j][1] - centerline[j - 1][1]) * frac
                if skip_center_r <= 0.0 or math.hypot(px, py) > skip_center_r:
                    ang = math.atan2(centerline[j][1] - centerline[j - 1][1], centerline[j][0] - centerline[j - 1][0])
                    iso.add_cube(
                        f"{prefix}_Dash_{idx}",
                        scale=(dash_len, 0.015, 0.003),
                        location=(px, py, z_top),
                        rotation=(0.0, 0.0, ang),
                        mat=mat_paint,
                        bevel=0.0,
                    )
                break
        s += step
        idx += 1


def clear_road_geometry() -> None:
    for obj in list(bpy.data.objects):
        if obj.name not in ("IsoCamera", "KeySun", "CoolFill", "MarsBounce", "ShadowCatcher"):
            bpy.data.objects.remove(obj, do_unlink=True)


def build_road_variant(
    kind: str,
    dirs: tuple[str, ...],
    m_road: bpy.types.Material,
    m_paint: bpy.types.Material,
) -> None:
    end_r = 0.502

    if kind == "diagonal":
        # Clean straight diagonal road connecting adjacent edge midpoints (matches road_diagonals.png!)
        ax, ay, _ = DIR_VEC[dirs[0]]
        bx, by, _ = DIR_VEC[dirs[1]]
        p0 = (ax * end_r, ay * end_r)
        p1 = (bx * end_r, by * end_r)
        # Slightly extend ends by 0.02 along direction? No — exact mitered cut at tile edge!
        pts = [p0, ((p0[0] + p1[0]) * 0.5, (p0[1] + p1[1]) * 0.5), p1]
        build_ribbon("DiagRoad", pts, ROAD_HALF_W * 0.92, ROAD_H, 0.0, m_road)
        add_dashed_centerline("Diag", pts, m_paint, dash_len=0.055, gap_len=0.055)
        return

    if kind == "bend":
        ax, ay, _ = DIR_VEC[dirs[0]]
        bx, by, _ = DIR_VEC[dirs[1]]
        elbow_r = 0.30
        cx, cy = (ax + bx) * elbow_r, (ay + by) * elbow_r
        pts: list[tuple[float, float]] = [(ax * end_r, ay * end_r), (ax * elbow_r, ay * elbow_r)]
        n_arc = 14
        for k in range(1, n_arc):
            th = (math.pi * 0.5) * (k / n_arc)
            vx = -bx * math.cos(th) - ax * math.sin(th)
            vy = -by * math.cos(th) - ay * math.sin(th)
            pts.append((cx + vx * elbow_r, cy + vy * elbow_r))
        pts.extend([(bx * elbow_r, by * elbow_r), (bx * end_r, by * end_r)])
        build_ribbon("BendRoad", pts, ROAD_HALF_W, ROAD_H, 0.0, m_road)
        add_dashed_centerline("Bend", pts, m_paint, dash_len=0.058, gap_len=0.058)
        return

    # Straight, Tee, or 4-way Intersection
    is_junction = len(dirs) >= 3
    if is_junction:
        # Central square junction pad (raised by 0.0005 above arms to guarantee zero Cycles Z-fighting)
        iso.add_cube(
            "JunctionPad",
            scale=(ROAD_HALF_W * 2.0, ROAD_HALF_W * 2.0, ROAD_H + 0.0005),
            location=(0.0, 0.0, (ROAD_H + 0.0005) * 0.5),
            mat=m_road,
            bevel=0.002,
        )
        # Yellow safety box markings around the junction square matching data/structures/roads.png
        box_r = ROAD_HALF_W * 0.86
        for side_ang in (0.0, 90.0, 180.0, 270.0):
            rad = math.radians(side_ang)
            iso.add_cube(
                f"BoxLine_{int(side_ang)}",
                scale=(0.014, box_r * 2.0, 0.003),
                location=(math.cos(rad) * box_r, math.sin(rad) * box_r, ROAD_H + 0.002),
                rotation=(0.0, 0.0, rad),
                mat=m_paint,
                bevel=0.0,
            )

    for d_name in dirs:
        dx, dy, _ = DIR_VEC[d_name]
        # Start each arm cleanly outside the central JunctionPad to prevent coplanar Z-fighting in Cycles!
        start_r = (ROAD_HALF_W - 0.004) if is_junction else 0.0
        pts = [(dx * start_r, dy * start_r), (dx * end_r, dy * end_r)]
        build_ribbon(f"Arm_{d_name}", pts, ROAD_HALF_W, ROAD_H, 0.0, m_road)
        add_dashed_centerline(
            f"Arm_{d_name}",
            [(0.0, 0.0), (dx * end_r, dy * end_r)],
            m_paint,
            dash_len=0.060,
            gap_len=0.062,
            skip_center_r=ROAD_HALF_W * 1.05 if is_junction else 0.0,
        )


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    for state in ("intact", "decayed", "destroyed"):
        m_road = make_asphalt_material(state)
        m_paint = make_paint_material(state)
        for v_name, kind, dirs in VARIANTS:
            clear_road_geometry()
            build_road_variant(kind, dirs, m_road, m_paint)
            out_path = FRAMES_DIR / f"{state}_{v_name}.png"
            bpy.context.scene.render.filepath = str(out_path)
            bpy.ops.render.render(write_still=True)
            print(f"Rendered {out_path}", flush=True)

    print("All 45 HD road frames rendered successfully.", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
