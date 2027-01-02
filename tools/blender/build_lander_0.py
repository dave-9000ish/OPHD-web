#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Colonist Lander (lander_0).

Matched faithfully to data/structures/lander_0.png:
  - Horizontal ribbed titanium-silver cylindrical colonist habitat lander with crisp blue
    & yellow mission bands, riveted circumferential hoop frames, recessed viewport strip
  - Articulated landing gear struts with bogie wheels & ground footpads + twin whip antennas
  - Open warm-lit circular SW cargo bay + real amber spill light + lowered corrugated
    chevron boarding ramp with side curbs & red safety tip edge
  - Detailed deployed colony supplies (crates with corner straps, yellow containers, small drum)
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "lander_0")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_lander_0() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_hull = iso.make_metal_material("m_hull", (0.52, 0.54, 0.57), metallic=0.46, roughness=0.36, noise_scale=52.0, bump_strength=0.10, color_var=0.14, ao_factor=0.84, dust_factor=0.08)
    m_dark = iso.make_metal_material("m_dark", (0.048, 0.052, 0.058), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.14)
    m_blue = iso.make_metal_material("m_blue", (0.08, 0.26, 0.76), metallic=0.28, roughness=0.36, color_var=0.08, dust_factor=0.04)
    m_red = iso.make_metal_material("m_red", (0.68, 0.04, 0.03), metallic=0.24, roughness=0.40, dust_factor=0.04)
    m_green = iso.make_metal_material("m_green", (0.10, 0.48, 0.12), metallic=0.22, roughness=0.42, dust_factor=0.04)
    m_orange = iso.make_metal_material("m_orange", (0.76, 0.34, 0.03), metallic=0.30, roughness=0.38, dust_factor=0.04)
    m_yellow = iso.make_metal_material("m_yellow", (0.86, 0.68, 0.04), metallic=0.20, roughness=0.42, dust_factor=0.04)
    m_brown = iso.make_metal_material("m_brown", (0.26, 0.11, 0.06), metallic=0.14, roughness=0.68, bump_strength=0.16, color_var=0.16, dust_factor=0.12)
    m_bay_glow = bh.make_emissive("m_bay_glow", (1.0, 0.76, 0.14), strength=2.2)

    hz = 0.132
    bh.add_cyl("Hull", 0.108, 0.38, (0.0, 0.02, hz), m_hull, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=32)
    bh.add_sphere("HullRear", 0.108, (0.0, 0.21, hz), m_hull, scale=(1.0, 0.45, 1.0), segments=28, rings=12)
    for by_p in (-0.06, 0.08):
        bh.add_torus(f"Strap_{by_p:.2f}", 0.111, 0.0085, (0.0, by_p, hz), m_orange, rotation=(math.pi * 0.5, 0.0, 0.0), major_seg=32, minor_seg=6)
    for by_p in (-0.12, 0.01, 0.15):
        bh.add_torus(f"Band_{by_p:.2f}", 0.1095, 0.0055, (0.0, by_p, hz), m_dark, rotation=(math.pi * 0.5, 0.0, 0.0), major_seg=32, minor_seg=6)
    for side in (-1.0, 1.0):
        iso.add_cube(f"BlueStripe_{int(side)}", scale=(0.010, 0.36, 0.016), location=(side * 0.108, 0.02, hz), mat=m_blue, bevel=0.001)
        # Small recessed hull porthole strip
        for vy in (-0.09, -0.02, 0.05):
            iso.add_cube(f"Port_{int(side)}_{vy:+.2f}", scale=(0.010, 0.024, 0.016), location=(side * 0.105, vy, hz + 0.036), mat=m_dark, bevel=0.001)
    for py, pm in ((-0.10, m_green), (-0.04, m_red), (0.02, m_blue)):
        iso.add_cube(f"RoofPatch_{py:.2f}", scale=(0.072, 0.044, 0.014), location=(0.0, py, hz + 0.105), mat=pm, bevel=0.002)
    for ax in (-0.032, 0.032):
        bh.add_cyl(f"LAntBase_{ax:.2f}", 0.010, 0.012, (ax, -0.02, hz + 0.106), m_dark, vertices=8)
        bh.add_cyl(f"LAnt_{ax:.2f}", 0.0042, 0.155, (ax, -0.02, hz + 0.180), m_dark, vertices=6)

    for wy in (-0.08, 0.08):
        for side in (-1.0, 1.0):
            bh.add_cyl(f"Wheel_{wy:.2f}_{int(side)}", 0.028, 0.024, (side * 0.088, wy, 0.028), m_dark, rotation=(0.0, math.pi * 0.5, 0.0), vertices=16)
            bh.add_cyl(f"Hub_{wy:.2f}_{int(side)}", 0.012, 0.028, (side * 0.088, wy, 0.028), m_hull, rotation=(0.0, math.pi * 0.5, 0.0), vertices=10)
            iso.add_cube(f"Bogie_{wy:.2f}_{int(side)}", scale=(0.018, 0.042, 0.036), location=(side * 0.095, wy, 0.068), mat=m_green, bevel=0.002)
    for side in (-1.0, 1.0):
        iso.add_cube(f"LegFin_{int(side)}", scale=(0.012, 0.036, 0.095), location=(side * 0.118, -0.10, 0.056), rotation=(0.0, -side * 0.48, 0.0), mat=m_yellow, bevel=0.002)
        bh.add_cyl(f"LegPad_{int(side)}", 0.022, 0.008, (side * 0.140, -0.10, 0.004), m_dark, vertices=10)

    # Open SW cargo bay with amber spill light + side-curbed chevron boarding ramp
    bh.add_cyl("BayRim", 0.106, 0.024, (0.0, -0.168, hz), m_dark, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=26)
    bh.add_cyl("BayGlow", 0.088, 0.018, (0.0, -0.164, hz - 0.008), m_bay_glow, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=24)
    bay_lt_d = bpy.data.lights.new("L0BayLight", type="POINT")
    bay_lt_d.color = (1.0, 0.78, 0.18)
    bay_lt_d.energy = 0.24
    bay_lt_d.shadow_soft_size = 0.04
    bay_lt = bpy.data.objects.new("L0BayLight", bay_lt_d)
    bay_lt.location = (0.0, -0.225, 0.105)
    iso.link_obj(bay_lt)

    ramp = iso.add_cube("Ramp", scale=(0.112, 0.165, 0.012), location=(0.0, -0.255, 0.038), rotation=(0.38, 0.0, 0.0), mat=m_hull, bevel=0.002)
    for side in (-1.0, 1.0):
        curb = iso.add_cube(f"RampCurb_{int(side)}", scale=(0.008, 0.165, 0.020), location=(side * 0.056, 0.0, 0.006), mat=m_dark, bevel=0.001)
        curb.parent = ramp
    for ci, cy_r in enumerate((-0.04, 0.0, 0.04)):
        bar = iso.add_cube(f"RampBar_{ci}", scale=(0.072, 0.014, 0.008), location=(0.0, cy_r, 0.008), mat=m_dark, bevel=0.001)
        bar.parent = ramp
    tip = iso.add_cube("RampTip", scale=(0.114, 0.012, 0.010), location=(0.0, -0.078, 0.004), mat=m_red, bevel=0.001)
    tip.parent = ramp

    # Detailed deployed colony supplies (crates with rim straps + small industrial drum)
    for ci, (cx, cy, cz, cs, cm) in enumerate((
        (-0.24, -0.14, 0.032, (0.064, 0.064, 0.064), m_blue),
        (-0.24, -0.07, 0.028, (0.056, 0.056, 0.056), m_blue),
        (-0.24, -0.11, 0.082, (0.044, 0.044, 0.044), m_blue),
        (-0.18, 0.22, 0.030, (0.060, 0.060, 0.060), m_blue),
        (0.18, -0.22, 0.026, (0.058, 0.052, 0.052), m_yellow),
        (0.24, -0.15, 0.020, (0.052, 0.088, 0.040), m_brown),
        (0.28, 0.04, 0.028, (0.068, 0.062, 0.056), m_hull),
    )):
        iso.add_cube(f"Crate_{ci}", scale=cs, location=(cx, cy, cz), mat=cm, bevel=0.003)
        iso.add_cube(f"CrateBand_{ci}", scale=(cs[0] + 0.004, cs[1] * 0.16, cs[2] + 0.002), location=(cx, cy, cz), mat=m_dark, bevel=0.001)
    bh.add_industrial_drum("L0Drum", 0.205, 0.125, 0.020, 0.052, m_orange, m_yellow, m_dark, m_hull, z_base=0.002)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out = OUT_DIR / "frame_000.png"
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered 1 frame -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_lander_0()
