#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Robot Command Center.

Matched faithfully to assets/ui/guide_structures/robot_command.png:
  - 4 ground-clipped flush colony tube arms over a textured concrete tarmac apron
  - Left curved dark-charcoal corrugated rover hangar with bolted arch ribs, silver dome vents,
    open dark vehicle portal & red/green safety LEDs + amber side equipment dome
  - Central bay framed by 5 vertical electric-cyan energy columns casting real blue spill
    onto the tarmac apron
  - Right cylindrical command turret with vertical safety ladder, cobalt rimmed drone landing
    pad inlaid with emerald-green radial wedges & amber marker LEDs, plus back-right mast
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "robot_control")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_robot_control() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_apron = iso.make_metal_material("m_apron", (0.14, 0.148, 0.144), metallic=0.04, roughness=0.86, noise_scale=56.0, bump_strength=0.18, color_var=0.16, dust_factor=0.24)
    m_dark = iso.make_metal_material("m_dark", (0.032, 0.035, 0.040), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.10)
    m_grey = iso.make_metal_material("m_grey", (0.32, 0.35, 0.39), metallic=0.46, roughness=0.40, noise_scale=48.0, bump_strength=0.10, color_var=0.12, dust_factor=0.06)
    m_silver = iso.make_metal_material("m_silver", (0.50, 0.52, 0.56), metallic=0.52, roughness=0.32, noise_scale=52.0, bump_strength=0.08, dust_factor=0.04)
    m_cobalt = iso.make_metal_material("m_cobalt", (0.08, 0.26, 0.76), metallic=0.30, roughness=0.34, dust_factor=0.02)
    m_lime = iso.make_metal_material("m_lime", (0.18, 0.70, 0.04), metallic=0.18, roughness=0.40)
    m_amber = iso.make_metal_material("m_amber", (0.80, 0.54, 0.04), metallic=0.26, roughness=0.38, dust_factor=0.04)
    m_rust = iso.make_metal_material("m_rust", (0.30, 0.13, 0.04), metallic=0.36, roughness=0.48, dust_factor=0.06)

    m_win, win_bsdf = iso.make_emissive_material("m_win", (1.0, 0.82, 0.24), strength=1.40)
    m_cyan, cyan_bsdf = iso.make_emissive_material("m_cyan", (0.24, 0.72, 1.0), strength=2.4)
    m_red_s, red_s_bsdf = iso.make_emissive_material("m_red_s", (1.0, 0.03, 0.01), strength=1.9)
    m_grn_s, grn_s_bsdf = iso.make_emissive_material("m_grn_s", (0.10, 0.90, 0.16), strength=1.9)
    m_pad_waves = [
        iso.make_emissive_material(f"m_pad_wave_{gi}", (0.26, 0.88, 0.12), strength=0.65)
        for gi in range(3)
    ]

    iso.add_cube("Slab", scale=(0.64, 0.64, 0.010), location=(0.0, 0.0, 0.005), mat=m_apron, bevel=0.002)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"RCArt_{d_name}", d_name, start_r=0.24, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_apron, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    hangar_pts = [(-0.22, -0.18), (-0.23, -0.02), (-0.18, 0.14), (-0.06, 0.22)]
    for i in range(len(hangar_pts) - 1):
        p0, p1 = hangar_pts[i], hangar_pts[i + 1]
        dx, dy = p1[0] - p0[0], p1[1] - p0[1]
        ang = math.atan2(dy, dx)
        seg_l = math.hypot(dx, dy) + 0.05
        mx, my = (p0[0] + p1[0]) * 0.5, (p0[1] + p1[1]) * 0.5
        hb = bh.add_cyl(f"Hangar_{i}", 0.112, seg_l, (mx, my, 0.045), m_dark, rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5), vertices=24)
        iso._clip_mesh_above_ground(hb, 0.0)
        for ri in (-0.04, 0.0, 0.04):
            rr = bh.add_cyl(f"HRib_{i}_{ri:.2f}", 0.118, 0.014, (mx + math.cos(ang) * ri, my + math.sin(ang) * ri, 0.045), m_grey, rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5), vertices=24)
            iso._clip_mesh_above_ground(rr, 0.0)
    for vi, (vx, vy) in enumerate(((-0.23, -0.12), (-0.24, 0.02), (-0.19, 0.14), (-0.08, 0.22))):
        bh.add_sphere(f"HVent_{vi}", 0.024, (vx, vy, 0.168), m_silver, segments=14, rings=8)
    iso.add_cube("HangarDoor", scale=(0.142, 0.018, 0.095), location=(-0.215, -0.225, 0.062), mat=m_dark, bevel=0.002)
    iso.add_cube("DoorRed", scale=(0.068, 0.012, 0.012), location=(-0.215, -0.234, 0.072), mat=m_red_s, bevel=0.001)
    iso.add_cube("DoorGrnL", scale=(0.016, 0.012, 0.016), location=(-0.275, -0.234, 0.030), mat=m_grn_s, bevel=0.001)
    bh.add_sphere("AmberDome", 0.078, (-0.315, -0.02, 0.045), m_amber, scale=(1.0, 1.0, 0.85), segments=22, rings=10)
    bh.add_torus("AmberRing", 0.078, 0.006, (-0.315, -0.02, 0.042), m_dark, major_seg=22, minor_seg=6)

    for ci in range(5):
        iso.add_cube(f"BayLight_{ci}", scale=(0.024, 0.030, 0.115), location=(-0.035, -0.115 + ci * 0.052, 0.068), mat=m_cyan, bevel=0.002)
    bl_d = bpy.data.lights.new("RCBlueLight", type="POINT")
    bl_d.color = (0.20, 0.68, 1.0)
    bl_d.energy = 0.24
    bl_d.shadow_soft_size = 0.045
    bl = bpy.data.objects.new("RCBlueLight", bl_d)
    bl.location = (0.01, -0.02, 0.082)
    iso.link_obj(bl)

    px, py = 0.14, 0.02
    bh.add_bolted_flange("PadBase", 0.124, 0.018, (px, py, 0.010), m_dark, m_silver, bolts=8)
    bh.add_cyl("PadPedestal", 0.112, 0.195, (px, py, 0.098), m_grey, vertices=26)
    bh.add_cyl("PadAmberStripe", 0.115, 0.014, (px, py, 0.125), m_amber, vertices=26)
    bh.add_ladder("PadLadder", (px + 0.082, py - 0.085, 0.014), (px + 0.082, py - 0.085, 0.195), (0.707, 0.707, 0.0), width=0.022, rungs=7, mat=m_dark, rail_r=0.0026, rung_r=0.0018)
    bh.add_cyl("PadOuterRim", 0.168, 0.028, (px, py, 0.210), m_cobalt, vertices=36)
    bh.add_cyl("PadDeck", 0.142, 0.032, (px, py, 0.212), m_dark, vertices=36)
    for k in range(8):
        ang = math.radians(k * 45.0)
        iso.add_cube(f"PadWedge_{k}", scale=(0.072, 0.026, 0.008), location=(px + math.cos(ang) * 0.088, py + math.sin(ang) * 0.088, 0.228), rotation=(0.0, 0.0, ang), mat=m_pad_waves[k % 3][0], bevel=0.001)
        if k % 2 == 0:
            bh.add_sphere(f"PadLED_{k}", 0.008, (px + math.cos(ang) * 0.156, py + math.sin(ang) * 0.156, 0.226), m_win, segments=8, rings=6)
    bh.add_cyl("PadCenter", 0.040, 0.010, (px, py, 0.228), m_dark, vertices=18)

    mx, my = 0.22, 0.22
    bh.add_bolted_flange("RCMastFoot", 0.024, 0.014, (mx, my, 0.010), m_dark, m_silver, bolts=4)
    bh.add_cyl("RCMast", 0.008, 0.36, (mx, my, 0.18), m_rust, vertices=8)
    iso.add_cube("RCLamp", scale=(0.046, 0.038, 0.042), location=(mx - 0.014, my, 0.295), mat=m_grey, bevel=0.004)
    bh.add_sphere("RCLens", 0.020, (mx - 0.036, my - 0.012, 0.290), m_win, segments=10, rings=8)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        iso.set_input(cyan_bsdf, ("Emission Strength",), 1.7 + 1.3 * wave)
        bl_d.energy = 0.18 + 0.14 * wave
        iso.set_input(grn_s_bsdf, ("Emission Strength",), 1.0 + 1.8 * wave)
        iso.set_input(red_s_bsdf, ("Emission Strength",), 1.0 + 1.8 * (1.0 - wave))
        iso.set_input(win_bsdf, ("Emission Strength",), 1.0 + 1.2 * wave)
        for gi, (_, g_bsdf) in enumerate(m_pad_waves):
            gw = 0.5 + 0.5 * math.sin(2.0 * math.pi * (t - gi / 3.0))
            iso.set_input(g_bsdf, ("Emission Strength",), 0.35 + 1.15 * gw)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_robot_control()
