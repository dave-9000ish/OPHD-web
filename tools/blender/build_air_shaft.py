#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Air Shaft (Surface).

Matched faithfully to data/structures/air_shaft.png:
  - 4 ground-clipped flush colony tube arms (E/N/W/S) with mid-span dark sleeves
  - Central bolted slate-grey hub with yellow stripe, raised cupola on struts with
    mullioned yellow windows, royal-blue roof ring & emerald-green top beacon
  - Screen-left circular recessed intake fan pit with 6 angled dark blades, safety grate
    & cool cyan shaft underglow
  - Screen-right ribbed olive-green/yellow armored compressor housing with louvers,
    hazard bumper stripe & extended intake hood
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "air_shaft")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_air_shaft() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_grey = iso.make_metal_material("m_grey", (0.32, 0.36, 0.41), metallic=0.46, roughness=0.40, noise_scale=48.0, bump_strength=0.11, color_var=0.12, dust_factor=0.08)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.054), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.10)
    m_olive = iso.make_metal_material("m_olive", (0.26, 0.28, 0.15), metallic=0.30, roughness=0.50, noise_scale=46.0, bump_strength=0.12, color_var=0.14, dust_factor=0.10)
    m_yellow = iso.make_metal_material("m_yellow", (0.84, 0.66, 0.04), metallic=0.22, roughness=0.42)
    m_blue = iso.make_metal_material("m_blue", (0.08, 0.30, 0.80), metallic=0.28, roughness=0.36)

    m_win = bh.make_emissive("m_win", (1.0, 0.84, 0.26), strength=1.55)
    m_blue_glow, blue_glow_bsdf = iso.make_emissive_material("m_blue_glow", (0.14, 0.56, 1.0), strength=2.2)
    m_grn_beacon, grn_beacon_bsdf = iso.make_emissive_material("m_grn_beacon", (0.14, 0.92, 0.22), strength=2.4)
    m_red_dot, red_dot_bsdf = iso.make_emissive_material("m_red_dot", (1.0, 0.025, 0.008), strength=2.2)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"ASArt_{d_name}", d_name, start_r=0.16, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=True, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    bh.add_bolted_flange("HubFoot", 0.194, 0.016, (0.0, 0.0, 0.008), m_concrete, m_dark, bolts=10)
    bh.add_cyl("HubBase", 0.178, 0.118, (0.0, 0.0, 0.059), m_grey, vertices=32)
    bh.add_torus("HubYellow", 0.176, 0.0085, (0.0, 0.0, 0.102), m_yellow, major_seg=32, minor_seg=6)
    bh.add_sphere("HubDome", 0.172, (0.0, 0.0, 0.106), m_grey, scale=(1.0, 1.0, 0.36), segments=32, rings=10)
    iso.add_cube("HubWinF", scale=(0.024, 0.052, 0.026), location=(0.14, -0.10, 0.072), rotation=(0.0, 0.0, -0.6), mat=m_win, bevel=0.002)

    for k in range(6):
        ang = math.radians(k * 60.0)
        bh.add_cyl(f"CupStrut_{k}", 0.007, 0.068, (math.cos(ang) * 0.088, math.sin(ang) * 0.088, 0.180), m_dark, vertices=6)
    bh.add_cyl("CupCore", 0.068, 0.062, (0.0, 0.0, 0.182), m_dark, vertices=22)
    bh.add_bolted_flange("CupCollar", 0.108, 0.014, (0.0, 0.0, 0.208), m_dark, m_grey, bolts=8)
    bh.add_cyl("CupBody", 0.104, 0.052, (0.0, 0.0, 0.232), m_grey, vertices=28)
    for k in range(8):
        ang = math.radians(k * 45.0)
        iso.add_cube(f"CupWin_{k}", scale=(0.014, 0.026, 0.028), location=(math.cos(ang) * 0.103, math.sin(ang) * 0.103, 0.232), rotation=(0.0, 0.0, ang), mat=m_win, bevel=0.001)
    bh.add_cone("CupCap", 0.118, 0.054, 0.036, (0.0, 0.0, 0.276), m_grey, vertices=28)
    bh.add_torus("CupBlueRing", 0.078, 0.009, (0.0, 0.0, 0.284), m_blue, major_seg=28, minor_seg=6)
    bh.add_cyl("CupBeacon", 0.018, 0.024, (0.0, 0.0, 0.308), m_grn_beacon, vertices=12)

    # Screen-left circular recessed intake fan pit with 6 angled blades, grate & cyan underglow
    fx, fy = -0.26, -0.26
    bh.add_cyl("FanPad", 0.142, 0.012, (fx, fy, 0.006), m_concrete, vertices=24)
    bh.add_cone("FanWall", 0.132, 0.114, 0.092, (fx, fy, 0.048), m_grey, vertices=28)
    bh.add_torus("FanLip", 0.112, 0.009, (fx, fy, 0.094), m_dark, major_seg=28, minor_seg=6)
    bh.add_cyl("FanPit", 0.092, 0.016, (fx, fy, 0.088), m_dark, vertices=24)
    bh.add_cyl("FanGlow", 0.076, 0.012, (fx, fy, 0.091), m_blue_glow, vertices=20)
    fan_blades = []
    for bi in range(6):
        base_z = math.radians(bi * 30.0)
        fb = iso.add_cube(f"FanBlade_{bi}", scale=(0.175, 0.014, 0.012), location=(fx, fy, 0.096), rotation=(0.18, 0.0, base_z), mat=m_dark, bevel=0.001)
        fan_blades.append((fb, base_z))
    bh.add_cyl("FanHub", 0.022, 0.018, (fx, fy, 0.099), m_grey, vertices=12)
    fan_lt_d = bpy.data.lights.new("FanCyanGlow", type="POINT")
    fan_lt_d.color = (0.14, 0.62, 1.0)
    fan_lt_d.energy = 0.16
    fan_lt_d.shadow_soft_size = 0.05
    fan_lt = bpy.data.objects.new("FanCyanGlow", fan_lt_d)
    fan_lt.location = (fx, fy, 0.122)
    iso.link_obj(fan_lt)

    # Screen-right ribbed olive compressor housing with hazard bumper & exhaust louvers
    ox, oy = 0.26, 0.26
    bh.add_cyl("OxPad", 0.130, 0.012, (ox, oy, 0.006), m_concrete, vertices=24)
    bh.add_cyl("OxBase", 0.118, 0.082, (ox, oy, 0.043), m_olive, vertices=24)
    bh.add_sphere("OxDome", 0.116, (ox, oy, 0.084), m_olive, scale=(1.0, 1.0, 0.56), segments=24, rings=10)
    for k in range(6):
        ang = math.radians(k * 60.0)
        iso.add_cube(f"OxRib_{k}", scale=(0.018, 0.014, 0.095), location=(ox + math.cos(ang) * 0.112, oy + math.sin(ang) * 0.112, 0.070), rotation=(0.0, 0.0, ang), mat=m_yellow, bevel=0.002)
    iso.add_cube("OxHood", scale=(0.112, 0.094, 0.072), location=(ox + 0.065, oy - 0.065, 0.036), rotation=(0.0, 0.0, -0.78), mat=m_olive, bevel=0.005)
    for li in range(3):
        iso.add_cube(f"OxLv_{li}", scale=(0.010, 0.062, 0.008), location=(ox + 0.104, oy - 0.104, 0.022 + li * 0.015), rotation=(0.0, 0.0, -0.78), mat=m_dark, bevel=0.001)
    iso.add_cube("OxRed", scale=(0.022, 0.022, 0.018), location=(ox + 0.106, oy - 0.106, 0.062), rotation=(0.0, 0.0, -0.78), mat=m_red_dot, bevel=0.002)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        for fb, base_z in fan_blades:
            fb.rotation_euler = (0.18, 0.0, base_z + math.radians(10.0 * i))
        iso.set_input(blue_glow_bsdf, ("Emission Strength",), 1.6 + 1.1 * wave)
        fan_lt_d.energy = 0.11 + 0.11 * wave
        iso.set_input(grn_beacon_bsdf, ("Emission Strength",), 1.4 + 1.4 * wave)
        iso.set_input(red_dot_bsdf, ("Emission Strength",), 0.9 + 1.6 * (1.0 - wave))
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_air_shaft()
