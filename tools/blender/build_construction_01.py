#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD construction_01 (6f loop).

Matched faithfully to data/structures/construction_01.png (surface construction site):
  - Circular steel/concrete foundation pad with recessed dark earth pit
  - Raised burnt-orange circular collar with 4 cardinal tube-stub docking arms
  - Central brushed-steel geodesic dome rebar frame under assembly
  - Cobalt-blue cargo crates & yellow-amber generator container around perimeter
  - 4 slim perimeter work floodlight masts with warm glowing lamps + brown pipe bundle
  - Tall lattice construction tower crane with olive-green cab, white lattice jib & hook
  - 6f animation: blinking orange-red crane apex beacon (f0..f1), gentle jib swing (+/-5 deg),
    welding-arc flash inside geodesic frame (f2, f4), subtle floodlight pulse
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "construction_01")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def _add_cargo_crate(name: str, loc: tuple[float, float, float], size: tuple[float, float, float], rot_z: float, m_body, m_trim) -> None:
    sx, sy, sz = size
    cx, cy, cz = loc
    iso.add_cube(name, scale=size, location=(cx, cy, cz + sz * 0.5), rotation=(0.0, 0.0, rot_z), mat=m_body, bevel=0.004)
    # Thin trim frame band along top
    iso.add_cube(f"{name}_Top", scale=(sx * 1.04, sy * 1.04, 0.008), location=(cx, cy, cz + sz + 0.001), rotation=(0.0, 0.0, rot_z), mat=m_trim, bevel=0.001)


def _add_geodesic_frame(cx: float, cy: float, cz: float, r: float, h: float, mat) -> None:
    rings = [
        (r, cz + 0.008),
        (r * 0.80, cz + h * 0.52),
        (0.012, cz + h),
    ]
    n_seg = 6
    pts_rings = []
    for ri, (rr, rz) in enumerate(rings):
        ring_pts = []
        off = (math.pi / n_seg) if ri == 1 else 0.0
        for k in range(n_seg):
            ang = k * (2.0 * math.pi / n_seg) + off
            ring_pts.append((cx + math.cos(ang) * rr, cy + math.sin(ang) * rr, rz))
        pts_rings.append(ring_pts)

    for ri, rpts in enumerate(pts_rings):
        if ri < 2:
            for k in range(n_seg):
                p0 = rpts[k]
                p1 = rpts[(k + 1) % n_seg]
                bh.add_rigid_pipe_segment(f"GeoRing_{ri}_{k}", p0, p1, 0.009, mat, vertices=6)

    for k in range(n_seg):
        p0 = pts_rings[0][k]
        p1 = pts_rings[1][k]
        p1_prev = pts_rings[1][(k - 1) % n_seg]
        bh.add_rigid_pipe_segment(f"GeoStrutA_{k}", p0, p1, 0.0085, mat, vertices=6)
        bh.add_rigid_pipe_segment(f"GeoStrutB_{k}", p0, p1_prev, 0.0085, mat, vertices=6)
        bh.add_rigid_pipe_segment(f"GeoTop_{k}", p1, (cx, cy, cz + h), 0.0085, mat, vertices=6)


def build_construction_01() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_pad = iso.make_metal_material("m_pad", (0.28, 0.31, 0.35), metallic=0.18, roughness=0.72, noise_scale=52.0, bump_strength=0.16, color_var=0.14, dust_factor=0.12)
    m_pit = iso.make_metal_material("m_pit", (0.14, 0.08, 0.05), metallic=0.04, roughness=0.92, noise_scale=64.0, bump_strength=0.22, color_var=0.18)
    m_orange = iso.make_metal_material("m_orange", (0.76, 0.34, 0.03), metallic=0.24, roughness=0.46, noise_scale=44.0, bump_strength=0.10, color_var=0.12, dust_factor=0.08)
    m_steel = iso.make_metal_material("m_steel", (0.58, 0.61, 0.65), metallic=0.62, roughness=0.34, noise_scale=48.0, bump_strength=0.08, color_var=0.08)
    m_dark = iso.make_metal_material("m_dark", (0.08, 0.09, 0.11), metallic=0.48, roughness=0.52, noise_scale=48.0, bump_strength=0.12)
    m_blue_crate = iso.make_metal_material("m_blue_crate", (0.08, 0.22, 0.64), metallic=0.22, roughness=0.42, color_var=0.10)
    m_yellow_gen = iso.make_metal_material("m_yellow_gen", (0.72, 0.62, 0.06), metallic=0.22, roughness=0.46, color_var=0.10)
    m_olive = iso.make_metal_material("m_olive", (0.36, 0.48, 0.26), metallic=0.26, roughness=0.44, color_var=0.08)
    m_rust_pipe = iso.make_metal_material("m_rust_pipe", (0.34, 0.14, 0.04), metallic=0.40, roughness=0.56, color_var=0.14)
    m_white = iso.make_metal_material("m_white", (0.80, 0.82, 0.85), metallic=0.28, roughness=0.38)

    m_flood, flood_bsdf = iso.make_emissive_material("m_flood", (1.0, 0.94, 0.70), strength=2.6)
    m_beacon, beacon_bsdf = iso.make_emissive_material("m_beacon", (1.0, 0.22, 0.04), strength=0.4)
    m_weld, weld_bsdf = iso.make_emissive_material("m_weld", (0.58, 0.92, 1.0), strength=0.0)

    # 1. Foundation slab + recessed dark earth pit + burnt-orange ring collar
    bh.add_cyl("PadOuter", 0.340, 0.016, (0.0, 0.0, 0.008), m_pad, vertices=36)
    bh.add_cyl("PadDarkRing", 0.312, 0.018, (0.0, 0.0, 0.009), m_dark, vertices=36)
    bh.add_cyl("PadGreyRing", 0.275, 0.022, (0.0, 0.0, 0.011), m_pad, vertices=36)
    bh.add_cyl("PitEarth", 0.215, 0.024, (0.0, 0.0, 0.012), m_pit, vertices=32)
    bh.add_torus("CollarOrange", 0.228, 0.028, (0.0, 0.0, 0.036), m_orange, major_seg=36, minor_seg=10)
    bh.add_torus("CollarInner", 0.194, 0.010, (0.0, 0.0, 0.044), m_dark, major_seg=32, minor_seg=8)

    # 4 cardinal orange docking-arm stubs
    for k in range(4):
        ang = math.radians(k * 90.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"ArmStub_{k}", scale=(0.115, 0.078, 0.044), location=(ca * 0.278, sa * 0.278, 0.024), rotation=(0.0, 0.0, ang), mat=m_orange, bevel=0.005)
        iso.add_cube(f"ArmCap_{k}", scale=(0.032, 0.068, 0.032), location=(ca * 0.326, sa * 0.326, 0.022), rotation=(0.0, 0.0, ang), mat=m_pad, bevel=0.003)

    # 2. Central brushed-steel geodesic rebar dome frame under assembly
    _add_geodesic_frame(0.0, 0.0, 0.018, r=0.162, h=0.132, mat=m_steel)

    # 3. Welding arc core + point light inside frame
    bh.add_sphere("WeldArc", 0.020, (0.04, -0.03, 0.072), m_weld, segments=10, rings=8)
    weld_lt_d = bpy.data.lights.new("WeldLight", type="POINT")
    weld_lt_d.color = (0.58, 0.90, 1.0)
    weld_lt_d.energy = 0.0
    weld_lt_d.shadow_soft_size = 0.03
    weld_lt = bpy.data.objects.new("WeldLight", weld_lt_d)
    weld_lt.location = (0.04, -0.03, 0.088)
    iso.link_obj(weld_lt)

    # 4. Yellow generator container + 5 cobalt-blue cargo crates
    _add_cargo_crate("GenYellow", (-0.315, -0.175, 0.0), (0.145, 0.082, 0.068), 0.12, m_yellow_gen, m_dark)
    crates = [
        (-0.285, -0.165, 0.068, (0.064, 0.064, 0.058), 0.05),
        (-0.245, 0.045, 0.0, (0.068, 0.068, 0.064), 0.0),
        (-0.185, -0.255, 0.0, (0.062, 0.062, 0.058), 0.18),
        (0.045, -0.345, 0.0, (0.068, 0.064, 0.056), 0.0),
        (-0.020, -0.352, 0.0, (0.056, 0.056, 0.052), -0.06),
        (0.325, -0.020, 0.0, (0.068, 0.068, 0.062), 0.08),
    ]
    for ci, (cx, cy, cz, csz, crot) in enumerate(crates):
        _add_cargo_crate(f"Crate_{ci}", (cx, cy, cz), csz, crot, m_blue_crate, m_white)

    # Stacked brown pipe bundle at NE pad edge
    iso.add_cube("PipePad", scale=(0.14, 0.11, 0.016), location=(0.08, 0.24, 0.008), mat=m_pad, bevel=0.002)
    for row in range(2):
        for pi in range(3 - row):
            px = 0.035 + pi * 0.026 + row * 0.013
            py = 0.245 - row * 0.008
            pz = 0.028 + row * 0.022
            bh.add_rigid_pipe_segment(f"Pipe_{row}_{pi}", (px - 0.055, py, pz), (px + 0.055, py, pz), 0.012, m_rust_pipe, vertices=8)

    # 5. 4 perimeter work floodlight masts
    for fi, (fx, fy) in enumerate((
        (-0.22, -0.02),
        (0.18, 0.22),
        (0.33, 0.09),
        (-0.06, -0.28),
    )):
        bh.add_cyl(f"FloodPole_{fi}", 0.008, 0.115, (fx, fy, 0.058), m_steel, vertices=8)
        iso.add_cube(f"FloodHead_{fi}", scale=(0.030, 0.018, 0.014), location=(fx, fy, 0.118), rotation=(0.0, 0.25, math.atan2(-fy, -fx)), mat=m_dark, bevel=0.002)
        iso.add_cube(f"FloodLamp_{fi}", scale=(0.012, 0.015, 0.010), location=(fx * 0.96, fy * 0.96, 0.116), rotation=(0.0, 0.25, math.atan2(-fy, -fx)), mat=m_flood, bevel=0.001)

    # 6. Tall lattice construction tower crane with rotating olive cab + white lattice jib
    cx, cy = 0.065, 0.115
    for k in range(4):
        ox = 0.020 if k in (0, 3) else -0.020
        oy = 0.020 if k in (0, 1) else -0.020
        bh.add_cyl(f"CraneLeg_{k}", 0.0045, 0.30, (cx + ox, cy + oy, 0.15), m_steel, vertices=6)
    for zi in range(6):
        z0 = 0.03 + zi * 0.046
        z1 = z0 + 0.046
        bh.add_rigid_pipe_segment(f"CraneCrossA_{zi}", (cx - 0.020, cy - 0.020, z0), (cx + 0.020, cy - 0.020, z1), 0.0028, m_steel, vertices=5)
        bh.add_rigid_pipe_segment(f"CraneCrossB_{zi}", (cx + 0.020, cy - 0.020, z0), (cx + 0.020, cy + 0.020, z1), 0.0028, m_steel, vertices=5)
        bh.add_rigid_pipe_segment(f"CraneCrossC_{zi}", (cx + 0.020, cy + 0.020, z0), (cx - 0.020, cy + 0.020, z1), 0.0028, m_steel, vertices=5)
        bh.add_rigid_pipe_segment(f"CraneCrossD_{zi}", (cx - 0.020, cy + 0.020, z0), (cx - 0.020, cy - 0.020, z1), 0.0028, m_steel, vertices=5)

    jib_pivot = bpy.data.objects.new("CranePivot", None)
    jib_pivot.location = (cx, cy, 0.305)
    iso.link_obj(jib_pivot)

    def _attach(obj):
        obj.parent = jib_pivot
        obj.matrix_parent_inverse = jib_pivot.matrix_world.inverted()
        return obj

    _attach(iso.add_cube("CraneCab", scale=(0.095, 0.056, 0.068), location=(cx, cy, 0.328), mat=m_olive, bevel=0.004))
    _attach(iso.add_cube("CraneCabTop", scale=(0.048, 0.046, 0.055), location=(cx - 0.005, cy, 0.382), mat=m_olive, bevel=0.003))
    _attach(bh.add_cone("CraneApex", 0.018, 0.006, 0.042, (cx - 0.005, cy, 0.428), m_olive, vertices=8))
    _attach(bh.add_sphere("CraneBeacon", 0.014, (cx - 0.005, cy, 0.460), m_beacon, segments=10, rings=8))

    # White lattice jib extending SW + tie cable + hook
    jx_end = cx - 0.235
    jy_end = cy - 0.025
    for side in (-0.016, 0.016):
        _attach(bh.add_rigid_pipe_segment(f"JibBot_{side:+.3f}", (cx - 0.030, cy + side, 0.308), (jx_end, jy_end + side, 0.265), 0.0045, m_white, vertices=6))
    _attach(bh.add_rigid_pipe_segment("JibTop", (cx - 0.030, cy, 0.332), (jx_end, jy_end, 0.282), 0.0048, m_white, vertices=6))
    for ti in range(5):
        f = ti / 4.0
        tx = (cx - 0.030) * (1.0 - f) + jx_end * f
        ty = cy * (1.0 - f) + jy_end * f
        tz_b = 0.308 * (1.0 - f) + 0.265 * f
        tz_t = 0.332 * (1.0 - f) + 0.282 * f
        _attach(bh.add_rigid_pipe_segment(f"JibStrutA_{ti}", (tx, ty - 0.016, tz_b), (tx, ty, tz_t), 0.003, m_white, vertices=5))
        _attach(bh.add_rigid_pipe_segment(f"JibStrutB_{ti}", (tx, ty + 0.016, tz_b), (tx, ty, tz_t), 0.003, m_white, vertices=5))
    # Guy cable from apex to jib tip
    _attach(bh.add_rigid_pipe_segment("JibCable", (cx - 0.005, cy, 0.435), (jx_end + 0.015, jy_end, 0.282), 0.0022, m_dark, vertices=5))
    # Hanging hook block
    _attach(bh.add_rigid_pipe_segment("HookCable", (jx_end + 0.030, jy_end, 0.265), (jx_end + 0.030, jy_end, 0.220), 0.0022, m_dark, vertices=5))
    _attach(iso.add_cube("HookBlock", scale=(0.022, 0.018, 0.028), location=(jx_end + 0.030, jy_end, 0.212), mat=m_steel, bevel=0.002))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        swing = math.sin(2.0 * math.pi * t) * 5.0
        jib_pivot.rotation_euler = (0.0, 0.0, math.radians(swing))
        iso.set_input(beacon_bsdf, ("Emission Strength",), 4.6 if i in (0, 1) else 0.35)
        welding = i in (2, 4)
        iso.set_input(weld_bsdf, ("Emission Strength",), 7.5 if welding else 0.0)
        weld_lt_d.energy = 0.85 if welding else 0.0
        iso.set_input(flood_bsdf, ("Emission Strength",), 2.3 + 0.5 * math.sin(2.0 * math.pi * t))
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_construction_01()
