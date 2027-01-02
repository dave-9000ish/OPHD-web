#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Nursery (nursery_01).

Matched faithfully to assets/ui/guide_structures/nursery.png:
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - 4 angled copper-brown A-frame diagonal ladder support struts with concrete footings
  - Elevated circular brushed-silver & terracotta habitat saucer with royal-blue band,
    continuous sky-blue/white observation windows with mullions, radial olive wedge ribs
  - Agridome-style miniature rooftop botanical terrarium: recessed rough soil bed, seeded
    multi-tone green shrubs, tiny colorful blossom clusters, central play-tree & glowing
    skylight ring with warm accent lighting
"""

from __future__ import annotations

import math
import os
import random
import sys
from pathlib import Path

import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "nursery_01")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_nursery_01() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.54, noise_scale=48.0, bump_strength=0.14, dust_factor=0.05)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.03)
    m_tan = iso.make_metal_material("m_tan", (0.50, 0.27, 0.16), metallic=0.18, roughness=0.50, noise_scale=46.0, bump_strength=0.12, color_var=0.12, dust_factor=0.04)
    m_soil = iso.make_metal_material("m_soil", (0.14, 0.09, 0.05), metallic=0.02, roughness=0.92, noise_scale=68.0, bump_strength=0.22, color_var=0.20)
    m_blue = iso.make_metal_material("m_blue", (0.08, 0.24, 0.68), metallic=0.30, roughness=0.36, color_var=0.08)
    m_white = iso.make_metal_material("m_white", (0.80, 0.82, 0.85), metallic=0.12, roughness=0.36, color_var=0.06)
    m_olive = iso.make_metal_material("m_olive", (0.18, 0.17, 0.12), metallic=0.30, roughness=0.54, color_var=0.14)
    m_grey = iso.make_metal_material("m_grey", (0.34, 0.36, 0.39), metallic=0.36, roughness=0.44, color_var=0.10)
    m_ice_win = bh.make_emissive("m_ice_win", (0.60, 0.90, 1.0), strength=2.0)

    m_p_deep = iso.make_metal_material("m_p_deep", (0.04, 0.26, 0.04), metallic=0.02, roughness=0.78, color_var=0.18)
    m_p_bright = iso.make_metal_material("m_p_bright", (0.14, 0.50, 0.08), metallic=0.02, roughness=0.72, color_var=0.18)
    m_p_red = iso.make_metal_material("m_p_red", (0.72, 0.06, 0.05), metallic=0.08, roughness=0.52)
    m_p_orange = iso.make_metal_material("m_p_orange", (0.82, 0.36, 0.04), metallic=0.08, roughness=0.52)
    m_p_yellow = iso.make_metal_material("m_p_yellow", (0.86, 0.72, 0.06), metallic=0.08, roughness=0.52)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"NurUG_{d_name}", d_name, start_r=0.14, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    bh.add_cyl("NurCol", 0.145, 0.20, (0.0, 0.0, 0.10), m_olive, vertices=24)

    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        px, py = -sa, ca
        for side in (-1.0, 1.0):
            bx_l, by_l = ca * 0.265 + px * side * 0.048, sa * 0.265 + py * side * 0.048
            bh.add_rigid_pipe_segment(f"ALeg_{k}_{int(side)}", (bx_l, by_l, 0.006), (ca * 0.185 + px * side * 0.022, sa * 0.185 + py * side * 0.022, 0.195), 0.011, m_tan, vertices=6)
            iso.add_cube(f"AFoot_{k}_{int(side)}", scale=(0.026, 0.026, 0.010), location=(bx_l, by_l, 0.005), mat=m_grey, bevel=0.002)
        for ri in (0.35, 0.68):
            rr = 0.265 * (1.0 - ri) + 0.185 * ri
            rw = 0.048 * (1.0 - ri) + 0.022 * ri
            rz = 0.004 * (1.0 - ri) + 0.195 * ri
            bh.add_rigid_pipe_segment(f"ARung_{k}_{ri}", (ca * rr - px * rw, sa * rr - py * rw, rz), (ca * rr + px * rw, sa * rr + py * rw, rz), 0.008, m_tan, vertices=6)

    bh.add_cone("SaucerBot", 0.175, 0.264, 0.072, (0.0, 0.0, 0.200), m_tan, vertices=36)
    bh.add_cyl("SaucerBlueBand", 0.269, 0.064, (0.0, 0.0, 0.256), m_blue, vertices=36)
    for wi in range(16):
        ang = math.radians(wi * 22.5)
        iso.add_cube(f"NurWin_{wi}", scale=(0.012, 0.062, 0.018), location=(math.cos(ang) * 0.268, math.sin(ang) * 0.268, 0.256), rotation=(0.0, 0.0, ang), mat=m_ice_win, bevel=0.002)
        ma = ang + math.radians(11.25)
        iso.add_cube(f"NurMull_{wi}", scale=(0.014, 0.008, 0.024), location=(math.cos(ma) * 0.270, math.sin(ma) * 0.270, 0.256), rotation=(0.0, 0.0, ma), mat=m_ug_dark, bevel=0.001)
    bh.add_cone("SaucerRim", 0.270, 0.228, 0.046, (0.0, 0.0, 0.304), m_white, vertices=36)
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        iso.add_cube(f"NurWedge_{k}", scale=(0.088, 0.052, 0.036), location=(math.cos(ang) * 0.225, math.sin(ang) * 0.225, 0.306), rotation=(0.0, 0.42, ang), mat=m_olive, bevel=0.004)
    bh.add_cyl("RoofTan", 0.215, 0.016, (0.0, 0.0, 0.326), m_tan, vertices=36)

    # Agridome-style miniature rooftop botanical terrarium
    bh.add_cyl("PlanterBase", 0.138, 0.018, (0.0, 0.0, 0.338), m_grey, vertices=28)
    bh.add_cyl("PlanterSoil", 0.122, 0.012, (0.0, 0.0, 0.344), m_soil, vertices=28)
    bh.add_torus("PlanterGlow", 0.104, 0.008, (0.0, 0.0, 0.350), m_ice_win, major_seg=28, minor_seg=6)
    rng = random.Random(109)
    for i in range(28):
        a = rng.uniform(0.0, 2.0 * math.pi)
        r = rng.uniform(0.035, 0.105)
        sz = rng.uniform(0.012, 0.022)
        bh.add_sphere(f"Shrub_{i}", sz, (math.cos(a) * r, math.sin(a) * r, 0.352 + sz * 0.4), m_p_deep if i % 2 == 0 else m_p_bright, scale=(1.1, 1.0, 0.72), segments=8, rings=6)
    bh.add_cyl("TreeTrunk", 0.012, 0.044, (-0.015, 0.038, 0.368), m_tan, vertices=8)
    bh.add_sphere("TreeCanopy", 0.038, (-0.015, 0.038, 0.402), m_p_bright, scale=(1.0, 1.0, 1.25), segments=12, rings=8)
    bh.add_sphere("PlayRed", 0.024, (-0.054, -0.026, 0.365), m_p_red, segments=10, rings=8)
    bh.add_sphere("PlayOrange", 0.024, (0.018, -0.058, 0.365), m_p_orange, segments=10, rings=8)
    bh.add_sphere("PlayYellow", 0.024, (0.060, -0.005, 0.365), m_p_yellow, segments=10, rings=8)

    lt_d = bpy.data.lights.new("NurGardenLight", type="POINT")
    lt_d.color = (1.0, 0.94, 0.78)
    lt_d.energy = 0.12
    lt_d.shadow_soft_size = 0.05
    lt_o = bpy.data.objects.new("NurGardenLight", lt_d)
    lt_o.location = (0.0, 0.0, 0.415)
    iso.link_obj(lt_o)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out = OUT_DIR / "frame_000.png"
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered 1 frame -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_nursery_01()
