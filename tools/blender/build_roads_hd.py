#!/usr/bin/env python3
"""Calibrated 256x128 HD Blender 4.0 builder for OutpostHD Roads v2 (intact, decayed, destroyed).

Upgrades from v1:
  - Seamless edge-mitered straight & diagonal segments flush along x = +-0.502 / y = +-0.502
    (zero straight<->diagonal sawtooth notch).
  - Raised segmented concrete curbs with expansion joints + crushed basalt/Mars gravel embankment.
  - Subtle darkened haul-truck wheel tracks + weathered ochre-amber colony dashes.
  - All 15 road shapes x 3 wear states = 45 frames rendered into .build/blender_frames/roads_hd/.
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
    "E": (1.0, 0.0),
    "N": (0.0, 1.0),
    "W": (-1.0, 0.0),
    "S": (0.0, -1.0),
}

# Exact cross-section matching approved v2 mockup
ROAD_HALF_W = 0.136
CURB_W = 0.024
SHOULDER_EXTRA = 0.056
ROAD_H = 0.008
CURB_H = 0.015
SHOULDER_H = 0.0045
END_R = 0.502

VARIANTS: list[tuple[str, str, tuple[str, ...]]] = [
    ("intersection", "junction", ("N", "E", "S", "W")),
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
    ("tee-nes", "junction", ("N", "E", "S")),
    ("tee-esw", "junction", ("E", "S", "W")),
    ("tee-swn", "junction", ("S", "W", "N")),
    ("tee-wne", "junction", ("W", "N", "E")),
]


def try_enable_gpu(scene: bpy.types.Scene) -> str:
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dt in ("HIP", "CUDA", "OPTIX", "ONEAPI"):
            try:
                prefs.compute_device_type = dt
                prefs.get_devices()
                gpu_devs = [d for d in prefs.devices if d.type != "CPU"]
                if gpu_devs:
                    for d in prefs.devices:
                        d.use = (d.type != "CPU")
                    scene.cycles.device = "GPU"
                    return f"GPU:{dt} ({[d.name for d in gpu_devs]})"
            except Exception:
                continue
    except Exception:
        pass
    scene.cycles.device = "CPU"
    return "CPU"


def make_road_tarmac_mat(state: str) -> bpy.types.Material:
    mat = bpy.data.materials.new(f"mat_haulway_tarmac_{state}")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    grain = nt.nodes.new("ShaderNodeTexNoise")
    dust_n = nt.nodes.new("ShaderNodeTexNoise")
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    bump = nt.nodes.new("ShaderNodeBump")

    grain.inputs["Scale"].default_value = 140.0
    grain.inputs["Detail"].default_value = 10.0
    grain.inputs["Roughness"].default_value = 0.82

    dust_n.inputs["Scale"].default_value = 11.0 if state == "intact" else 13.0
    dust_n.inputs["Detail"].default_value = 6.0
    dust_n.inputs["Roughness"].default_value = 0.68

    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = 12.0 if state == "intact" else (9.5 if state == "decayed" else 7.5)

    ramp.color_ramp.elements[0].position = 0.20
    ramp.color_ramp.elements[0].color = (0.042, 0.040, 0.044, 1.0)
    ramp.color_ramp.elements[1].position = 0.82
    ramp.color_ramp.elements[1].color = (0.115, 0.106, 0.102, 1.0)

    cr_ramp = nt.nodes.new("ShaderNodeValToRGB")
    if state == "intact":
        cr_ramp.color_ramp.elements[0].position = 0.008
        cr_ramp.color_ramp.elements[0].color = (0.55, 0.55, 0.55, 1.0)
        cr_ramp.color_ramp.elements[1].position = 0.032
        cr_ramp.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)
    else:
        cr_ramp.color_ramp.elements[0].position = 0.015
        cr_ramp.color_ramp.elements[0].color = (0.95, 0.95, 0.95, 1.0)
        cr_ramp.color_ramp.elements[1].position = 0.068
        cr_ramp.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)

    dust_ramp = nt.nodes.new("ShaderNodeValToRGB")
    dust_ramp.color_ramp.elements[0].position = 0.44 if state == "intact" else 0.30
    dust_ramp.color_ramp.elements[0].color = (0.08, 0.08, 0.08, 1.0) if state == "intact" else (0.24, 0.24, 0.24, 1.0)
    dust_ramp.color_ramp.elements[1].position = 0.82
    dust_ramp.color_ramp.elements[1].color = (0.42, 0.42, 0.42, 1.0) if state == "intact" else (0.62, 0.62, 0.62, 1.0)

    mix_dust = nt.nodes.new("ShaderNodeMix")
    mix_dust.data_type = "RGBA"
    d_in = [i for i in mix_dust.inputs if i.type == "RGBA"]
    d_out = [o for o in mix_dust.outputs if o.type == "RGBA"][0]
    d_in[1].default_value = (0.21, 0.095, 0.052, 1.0)

    mix_cr = nt.nodes.new("ShaderNodeMix")
    mix_cr.data_type = "RGBA"
    c_in = [i for i in mix_cr.inputs if i.type == "RGBA"]
    c_out = [o for o in mix_cr.outputs if o.type == "RGBA"][0]
    c_in[1].default_value = (0.05, 0.025, 0.015, 1.0) if state == "intact" else (0.14, 0.062, 0.036, 1.0)

    bump.inputs["Strength"].default_value = 0.36 if state == "intact" else 0.48
    bump.inputs["Distance"].default_value = 0.010

    iso.set_input(bsdf, ("Metallic",), 0.04)
    iso.set_input(bsdf, ("Roughness",), 0.92)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.16)

    nt.links.new(tc.outputs["Object"], grain.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], dust_n.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])

    nt.links.new(grain.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(dust_n.outputs["Fac"], dust_ramp.inputs["Fac"])
    nt.links.new(vor.outputs["Distance"], cr_ramp.inputs["Fac"])

    nt.links.new(dust_ramp.outputs["Color"], mix_dust.inputs["Factor"])
    nt.links.new(ramp.outputs["Color"], d_in[0])
    nt.links.new(cr_ramp.outputs["Color"], mix_cr.inputs["Factor"])
    nt.links.new(d_out, c_in[0])
    nt.links.new(c_out, bsdf.inputs["Base Color"])

    nt.links.new(grain.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

    if state == "intact":
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        return mat

    # Decayed / Destroyed: alpha-cutout potholes & rubble chunks
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix_sh = nt.nodes.new("ShaderNodeMixShader")
    cut_ramp = nt.nodes.new("ShaderNodeValToRGB")
    if state == "decayed":
        cut_ramp.color_ramp.elements[0].position = 0.30
        cut_ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        cut_ramp.color_ramp.elements[1].position = 0.37
        cut_ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    else:
        cut_ramp.color_ramp.elements[0].position = 0.50
        cut_ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        cut_ramp.color_ramp.elements[1].position = 0.56
        cut_ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)

    nt.links.new(dust_n.outputs["Fac"], cut_ramp.inputs["Fac"])
    nt.links.new(cut_ramp.outputs["Color"], mix_sh.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix_sh.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs["Shader"], out.inputs["Surface"])
    return mat


def make_curb_mat(state: str) -> bpy.types.Material:
    dust = 0.38 if state == "intact" else (0.55 if state == "decayed" else 0.68)
    base = (0.24, 0.22, 0.20) if state == "intact" else (0.20, 0.16, 0.14)
    return iso.make_metal_material(
        f"mat_haulway_curb_{state}",
        base_rgb=base,
        metallic=0.10,
        roughness=0.88,
        noise_scale=68.0,
        bump_strength=0.30 if state == "intact" else 0.42,
        color_var=0.24,
        ao_factor=0.90,
        dust_factor=dust,
    )


def make_shoulder_mat(state: str) -> bpy.types.Material:
    mat = iso.make_metal_material(
        f"mat_haulway_shoulder_{state}",
        base_rgb=(0.18, 0.095, 0.058),
        metallic=0.02,
        roughness=0.96,
        noise_scale=110.0,
        bump_strength=0.38,
        color_var=0.28,
        ao_factor=0.85,
        dust_factor=0.45 if state == "intact" else 0.62,
    )
    if state != "destroyed":
        return mat
    nt = mat.node_tree
    out = [n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"][0]
    bsdf = [n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"][0]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 12.0
    noise.inputs["Detail"].default_value = 6.0
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.42
    ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp.color_ramp.elements[1].position = 0.50
    ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix_sh = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mix_sh.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix_sh.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs["Shader"], out.inputs["Surface"])
    return mat


def make_tire_mat() -> bpy.types.Material:
    return iso.make_metal_material(
        "mat_haulway_tire",
        base_rgb=(0.032, 0.030, 0.032),
        metallic=0.02,
        roughness=0.95,
        noise_scale=90.0,
        bump_strength=0.18,
        color_var=0.15,
        ao_factor=0.6,
        dust_factor=0.16,
    )


def make_weathered_paint_mat(state: str) -> bpy.types.Material:
    mat = bpy.data.materials.new(f"mat_haulway_paint_{state}")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 34.0
    noise.inputs["Detail"].default_value = 7.0
    noise.inputs["Roughness"].default_value = 0.78

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.28
    ramp.color_ramp.elements[0].color = (0.28, 0.20, 0.06, 1.0)
    ramp.color_ramp.elements[1].position = 0.72
    ramp.color_ramp.elements[1].color = (0.58, 0.42, 0.08, 1.0) if state == "intact" else (0.46, 0.34, 0.08, 1.0)

    iso.set_input(bsdf, ("Roughness",), 0.88)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.14)
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])

    if state == "intact":
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        return mat

    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    mix_sh = nt.nodes.new("ShaderNodeMixShader")
    cut = nt.nodes.new("ShaderNodeValToRGB")
    lo = 0.42 if state == "decayed" else 0.64
    cut.color_ramp.elements[0].position = lo
    cut.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    cut.color_ramp.elements[1].position = lo + 0.09
    cut.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(noise.outputs["Fac"], cut.inputs["Fac"])
    nt.links.new(cut.outputs["Color"], mix_sh.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix_sh.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs["Shader"], out.inputs["Surface"])
    return mat


def build_swept_profile(
    name: str,
    rings_xy: list[tuple[tuple[float, float], tuple[float, float]]],
    mat: bpy.types.Material,
    z_bot: float,
    z_top: float,
    bevel_frac: float = 0.08,
    cap_ends: bool = False,
) -> bpy.types.Object:
    bm = bmesh.new()
    v_rings = []
    for (lx, ly), (rx, ry) in rings_xy:
        dx, dy = rx - lx, ry - ly
        ilx = lx + dx * bevel_frac
        ily = ly + dy * bevel_frac
        irx = rx - dx * bevel_frac
        iry = ry - dy * bevel_frac
        v_rings.append([
            bm.verts.new((lx, ly, z_bot)),
            bm.verts.new((ilx, ily, z_top)),
            bm.verts.new((irx, iry, z_top)),
            bm.verts.new((rx, ry, z_bot)),
        ])

    for i in range(len(v_rings) - 1):
        a, b = v_rings[i], v_rings[i + 1]
        for k in range(3):
            bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
        bm.faces.new((a[3], a[0], b[0], b[3]))
    if cap_ends:
        bm.faces.new(list(reversed(v_rings[0])))
        bm.faces.new(v_rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(f"{name}Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    return obj


def oriented_edge_station(
    d_name: str, w: float, right_xy: tuple[float, float], r: float = END_R
) -> tuple[tuple[float, float], tuple[float, float]]:
    dx, dy = DIR_VEC[d_name]
    px, py = -dy, dx
    cx, cy = dx * r, dy * r
    p_a = (cx - px * w, cy - py * w)
    p_b = (cx + px * w, cy + py * w)
    if (p_b[0] - p_a[0]) * right_xy[0] + (p_b[1] - p_a[1]) * right_xy[1] < 0:
        return p_b, p_a
    return p_a, p_b


def lerp_station(s0, s1, t):
    return (
        (s0[0][0] + (s1[0][0] - s0[0][0]) * t, s0[0][1] + (s1[0][1] - s0[0][1]) * t),
        (s0[1][0] + (s1[1][0] - s0[1][0]) * t, s0[1][1] + (s1[1][1] - s0[1][1]) * t),
    )


def sub_band(st, f0: float, f1: float):
    (lx, ly), (rx, ry) = st
    return (
        (lx + (rx - lx) * f0, ly + (ry - ly) * f0),
        (lx + (rx - lx) * f1, ly + (ry - ly) * f1),
    )


def add_station_road(
    prefix: str,
    stations_road: list[tuple[tuple[float, float], tuple[float, float]]],
    stations_sh: list[tuple[tuple[float, float], tuple[float, float]]],
    mats: dict[str, bpy.types.Material],
    state: str,
    n_curb_segs: int = 5,
    skip_center_r: float = 0.0,
) -> None:
    cf = CURB_W / (ROAD_HALF_W * 2.0)

    build_swept_profile(f"{prefix}_Shoulder", stations_sh, mats["shoulder"], 0.0, SHOULDER_H, bevel_frac=0.22, cap_ends=False)
    build_swept_profile(
        f"{prefix}_Tarmac",
        [sub_band(s, cf * 0.5, 1.0 - cf * 0.5) for s in stations_road],
        mats["tarmac"],
        0.0,
        ROAD_H,
        bevel_frac=0.04,
        cap_ends=False,
    )

    if state != "destroyed":
        for t_idx, (u0, u1) in enumerate(((0.24, 0.36), (0.64, 0.76))):
            build_swept_profile(
                f"{prefix}_Tire_{t_idx}",
                [sub_band(s, u0, u1) for s in stations_road],
                mats["tire"],
                ROAD_H - 0.0005,
                ROAD_H + 0.0007,
                bevel_frac=0.15,
                cap_ends=False,
            )

    # Segmented raised concrete curbs along the swept polyline
    # Compute cumulative length of centerline
    centers = [((s[0][0] + s[1][0]) * 0.5, (s[0][1] + s[1][1]) * 0.5) for s in stations_road]
    cum = [0.0]
    for i in range(1, len(centers)):
        cum.append(cum[-1] + math.hypot(centers[i][0] - centers[i - 1][0], centers[i][1] - centers[i - 1][1]))
    tot = cum[-1]

    def sample_station(dist: float):
        if dist <= 0.0:
            return stations_road[0]
        if dist >= tot:
            return stations_road[-1]
        for j in range(1, len(cum)):
            if cum[j] >= dist:
                seg = max(1e-6, cum[j] - cum[j - 1])
                return lerp_station(stations_road[j - 1], stations_road[j], (dist - cum[j - 1]) / seg)
        return stations_road[-1]

    for side_idx, (f0, f1) in enumerate(((0.0, cf), (1.0 - cf, 1.0))):
        for k in range(n_curb_segs):
            # Destroyed roads lose some curb blocks cleanly
            if state == "destroyed" and (k + side_idx) % 2 == 1:
                continue
            d0 = (k / n_curb_segs) * tot + (0.008 if k > 0 else 0.0)
            d1 = ((k + 1) / n_curb_segs) * tot - (0.008 if k < n_curb_segs - 1 else 0.0)
            seg_rings = [sub_band(sample_station(d0), f0, f1)]
            for j in range(1, len(cum) - 1):
                if d0 < cum[j] < d1:
                    seg_rings.append(sub_band(stations_road[j], f0, f1))
            seg_rings.append(sub_band(sample_station(d1), f0, f1))
            curb_h = CURB_H if state != "destroyed" else CURB_H * (0.68 if k % 2 == 0 else 0.90)
            build_swept_profile(
                f"{prefix}_Curb_{side_idx}_{k}",
                seg_rings,
                mats["curb"],
                0.0,
                curb_h,
                bevel_frac=0.18,
                cap_ends=(0 < k < n_curb_segs - 1),
            )

    # Dashed weathered ochre-amber centerline
    n_dash = max(2, int(round(tot / 0.145)))
    for k in range(n_dash):
        dc = ((k + 0.5) / n_dash) * tot
        st_c = sample_station(dc)
        st_a = sample_station(max(0.0, dc - 0.01))
        st_b = sample_station(min(tot, dc + 0.01))
        px = (st_c[0][0] + st_c[1][0]) * 0.5
        py = (st_c[0][1] + st_c[1][1]) * 0.5
        if skip_center_r > 0.0 and math.hypot(px, py) <= skip_center_r:
            continue
        ax = (st_a[0][0] + st_a[1][0]) * 0.5
        ay = (st_a[0][1] + st_a[1][1]) * 0.5
        bx = (st_b[0][0] + st_b[1][0]) * 0.5
        by = (st_b[0][1] + st_b[1][1]) * 0.5
        ang = math.atan2(by - ay, bx - ax)
        iso.add_cube(
            f"{prefix}_Dash_{k}",
            scale=(0.058, 0.013, 0.0022),
            location=(px, py, ROAD_H + 0.0012),
            rotation=(0.0, 0.0, ang),
            mat=mats["paint"],
            bevel=0.0,
        )


def build_straight_or_diag(d_from: str, d_to: str, mats: dict[str, bpy.types.Material], state: str) -> None:
    fx, fy = DIR_VEC[d_from]
    tx, ty = DIR_VEC[d_to]
    vx, vy = tx - fx, ty - fy
    vlen = math.hypot(vx, vy) or 1.0
    right_xy = (vy / vlen, -vx / vlen)

    st0 = oriented_edge_station(d_from, ROAD_HALF_W, right_xy)
    st1 = oriented_edge_station(d_to, ROAD_HALF_W, right_xy)
    sh0 = oriented_edge_station(d_from, ROAD_HALF_W + SHOULDER_EXTRA, right_xy)
    sh1 = oriented_edge_station(d_to, ROAD_HALF_W + SHOULDER_EXTRA, right_xy)
    n_segs = 5 if (abs(fx + tx) < 0.01 and abs(fy + ty) < 0.01) else 4
    add_station_road("Seg", [st0, st1], [sh0, sh1], mats, state, n_curb_segs=n_segs)


def build_bend(d_from: str, d_to: str, mats: dict[str, bpy.types.Material], state: str) -> None:
    ax, ay = DIR_VEC[d_from]
    bx, by = DIR_VEC[d_to]
    elbow_r = 0.28
    cx, cy = (ax + bx) * elbow_r, (ay + by) * elbow_r

    pts: list[tuple[float, float]] = [(ax * END_R, ay * END_R), (ax * elbow_r, ay * elbow_r)]
    n_arc = 14
    for k in range(1, n_arc):
        th = (math.pi * 0.5) * (k / n_arc)
        vx = -bx * math.cos(th) - ax * math.sin(th)
        vy = -by * math.cos(th) - ay * math.sin(th)
        pts.append((cx + vx * elbow_r, cy + vy * elbow_r))
    pts.extend([(bx * elbow_r, by * elbow_r), (bx * END_R, by * END_R)])

    def make_stations(half_w: float):
        sts = []
        n = len(pts)
        for i, (px, py) in enumerate(pts):
            if i == 0:
                tx, ty = pts[1][0] - px, pts[1][1] - py
            elif i == n - 1:
                tx, ty = px - pts[i - 1][0], py - pts[i - 1][1]
            else:
                tx, ty = pts[i + 1][0] - pts[i - 1][0], pts[i + 1][1] - pts[i - 1][1]
            tlen = math.hypot(tx, ty) or 1.0
            rx, ry = ty / tlen, -tx / tlen
            sts.append(((px - rx * half_w, py - ry * half_w), (px + rx * half_w, py + ry * half_w)))
        return sts

    add_station_road("Bend", make_stations(ROAD_HALF_W), make_stations(ROAD_HALF_W + SHOULDER_EXTRA), mats, state, n_curb_segs=5)


def build_junction(dirs: tuple[str, ...], mats: dict[str, bpy.types.Material], state: str) -> None:
    sh_hw = ROAD_HALF_W + SHOULDER_EXTRA
    # Central shoulder pad & tarmac pad (slight Z bump on pad avoids coplanar Z-fighting)
    iso.add_cube(
        "JctShoulderPad",
        scale=(sh_hw * 2.0, sh_hw * 2.0, SHOULDER_H),
        location=(0.0, 0.0, SHOULDER_H * 0.5),
        mat=mats["shoulder"],
        bevel=0.004,
    )
    iso.add_cube(
        "JctTarmacPad",
        scale=(ROAD_HALF_W * 2.0, ROAD_HALF_W * 2.0, ROAD_H + 0.0004),
        location=(0.0, 0.0, (ROAD_H + 0.0004) * 0.5),
        mat=mats["tarmac"],
        bevel=0.002,
    )

    # Junction safety box markings (subtle weathered ochre)
    box_r = ROAD_HALF_W * 0.78
    for side_ang in (0.0, 90.0, 180.0, 270.0):
        rad = math.radians(side_ang)
        iso.add_cube(
            f"JctBox_{int(side_ang)}",
            scale=(0.012, box_r * 2.0, 0.0022),
            location=(math.cos(rad) * box_r, math.sin(rad) * box_r, ROAD_H + 0.0014),
            rotation=(0.0, 0.0, rad),
            mat=mats["paint"],
            bevel=0.0,
        )

    # Continuous back curb closing the unconnected 4th side on Tees
    for d_name, (dx, dy) in DIR_VEC.items():
        if d_name in dirs:
            continue
        px, py = -dy, dx
        hw = ROAD_HALF_W
        cx, cy = dx * (ROAD_HALF_W - CURB_W * 0.5), dy * (ROAD_HALF_W - CURB_W * 0.5)
        ang = math.atan2(py, px)
        iso.add_cube(
            f"BackCurb_{d_name}",
            scale=(hw * 2.0, CURB_W, CURB_H),
            location=(cx, cy, CURB_H * 0.5),
            rotation=(0.0, 0.0, ang),
            mat=mats["curb"],
            bevel=0.002,
        )

    # Build each arm from just inside the central pad to END_R (flush on tile edge)
    start_r = ROAD_HALF_W - 0.004
    for d_name in dirs:
        dx, dy = DIR_VEC[d_name]
        right_xy = (dy, -dx)
        st_end = oriented_edge_station(d_name, ROAD_HALF_W, right_xy, r=END_R)
        st_in = oriented_edge_station(d_name, ROAD_HALF_W, right_xy, r=start_r)
        sh_end = oriented_edge_station(d_name, sh_hw, right_xy, r=END_R)
        sh_in = oriented_edge_station(d_name, sh_hw, right_xy, r=start_r)
        add_station_road(f"Arm_{d_name}", [st_in, st_end], [sh_in, sh_end], mats, state, n_curb_segs=2, skip_center_r=ROAD_HALF_W * 0.92)


def clear_road_geometry() -> None:
    for obj in list(bpy.data.objects):
        if obj.name not in ("IsoCamera", "KeySun", "CoolFill", "MarsBounce", "ShadowCatcher"):
            bpy.data.objects.remove(obj, do_unlink=True)


def main() -> int:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    dev_info = try_enable_gpu(scene)
    print(f"CYCLES_DEVICE={dev_info}", flush=True)

    m_tire = make_tire_mat()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    for state in ("intact", "decayed", "destroyed"):
        mats = {
            "tarmac": make_road_tarmac_mat(state),
            "curb": make_curb_mat(state),
            "shoulder": make_shoulder_mat(state),
            "tire": m_tire,
            "paint": make_weathered_paint_mat(state),
        }
        for v_name, kind, dirs in VARIANTS:
            clear_road_geometry()
            if kind in ("straight", "diagonal"):
                build_straight_or_diag(dirs[0], dirs[1], mats, state)
            elif kind == "bend":
                build_bend(dirs[0], dirs[1], mats, state)
            else:
                build_junction(dirs, mats, state)
            out_path = FRAMES_DIR / f"{state}_{v_name}.png"
            scene.render.filepath = str(out_path)
            bpy.ops.render.render(write_still=True)
            print(f"Rendered {out_path.name}", flush=True)

    print("All 45 HD road v2 frames rendered successfully.", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
