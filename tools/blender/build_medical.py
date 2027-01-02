#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Medical Center.

Matched faithfully to assets/ui/guide_structures/medical.png:
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - Symmetrical 8-wing radial star hospital complex with silver walls, cobalt-blue roofs,
    raised parapets, structural roof ribs, rooftop HVAC fan pods, and 2 tiers of crisp cool
    ice-blue-white hospital windows segmented by dark vertical mullions
  - Elevated central octagonal atrium with Fresnel glass clerestory windows + subtle cool
    interior light, helipad bezel ring, and bold glowing emerald-green medical cross ('+')
    with subtle green Cycles spill light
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "medical")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_medical() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.05)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.03)
    m_wall = iso.make_metal_material("m_wall", (0.42, 0.47, 0.52), metallic=0.34, roughness=0.38, noise_scale=50.0, bump_strength=0.09, color_var=0.10, ao_factor=0.84, dust_factor=0.03)
    m_dark = iso.make_metal_material("m_dark", (0.070, 0.080, 0.095), metallic=0.48, roughness=0.48, noise_scale=48.0, bump_strength=0.12, dust_factor=0.04)
    m_roof_blue = iso.make_metal_material("m_roof_blue", (0.10, 0.30, 0.66), metallic=0.26, roughness=0.36, color_var=0.08, dust_factor=0.02)
    m_white = iso.make_metal_material("m_white", (0.86, 0.88, 0.90), metallic=0.08, roughness=0.42)
    m_glass = iso.make_glass_material("m_med_glass", tint_rgb=(0.82, 0.94, 1.0), refl_lo=0.05, refl_hi=0.24, roughness=0.05)
    m_green, green_bsdf = iso.make_emissive_material("m_med_green", (0.04, 0.72, 0.14), strength=1.25)
    m_ice_win = bh.make_emissive("m_ice_win", (0.58, 0.88, 1.0), strength=1.75)
    m_ice_pulse, ice_pulse_bsdf = iso.make_emissive_material("m_ice_pulse", (0.48, 0.86, 1.0), strength=1.75)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"MedUG_{d_name}", d_name, start_r=0.30, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    for wi in range(8):
        ang = math.radians(wi * 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        px, py = -sa, ca
        wing_len, wing_w, mid_r, h = 0.22, 0.115, 0.225, 0.155
        iso.add_cube(f"Wing_{wi}", scale=(wing_len, wing_w, h), location=(ca * mid_r, sa * mid_r, h * 0.5), rotation=(0.0, 0.0, ang), mat=m_wall, bevel=0.004)
        iso.add_cube(f"WingRoof_{wi}", scale=(wing_len - 0.026, wing_w - 0.026, 0.014), location=(ca * mid_r, sa * mid_r, h + 0.002), rotation=(0.0, 0.0, ang), mat=m_roof_blue, bevel=0.001)
        # Rooftop structural rib & HVAC fan unit on diagonal wings
        if wi % 2 == 1:
            bh.add_cyl(f"WingHvac_{wi}", 0.018, 0.012, (ca * (mid_r + 0.03), sa * (mid_r + 0.03), h + 0.014), m_dark, vertices=12)
        for side in (-1.0, 1.0):
            iso.add_cube(f"WingPara_{wi}_{int(side)}", scale=(wing_len, 0.014, 0.022), location=(ca * mid_r + px * side * (wing_w * 0.5 - 0.007), sa * mid_r + py * side * (wing_w * 0.5 - 0.007), h + 0.009), rotation=(0.0, 0.0, ang), mat=m_wall, bevel=0.002)
            for wz in (0.056, 0.106):
                iso.add_cube(f"WingWin_{wi}_{int(side)}_{wz:.2f}", scale=(wing_len * 0.72, 0.010, 0.024), location=(ca * (mid_r + 0.01) + px * side * (wing_w * 0.5 + 0.001), sa * (mid_r + 0.01) + py * side * (wing_w * 0.5 + 0.001), wz), rotation=(0.0, 0.0, ang), mat=m_ice_pulse if (wi % 2 == 1 and wz > 0.08) else m_ice_win, bevel=0.001)
                for m_off in (-0.04, 0.0, 0.04):
                    iso.add_cube(f"WingMull_{wi}_{int(side)}_{wz:.2f}_{m_off:+.2f}", scale=(0.007, 0.013, 0.028), location=(ca * (mid_r + 0.01 + m_off) + px * side * (wing_w * 0.5 + 0.002), sa * (mid_r + 0.01 + m_off) + py * side * (wing_w * 0.5 + 0.002), wz), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.0005)
        for wz in (0.056, 0.106):
            iso.add_cube(f"WingEndWin_{wi}_{wz:.2f}", scale=(0.010, wing_w * 0.66, 0.024), location=(ca * (mid_r + wing_len * 0.5 + 0.001), sa * (mid_r + wing_len * 0.5 + 0.001), wz), rotation=(0.0, 0.0, ang), mat=m_ice_win, bevel=0.001)

    bh.add_cyl("MedHub", 0.186, 0.185, (0.0, 0.0, 0.092), m_wall, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_glass_window_band(
        "PentGlass", (0.0, 0.0, 0.212), radius=0.158, height=0.044,
        mullions=8, m_glass=m_glass, m_mullion=m_wall, m_interior_glow=m_ice_win,
        light_color=(0.62, 0.90, 1.0), light_energy=0.20, core_ratio=0.80,
    )
    bh.add_bolted_flange("PentCap", 0.170, 0.032, (0.0, 0.0, 0.252), m_wall, m_dark, bolts=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_torus("HeliRing", 0.114, 0.009, (0.0, 0.0, 0.270), m_white, major_seg=36, minor_seg=6)
    iso.add_cube("CrossA", scale=(0.150, 0.048, 0.012), location=(0.0, 0.0, 0.272), mat=m_green, bevel=0.002)
    iso.add_cube("CrossB", scale=(0.048, 0.150, 0.012), location=(0.0, 0.0, 0.272), mat=m_green, bevel=0.002)
    gr_d = bpy.data.lights.new("MedCrossLight", type="POINT")
    gr_d.color = (0.10, 0.90, 0.28)
    gr_d.energy = 0.04
    gr_d.shadow_soft_size = 0.06
    gr_l = bpy.data.objects.new("MedCrossLight", gr_d)
    gr_l.location = (0.0, 0.0, 0.305)
    iso.link_obj(gr_l)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        # Gentle reassuring heartbeat double-swell curve, strictly capped so helipad stays crisp grey
        hb = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        iso.set_input(green_bsdf, ("Emission Strength",), 0.95 + 0.60 * hb)
        gr_d.energy = 0.025 + 0.035 * hb
        iso.set_input(ice_pulse_bsdf, ("Emission Strength",), 1.35 + 0.95 * (1.0 - hb))
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_medical()
