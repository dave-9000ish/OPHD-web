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
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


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
    m_ice_win, ice_win_bsdf = iso.make_emissive_material("m_ice_win", (0.60, 0.90, 1.0), strength=2.0)
    m_planter_glow, planter_bsdf = iso.make_emissive_material("m_planter_glow", (0.62, 0.92, 1.0), strength=2.0)

    m_p_deep = iso.make_metal_material("m_p_deep", (0.04, 0.26, 0.04), metallic=0.02, roughness=0.78, color_var=0.18)
    m_p_bright = iso.make_metal_material("m_p_bright", (0.14, 0.50, 0.08), metallic=0.02, roughness=0.72, color_var=0.18)
    m_cream = iso.make_metal_material("m_cream", (0.86, 0.82, 0.72), metallic=0.04, roughness=0.58, color_var=0.05)
    m_mat_pastel = iso.make_metal_material("m_mat_pastel", (0.28, 0.66, 0.72), metallic=0.02, roughness=0.68, color_var=0.06)
    m_p_red = iso.make_metal_material("m_p_red", (0.78, 0.14, 0.10), metallic=0.08, roughness=0.46)
    m_p_amber = iso.make_metal_material("m_p_amber", (0.88, 0.52, 0.06), metallic=0.08, roughness=0.46)
    m_p_teal = iso.make_metal_material("m_p_teal", (0.10, 0.62, 0.58), metallic=0.08, roughness=0.46)
    m_p_yellow = iso.make_metal_material("m_p_yellow", (0.90, 0.78, 0.12), metallic=0.08, roughness=0.46)
    m_silver_rib = iso.make_metal_material("m_silver_rib", (0.64, 0.68, 0.74), metallic=0.72, roughness=0.28, color_var=0.05)
    m_nur_glass = iso.make_glass_material("m_nur_glass", tint_rgb=(0.90, 0.97, 1.0), refl_lo=0.06, refl_hi=0.30, roughness=0.04)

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

    # Sunlit Glass Nursery Solarium Conservatory Dome
    bh.add_cyl("SolariumCurb", 0.140, 0.018, (0.0, 0.0, 0.335), m_silver_rib, vertices=36)
    bh.add_cyl("SolariumFloor", 0.128, 0.012, (0.0, 0.0, 0.338), m_cream, vertices=36)
    bh.add_cyl("PlayMat", 0.072, 0.006, (0.0, 0.0, 0.344), m_mat_pastel, vertices=28)
    bh.add_torus("PlanterGlow", 0.120, 0.0055, (0.0, 0.0, 0.345), m_planter_glow, major_seg=32, minor_seg=6)

    # 3 tidy colorful rounded play benches/blocks inside the glass dome
    for bi, (bx, by, bang, bmat) in enumerate((
        (-0.032, -0.022, 0.35, m_p_red),
        (0.034, -0.018, -0.55, m_p_amber),
        (0.002, 0.034, 0.05, m_p_teal),
    )):
        iso.add_cube(f"PlayBench_{bi}", scale=(0.036, 0.018, 0.018), location=(bx, by, 0.355), rotation=(0.0, 0.0, bang), mat=bmat, bevel=0.004)

    # 14 low perimeter herb/greenery tufts tucked cleanly along the inner curb
    rng = random.Random(109)
    for i in range(14):
        a = (i / 14.0) * 2.0 * math.pi + rng.uniform(-0.08, 0.08)
        r = rng.uniform(0.106, 0.114)
        sz = rng.uniform(0.013, 0.018)
        bh.add_sphere(
            f"Herb_{i}", sz, (math.cos(a) * r, math.sin(a) * r, 0.346 + sz * 0.25),
            m_p_deep if i % 2 == 0 else m_p_bright,
            scale=(1.1, 1.0, 0.55), segments=8, rings=6,
        )

    # Suspended 3-arm ceiling mobile rotating 20 deg/frame (120 deg total = seamless 3-fold loop)
    mobile_root = bpy.data.objects.new("MobilePivot", None)
    mobile_root.location = (0.0, 0.0, 0.398)
    iso.link_obj(mobile_root)
    hub = bh.add_cyl("MobileHub", 0.008, 0.008, (0.0, 0.0, 0.398), m_silver_rib, vertices=12)
    hub.parent = mobile_root
    hub.location = (0.0, 0.0, 0.0)
    rod = bh.add_cyl("MobileRod", 0.0025, 0.034, (0.0, 0.0, 0.415), m_silver_rib, vertices=8)
    rod.parent = mobile_root
    rod.location = (0.0, 0.0, 0.017)
    for mi, mm in enumerate((m_p_red, m_p_yellow, m_p_teal)):
        ma = math.radians(mi * 120.0)
        mx, my = math.cos(ma) * 0.044, math.sin(ma) * 0.044
        arm = bh.add_rigid_pipe_segment(f"MobileArm_{mi}", (0.0, 0.0, 0.398), (mx, my, 0.398), 0.0022, m_silver_rib, vertices=6)
        arm.parent = mobile_root
        arm.matrix_parent_inverse = mobile_root.matrix_world.inverted()
        drop = bh.add_cyl(f"MobileDrop_{mi}", 0.0014, 0.016, (mx, my, 0.390), m_silver_rib, vertices=6)
        drop.parent = mobile_root
        drop.matrix_parent_inverse = mobile_root.matrix_world.inverted()
        orn = bh.add_sphere(f"MobileOrn_{mi}", 0.010, (mx, my, 0.382), mm, segments=10, rings=8)
        orn.parent = mobile_root
        orn.matrix_parent_inverse = mobile_root.matrix_world.inverted()

    # Translucent shadowless Fresnel glass conservatory dome + 6 silver meridian ribs + apex ring
    bh.add_sphere("SolariumGlassDome", 0.136, (0.0, 0.0, 0.342), m_nur_glass, scale=(1.0, 1.0, 0.68), segments=36, rings=16)
    for k in range(6):
        bh.add_curved_meridian_rib(
            f"SolariumRib_{k}", 0.0, 0.0, 0.137, 0.342, 0.68,
            theta=math.radians(k * 60.0), phi_start=0.18, phi_end=1.42,
            width=0.0065, thick=0.0045, mat=m_silver_rib, steps=8,
        )
    bh.add_torus("SolariumApexRing", 0.024, 0.005, (0.0, 0.0, 0.432), m_silver_rib, major_seg=24, minor_seg=6)

    lt_d = bpy.data.lights.new("NurGardenLight", type="POINT")
    lt_d.color = (1.0, 0.92, 0.72)
    lt_d.energy = 0.32
    lt_d.shadow_soft_size = 0.06
    lt_o = bpy.data.objects.new("NurGardenLight", lt_d)
    lt_o.location = (0.0, 0.0, 0.405)
    iso.link_obj(lt_o)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        mobile_root.rotation_euler = (0.0, 0.0, math.radians(i * 20.0))
        lt_d.energy = 0.26 + 0.12 * wave
        iso.set_input(planter_bsdf, ("Emission Strength",), 1.5 + 0.75 * wave)
        iso.set_input(ice_win_bsdf, ("Emission Strength",), 1.7 + 0.60 * (1.0 - wave))
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_nursery_01()
