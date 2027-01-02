#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Residence (residential_1).

Matched faithfully to assets/ui/guide_structures/residence.png:
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - Central octagonal dark-steel core rising 2 stacked stories with vertical structural ribs
  - 2 tiers of 4 cantilevered cylindrical cobalt-blue & slate-steel habitat pods (8 pods!)
    with dark circumferential rib straps, riveted end caps, recessed glowing warm-yellow
    apartment windows with mullions, and subtle warm Cycles spill light
  - Octagonal penthouse cupola with glass wraparound windows behind mullions & cobalt X-rib roof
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "residential_1")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_residential_1() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.54, noise_scale=48.0, bump_strength=0.14, color_var=0.14, dust_factor=0.06)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, color_var=0.12, dust_factor=0.04)
    m_grey = iso.make_metal_material("m_grey", (0.36, 0.41, 0.48), metallic=0.40, roughness=0.38, noise_scale=48.0, bump_strength=0.10, color_var=0.14, ao_factor=0.86, dust_factor=0.04)
    m_dark = iso.make_metal_material("m_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.06)
    m_blue = iso.make_metal_material("m_blue", (0.09, 0.25, 0.72), metallic=0.30, roughness=0.34, noise_scale=46.0, bump_strength=0.08, color_var=0.10, dust_factor=0.02)
    m_glass = iso.make_glass_material("m_res_glass", tint_rgb=(0.98, 0.94, 0.76), refl_lo=0.04, refl_hi=0.22, roughness=0.05)
    m_win = bh.make_emissive("m_win", (1.0, 0.86, 0.26), strength=2.4)
    m_win_a, win_a_bsdf = iso.make_emissive_material("m_win_a", (1.0, 0.86, 0.26), strength=2.4)
    m_win_b, win_b_bsdf = iso.make_emissive_material("m_win_b", (1.0, 0.84, 0.24), strength=2.4)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"ResUG_{d_name}", d_name, start_r=0.14, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    # Central dark-steel structural core with vertical corner ribs
    bh.add_cyl("ResCore", 0.148, 0.35, (0.0, 0.0, 0.175), m_dark, vertices=16)
    for k in range(4):
        a = math.radians(k * 90.0 + 45.0)
        iso.add_cube(f"CoreRib_{k}", scale=(0.018, 0.018, 0.33), location=(math.cos(a) * 0.146, math.sin(a) * 0.146, 0.175), rotation=(0.0, 0.0, a), mat=m_grey, bevel=0.002)
    bh.add_cyl("ResCoreBlue", 0.150, 0.042, (0.0, 0.0, 0.318), m_blue, vertices=24)

    # Two stacked tiers of 4 cantilevered habitat pods with bolted collars & mullioned windows
    for t_idx, tz in enumerate((0.135, 0.255)):
        for d_idx, d_name in enumerate(("E", "N", "W", "S")):
            ang = math.radians(d_idx * 90.0)
            dx, dy = math.cos(ang), math.sin(ang)
            px, py = -dy, dx
            bh.add_cyl(f"Pod_{t_idx}_{d_name}", 0.068, 0.210, (dx * 0.235, dy * 0.235, tz), m_grey, rotation=(0.0, math.pi * 0.5, ang), vertices=26)
            bh.add_bolted_flange(f"PodCollarOut_{t_idx}_{d_name}", 0.074, 0.032, (dx * 0.328, dy * 0.328, tz), m_blue, m_dark, bolts=8, rotation=(0.0, math.pi * 0.5, ang))
            bh.add_cyl(f"PodCollarIn_{t_idx}_{d_name}", 0.074, 0.024, (dx * 0.148, dy * 0.148, tz), m_blue, rotation=(0.0, math.pi * 0.5, ang), vertices=24)
            bh.add_cyl(f"PodCap_{t_idx}_{d_name}", 0.052, 0.012, (dx * 0.344, dy * 0.344, tz), m_grey, rotation=(0.0, math.pi * 0.5, ang), vertices=18)
            bh.add_cyl(f"PodHatch_{t_idx}_{d_name}", 0.024, 0.014, (dx * 0.348, dy * 0.348, tz), m_dark, rotation=(0.0, math.pi * 0.5, ang), vertices=12)
            for b_r in (0.205, 0.265):
                bh.add_cyl(f"PodBand_{t_idx}_{d_name}_{b_r}", 0.071, 0.012, (dx * b_r, dy * b_r, tz), m_dark, rotation=(0.0, math.pi * 0.5, ang), vertices=24)
            for side in (-1.0, 1.0):
                for wz in (-0.018, 0.018):
                    for wi_idx, wr in enumerate((0.180, 0.235, 0.290)):
                        sel = (t_idx * 3 + d_idx + wi_idx + (1 if wz > 0 else 0) + (1 if side > 0 else 0)) % 8
                        w_mat = m_win_a if sel == 0 else (m_win_b if sel == 4 else m_win)
                        iso.add_cube(f"PodWinFr_{t_idx}_{d_name}_{int(side)}_{wz:.2f}_{wr:.2f}", scale=(0.030, 0.012, 0.022), location=(dx * wr + px * side * 0.065, dy * wr + py * side * 0.065, tz + wz), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)
                        iso.add_cube(f"PodWin_{t_idx}_{d_name}_{int(side)}_{wz:.2f}_{wr:.2f}", scale=(0.024, 0.014, 0.016), location=(dx * wr + px * side * 0.066, dy * wr + py * side * 0.066, tz + wz), rotation=(0.0, 0.0, ang), mat=w_mat, bevel=0.001)

    # Central penthouse cupola with Fresnel glass wraparound windows + cobalt X-rib cap + HVAC vents
    bh.add_bolted_flange("CupolaBase", 0.120, 0.030, (0.0, 0.0, 0.352), m_dark, m_grey, bolts=10)
    bh.add_glass_window_band(
        "CupolaGlass", (0.0, 0.0, 0.382), radius=0.100, height=0.032,
        mullions=8, m_glass=m_glass, m_mullion=m_dark, m_interior_glow=m_win,
        light_color=(1.0, 0.84, 0.32), light_energy=0.18, core_ratio=0.80,
    )
    bh.add_cyl("CupolaRim", 0.108, 0.016, (0.0, 0.0, 0.404), m_dark, vertices=24)
    bh.add_cyl("CupolaRoof", 0.094, 0.028, (0.0, 0.0, 0.422), m_blue, vertices=24)
    iso.add_cube("CupolaCrossA", scale=(0.186, 0.026, 0.032), location=(0.0, 0.0, 0.424), mat=m_dark, bevel=0.002)
    iso.add_cube("CupolaCrossB", scale=(0.026, 0.186, 0.032), location=(0.0, 0.0, 0.424), mat=m_dark, bevel=0.002)
    bh.add_cyl("RoofHvac", 0.022, 0.014, (0.0, 0.0, 0.444), m_grey, vertices=12)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(win_a_bsdf, ("Emission Strength",), 1.35 + 1.85 * wa)
        iso.set_input(win_b_bsdf, ("Emission Strength",), 1.35 + 1.85 * wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_residential_1()
