#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Maintenance Facility.

Matched faithfully to assets/ui/guide_structures/maintenance.png:
  - 4 ground-clipped flush colony tube arms (E/N/W/S) + concrete aprons
  - Stepped slate-blue & safety-orange/yellow workshop hall with recessed rolling bay doors,
    mullioned workshop windows, bolted cornice & parapet trim
  - 3 raised parallel rooftop clerestory monitors with glowing ice-blue windows behind
    vertical mullions & dark slatted louver roofs + roof maintenance ladder
  - Left yard: horizontal pressurized silver tanks with bolted saddle brackets + industrial drum
  - Right yard: 3 vertical silver canisters inside a bolted open-frame gantry rack with hazard lamp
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "maintenance")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_maintenance() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_hall = iso.make_metal_material("m_hall", (0.30, 0.37, 0.45), metallic=0.44, roughness=0.42, noise_scale=46.0, bump_strength=0.12, color_var=0.14, ao_factor=0.86, dust_factor=0.10)
    m_silver = iso.make_metal_material("m_silver", (0.50, 0.54, 0.58), metallic=0.54, roughness=0.32, noise_scale=52.0, bump_strength=0.08, color_var=0.10, dust_factor=0.05)
    m_dark = iso.make_metal_material("m_dark", (0.050, 0.055, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.10)
    m_orange = iso.make_metal_material("m_orange", (0.80, 0.36, 0.025), metallic=0.26, roughness=0.38, dust_factor=0.05)
    m_louver = iso.make_metal_material("m_louver", (0.12, 0.18, 0.24), metallic=0.30, roughness=0.50, dust_factor=0.06)

    m_win = bh.make_emissive("m_win", (1.0, 0.80, 0.24), strength=1.40)
    m_rack_lamp, rack_lamp_bsdf = iso.make_emissive_material("m_rack_lamp", (1.0, 0.80, 0.24), strength=1.40)
    m_ice_win = bh.make_emissive("m_ice_win", (0.26, 0.76, 1.0), strength=2.4)
    m_ice_weld, ice_weld_bsdf = iso.make_emissive_material("m_ice_weld", (0.45, 0.88, 1.0), strength=2.4)
    m_wall_win = bh.make_emissive("m_wall_win", (0.76, 0.92, 1.0), strength=1.65)
    m_wall_pulse, wall_pulse_bsdf = iso.make_emissive_material("m_wall_pulse", (0.76, 0.92, 1.0), strength=1.65)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"MntArt_{d_name}", d_name, start_r=0.24, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    hw, hd, hh = 0.50, 0.34, 0.132
    iso.add_cube("HallFoot", scale=(hw + 0.03, hd + 0.03, 0.012), location=(0.0, 0.0, 0.006), mat=m_concrete, bevel=0.002)
    iso.add_cube("HallBody", scale=(hw, hd, hh), location=(0.0, 0.0, hh * 0.5), mat=m_hall, bevel=0.008)
    iso.add_cube("HallCornice", scale=(hw + 0.012, hd + 0.012, 0.016), location=(0.0, 0.0, hh - 0.022), mat=m_orange, bevel=0.003)
    iso.add_cube("HallParapet", scale=(hw + 0.018, hd + 0.018, 0.020), location=(0.0, 0.0, hh + 0.004), mat=m_hall, bevel=0.004)
    for wx in (-0.17, -0.09, 0.09, 0.17):
        iso.add_cube(f"SWFr_{wx:.2f}", scale=(0.050, 0.010, 0.054), location=(wx, -hd * 0.5 - 0.001, 0.062), mat=m_dark, bevel=0.001)
        iso.add_cube(f"SWWin_{wx:.2f}", scale=(0.042, 0.012, 0.046), location=(wx, -hd * 0.5 - 0.002, 0.062), mat=m_wall_pulse if wx == -0.09 else m_wall_win, bevel=0.001)
        iso.add_cube(f"SWMull_{wx:.2f}", scale=(0.005, 0.014, 0.048), location=(wx, -hd * 0.5 - 0.003, 0.062), mat=m_dark, bevel=0.0)
    for wy in (-0.10, 0.10):
        iso.add_cube(f"SEFr_{wy:.2f}", scale=(0.010, 0.054, 0.054), location=(hw * 0.5 + 0.001, wy, 0.062), mat=m_dark, bevel=0.001)
        iso.add_cube(f"SEWin_{wy:.2f}", scale=(0.012, 0.046, 0.046), location=(hw * 0.5 + 0.002, wy, 0.062), mat=m_wall_win, bevel=0.001)

    for mi, mx in enumerate((-0.14, 0.0, 0.14)):
        iso.add_cube(f"MonBody_{mi}", scale=(0.072, 0.255, 0.048), location=(mx, 0.0, hh + 0.032), mat=m_hall, bevel=0.005)
        for side in (-1.0, 1.0):
            iso.add_cube(f"MonWin_{mi}_{int(side)}", scale=(0.010, 0.205, 0.022), location=(mx + side * 0.035, 0.0, hh + 0.032), mat=m_ice_weld if mi == 1 else m_ice_win, bevel=0.001)
            for m_y in (-0.068, 0.0, 0.068):
                iso.add_cube(f"MonMull_{mi}_{int(side)}_{m_y:+.2f}", scale=(0.012, 0.006, 0.026), location=(mx + side * 0.036, m_y, hh + 0.032), mat=m_dark, bevel=0.0)
        iso.add_cube(f"MonRoof_{mi}", scale=(0.058, 0.236, 0.012), location=(mx, 0.0, hh + 0.060), mat=m_louver, bevel=0.002)
    bh.add_ladder("HallLadder", (0.252, -0.05, 0.012), (0.252, -0.05, hh + 0.014), (0.0, 1.0, 0.0), width=0.022, rungs=5, mat=m_dark, rail_r=0.0024, rung_r=0.0018)

    # Left outdoor supply yard: horizontal pressurized silver tanks with saddle brackets + industrial drum
    for di in range(3):
        dy = -0.055 + di * 0.070 - 0.05
        bh.add_cyl(f"DrumH_{di}", 0.030, 0.098, (-0.335, dy, 0.034), m_silver, rotation=(0.0, math.pi * 0.5, 0.0), vertices=18)
        for sx in (-0.365, -0.335, -0.305):
            bh.add_cyl(f"DrumHB_{di}_{sx:.2f}", 0.032, 0.010, (sx, dy, 0.034), m_dark, rotation=(0.0, math.pi * 0.5, 0.0), vertices=18)
        iso.add_cube(f"DrumSaddle_{di}", scale=(0.072, 0.044, 0.014), location=(-0.335, dy, 0.007), mat=m_concrete, bevel=0.002)
    bh.add_industrial_drum("YardDrum", -0.295, -0.155, 0.019, 0.048, m_orange, m_silver, m_dark, m_silver, z_base=0.004)

    # Right outdoor repair bay: 3 vertical silver canisters inside bolted gantry rack
    rx, ry = 0.345, 0.06
    iso.add_cube("RackBase", scale=(0.082, 0.200, 0.014), location=(rx, ry, 0.007), mat=m_dark, bevel=0.002)
    iso.add_cube("RackRim", scale=(0.084, 0.202, 0.010), location=(rx, ry, 0.068), mat=m_orange, bevel=0.002)
    for cx_p in (rx - 0.038, rx + 0.038):
        for cy_p in (ry - 0.094, ry + 0.094):
            bh.add_cyl(f"RackPost_{cx_p:.2f}_{cy_p:.2f}", 0.0045, 0.072, (cx_p, cy_p, 0.038), m_dark, vertices=6)
    for ci in range(3):
        cy_c = ry - 0.060 + ci * 0.060
        bh.add_cyl(f"CanV_{ci}", 0.025, 0.092, (rx, cy_c, 0.058), m_silver, vertices=16)
        bh.add_cyl(f"CanVB_{ci}", 0.0265, 0.010, (rx, cy_c, 0.078), m_dark, vertices=16)
    bh.add_sphere("RackLight", 0.010, (rx - 0.038, ry - 0.092, 0.058), m_rack_lamp, segments=8, rings=6)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        weld = 0.5 + 0.5 * math.sin(4.0 * math.pi * t + 0.6)
        iso.set_input(ice_weld_bsdf, ("Emission Strength",), 1.8 + 1.8 * weld)
        iso.set_input(wall_pulse_bsdf, ("Emission Strength",), 1.2 + 1.2 * wave)
        iso.set_input(rack_lamp_bsdf, ("Emission Strength",), 0.8 + 1.8 * (1.0 - wave))
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_maintenance()
