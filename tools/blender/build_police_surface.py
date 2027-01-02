#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Surface Police.

Matched faithfully to assets/ui/guide_structures/police_surface.png:
  - 4 ground-clipped flush colony tube arms (E/N/W/S) + concrete pads
  - Cobalt-blue tactical precinct rotunda enclosed in shadowless Fresnel glass + vertical
    dark security mullions + real electric-blue Cycles spill light (energy=0.18)
  - 8 heavy light-grey angled exoskeleton buttress claws with bolted base pads
  - Ribbed central steel column supporting cantilevered flying-saucer watchtower with
    dotted blue underside windows, pure-crimson beacon band (G <= 0.015), and antenna mast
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "police_surface")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_police_surface() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_grey = iso.make_metal_material("m_grey", (0.46, 0.49, 0.53), metallic=0.44, roughness=0.36, noise_scale=50.0, bump_strength=0.09, color_var=0.10, dust_factor=0.04)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.056), metallic=0.52, roughness=0.50, noise_scale=48.0, bump_strength=0.14, dust_factor=0.06)
    m_cobalt = iso.make_metal_material("m_cobalt", (0.08, 0.30, 0.86), metallic=0.32, roughness=0.34, dust_factor=0.02)
    m_crimson = iso.make_metal_material("m_crimson", (0.70, 0.020, 0.010), metallic=0.26, roughness=0.36)
    m_glass = iso.make_glass_material("m_pol_glass", tint_rgb=(0.76, 0.88, 1.0), refl_lo=0.06, refl_hi=0.28, roughness=0.05)

    m_win = bh.make_emissive("m_win", (1.0, 0.80, 0.24), strength=1.35)
    m_blue_glow, blue_glow_bsdf = iso.make_emissive_material("m_blue_glow", (0.18, 0.58, 1.0), strength=2.4)
    m_beacon, beacon_bsdf = iso.make_emissive_material("m_beacon", (1.0, 0.014, 0.004), strength=2.2)
    m_rot_arcs = [
        iso.make_emissive_material(f"m_pol_rot_{gi}", (1.0, 0.018, 0.006), strength=0.4)
        for gi in range(3)
    ]

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"PolArt_{d_name}", d_name, start_r=0.19, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    bh.add_cyl("PolCore", 0.195, 0.095, (0.0, 0.0, 0.048), m_dark, vertices=28)
    bh.add_cyl("PolRimBot", 0.228, 0.020, (0.0, 0.0, 0.096), m_cobalt, vertices=36)
    bh.add_glass_window_band(
        "PolGlass", (0.0, 0.0, 0.132), radius=0.224, height=0.056,
        mullions=20, m_glass=m_glass, m_mullion=m_dark, m_interior_glow=m_blue_glow,
        light_color=(0.14, 0.54, 1.0), light_energy=0.18, core_ratio=0.88,
    )
    bh.add_cyl("PolRimTop", 0.228, 0.024, (0.0, 0.0, 0.172), m_cobalt, vertices=36)
    bh.add_bolted_flange("PolDeck", 0.206, 0.024, (0.0, 0.0, 0.196), m_grey, m_dark, bolts=12)
    bh.add_cyl("PolDeckIn", 0.172, 0.016, (0.0, 0.0, 0.212), m_dark, vertices=28)
    bh.add_torus("PolRedTrim", 0.132, 0.006, (0.0, 0.0, 0.222), m_beacon, major_seg=28, minor_seg=6)

    for k in range(8):
        ang = math.radians(k * 45.0 + 22.5)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"ClawTop_{k}", scale=(0.068, 0.026, 0.024), location=(ca * 0.205, sa * 0.205, 0.198), rotation=(0.0, 0.36, ang), mat=m_grey, bevel=0.003)
        iso.add_cube(f"ClawVert_{k}", scale=(0.030, 0.026, 0.115), location=(ca * 0.236, sa * 0.236, 0.132), rotation=(0.0, 0.0, ang), mat=m_grey, bevel=0.003)
        bh.add_rigid_pipe_segment(f"ClawFoot_{k}", (ca * 0.232, sa * 0.232, 0.088), (ca * 0.305, sa * 0.305, 0.008), 0.014, m_grey, vertices=6)
        iso.add_cube(f"ClawPad_{k}", scale=(0.032, 0.032, 0.010), location=(ca * 0.305, sa * 0.305, 0.005), rotation=(0.0, 0.0, ang), mat=m_concrete, bevel=0.002)

    # Ribbed central column + cantilevered saucer watchtower + pure crimson beacon & mast
    bh.add_bolted_flange("PylonBase", 0.066, 0.062, (0.0, 0.0, 0.242), m_grey, m_dark, bolts=8)
    bh.add_cyl("PylonStem", 0.044, 0.115, (0.0, 0.0, 0.312), m_grey, vertices=22)
    for k in range(6):
        a = math.radians(k * 60.0)
        iso.add_cube(f"PylonRib_{k}", scale=(0.008, 0.008, 0.105), location=(math.cos(a) * 0.045, math.sin(a) * 0.045, 0.312), rotation=(0.0, 0.0, a), mat=m_dark, bevel=0.001)
    bh.add_torus("PylonRing", 0.050, 0.008, (0.0, 0.0, 0.295), m_dark, major_seg=22, minor_seg=6)

    sz = 0.382
    bh.add_cone("SaucerUnder", 0.056, 0.148, 0.040, (0.0, 0.0, sz - 0.020), m_dark, vertices=32)
    bh.add_cyl("SaucerBlueRing", 0.124, 0.018, (0.0, 0.0, sz - 0.014), m_blue_glow, vertices=32)
    bh.add_torus("SaucerRim", 0.150, 0.012, (0.0, 0.0, sz), m_dark, major_seg=32, minor_seg=8)
    bh.add_cone("SaucerRedBand", 0.148, 0.108, 0.032, (0.0, 0.0, sz + 0.018), m_crimson, vertices=32)
    for k in range(6):
        ang = math.radians(k * 60.0)
        iso.add_cube(
            f"SaucerBeaconArc_{k}",
            scale=(0.016, 0.072, 0.022),
            location=(math.cos(ang) * 0.130, math.sin(ang) * 0.130, sz + 0.020),
            rotation=(0.0, -0.35, ang),
            mat=m_rot_arcs[k % 3][0],
            bevel=0.002,
        )
    bh.add_sphere("SaucerCrown", 0.108, (0.0, 0.0, sz + 0.024), m_grey, scale=(1.0, 1.0, 0.42), segments=28, rings=10)
    bh.add_cyl("SaucerBeacon", 0.040, 0.016, (0.0, 0.0, sz + 0.068), m_beacon, vertices=20)
    bh.add_cyl("CommsMast", 0.005, 0.088, (0.0, 0.0, sz + 0.114), m_dark, vertices=8)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        iso.set_input(blue_glow_bsdf, ("Emission Strength",), 1.9 + 1.0 * wave)
        iso.set_input(beacon_bsdf, ("Emission Strength",), 1.4 + 1.5 * wave)
        for gi, (_, g_bsdf) in enumerate(m_rot_arcs):
            # 2 opposing rotating beacon arcs stepping cleanly 60 deg/frame
            dist = min((i - gi) % 3, (gi - i) % 3)
            iso.set_input(g_bsdf, ("Emission Strength",), 3.6 if dist == 0 else 0.25)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_police_surface()
