#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD SEED Power (seed_1).

Matched faithfully to assets/ui/guide_structures/seed_power.png:
  - Uses bh.add_hero_seed_legs() with pixel-flush colony tube arms, concrete pads,
    bolted gussets & sharp longitudinal corrugated ribs
  - Recessed dark turbine/generator core with glowing warm amber louver vents & ribs
  - Wide beveled dark-slate conical power cap bordered by a bold burnt-orange armored rim
    studded with rivets
  - Rich royal-blue photovoltaic solar cell banks with crisp thin aluminum cell-grid lines
  - Central bolted steel hub, miniature concave radar dish with glowing cyan tip, vent stacks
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "seed_1")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_seed_1() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_hull = iso.make_metal_material("m_hull", (0.26, 0.30, 0.36), metallic=0.48, roughness=0.46, noise_scale=46.0, bump_strength=0.11, color_var=0.14, ao_factor=0.86, dust_factor=0.16)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.052), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.16)
    m_rib = iso.make_metal_material("m_rib", (0.48, 0.50, 0.52), metallic=0.58, roughness=0.36, noise_scale=52.0, bump_strength=0.08, color_var=0.10, dust_factor=0.08)
    m_apron = iso.make_metal_material("m_apron", (0.19, 0.20, 0.16), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_olive = iso.make_metal_material("m_olive", (0.14, 0.135, 0.072), metallic=0.34, roughness=0.54, color_var=0.14, dust_factor=0.18)
    m_orange = iso.make_metal_material("m_orange", (0.68, 0.24, 0.018), metallic=0.24, roughness=0.38, noise_scale=44.0, bump_strength=0.08, color_var=0.10, dust_factor=0.06)
    m_dome = iso.make_metal_material("m_dome", (0.095, 0.100, 0.110), metallic=0.46, roughness=0.44, noise_scale=48.0, bump_strength=0.12, color_var=0.14, dust_factor=0.10)
    m_solar = iso.make_metal_material("m_solar", (0.018, 0.072, 0.36), metallic=0.54, roughness=0.30, noise_scale=110.0, bump_strength=0.06, color_var=0.12, ao_factor=0.60, dust_factor=0.04)
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_win, win_bsdf = iso.make_emissive_material("m_win", (1.0, 0.80, 0.16), strength=1.55)
    m_core_vent, core_vent_bsdf = iso.make_emissive_material("m_core_vent", (1.0, 0.68, 0.12), strength=0.65)
    m_beacon, beacon_bsdf = iso.make_emissive_material("m_beacon", (0.12, 0.66, 1.0), strength=2.2)

    # 1. Hero SEED legs with flush ground-clipped colony tubes
    bh.add_hero_seed_legs(m_tube_steel, m_tube_dark, m_rib, m_win, m_trim=m_olive, m_apron=m_apron)

    # 2. Recessed dark turbine core with vertical fins & subtle warm amber vents
    bh.add_cyl("UpperDrum", 0.278, 0.112, (0, 0, 0.252), m_dark, vertices=32)
    for k in range(12):
        ang = math.radians(k * 30.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"DrumFin_{k}", scale=(0.022, 0.016, 0.112), location=(ca * 0.280, sa * 0.280, 0.252), rotation=(0.0, 0.0, ang), mat=m_rib, bevel=0.002)
        va = ang + math.radians(15.0)
        iso.add_cube(f"DrumVent_{k}", scale=(0.012, 0.024, 0.020), location=(math.cos(va) * 0.278, math.sin(va) * 0.278, 0.246), rotation=(0.0, 0.0, va), mat=m_core_vent, bevel=0.001)

    # 3. Bold burnt-orange beveled saucer rim with rivets + segmented dark-slate conical dome
    bh.add_bolted_flange("OrangeBrim", 0.372, 0.034, (0, 0, 0.312), m_orange, m_dark, bolts=16)
    bh.add_cone("Dome", 0.320, 0.128, 0.128, (0, 0, 0.382), m_dome, vertices=36)
    for k in range(12):
        ang = math.radians(k * 30.0)
        iso.add_cube(f"DomeGroove_{k}", scale=(0.195, 0.009, 0.012), location=(math.cos(ang) * 0.218, math.sin(ang) * 0.218, 0.386), rotation=(0.0, 0.56, ang), mat=m_dark, bevel=0.001)
    bh.add_bolted_flange("TopWell", 0.102, 0.030, (0, 0, 0.436), m_dark, m_rib, bolts=8)

    # 4. Crisp photovoltaic solar panel banks with thin aluminum cell-grid frames
    p_ang = math.radians(-118.0)
    px, py = math.cos(p_ang), math.sin(p_ang)
    tx, ty = -py, px
    iso.add_cube("SolarBack", scale=(0.138, 0.214, 0.010), location=(px * 0.228, py * 0.228, 0.398), rotation=(0.0, 0.50, p_ang), mat=m_rib, bevel=0.002)
    for r in range(2):
        for c in range(4):
            u = (c - 1.5) * 0.048
            v = (r - 0.5) * 0.062
            rad_d = 0.228 + v * 0.85
            iso.add_cube(f"SolarA_{r}_{c}", scale=(0.052, 0.040, 0.010), location=(px * rad_d + tx * u, py * rad_d + ty * u, 0.405 - v * 0.44), rotation=(0.0, 0.50, p_ang), mat=m_solar, bevel=0.001)
    for k in range(3):
        ang = math.radians(12.0 + k * 24.0)
        iso.add_cube(f"SolarB_{k}", scale=(0.158, 0.042, 0.011), location=(math.cos(ang) * 0.228, math.sin(ang) * 0.228, 0.398), rotation=(0.0, 0.52, ang), mat=m_solar, bevel=0.001)

    # 5. Central bolted steel hub, miniature concave dish & vent stacks
    bh.add_cyl("MastCore", 0.028, 0.145, (0.01, -0.01, 0.486), m_rib, vertices=16)
    bh.add_cyl("Antenna1", 0.0065, 0.200, (-0.024, 0.032, 0.526), m_rib, vertices=8)
    bh.add_cyl("Antenna2", 0.0055, 0.158, (0.040, 0.014, 0.506), m_rib, vertices=8)
    bh.add_parabolic_dish(
        "MiniDish", radius=0.054, depth=0.022, thickness=0.007,
        location=(-0.036, -0.026, 0.524), rotation=(math.radians(65.0), math.radians(22.0), math.radians(-35.0)),
        m_dish=m_rib, m_rim=m_dark, m_feed=m_dark, m_tip=m_beacon, segs=20, rings=4,
    )

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        iso.set_input(core_vent_bsdf, ("Emission Strength",), 0.45 + 0.50 * wave)
        iso.set_input(beacon_bsdf, ("Emission Strength",), 0.8 + 1.8 * (1.0 - wave))
        iso.set_input(win_bsdf, ("Emission Strength",), 1.32 + 0.46 * wave)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_seed_1()
