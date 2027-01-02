#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Recreation Center.

Matched faithfully to assets/ui/guide_structures/rec_center.png:
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - Dark-olive & weathered-bronze circular amphitheater pavilion framed by 4 sweeping curved
    architectural buttress arches anchored on bolted ground piers
  - REAL shadowless Fresnel glass atrium walls (add_glass_window_band) enclosing warmly lit
    golden-cream interior columns & warm Cycles point light
  - 4 upper clerestory dormer windows capped with terracotta-tan roofs
  - Beveled circular skylight dome glowing crisp turquoise-cyan behind radial metallic mullions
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "recreation_center")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_recreation_center() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.54, noise_scale=48.0, bump_strength=0.14, dust_factor=0.05)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.03)
    m_arch = iso.make_metal_material("m_arch", (0.14, 0.125, 0.082), metallic=0.38, roughness=0.46, noise_scale=46.0, bump_strength=0.14, color_var=0.14, ao_factor=0.86, dust_factor=0.06)
    m_silver = iso.make_metal_material("m_silver", (0.48, 0.50, 0.54), metallic=0.42, roughness=0.36, noise_scale=50.0, bump_strength=0.09, color_var=0.10, dust_factor=0.03)
    m_tan = iso.make_metal_material("m_tan", (0.60, 0.30, 0.16), metallic=0.20, roughness=0.46, noise_scale=46.0, bump_strength=0.10, dust_factor=0.04)
    m_glass = iso.make_glass_material("m_rc_glass", tint_rgb=(0.98, 0.94, 0.78), refl_lo=0.05, refl_hi=0.26, roughness=0.05)
    m_cyan, cyan_bsdf = iso.make_emissive_material("m_cyan", (0.06, 0.78, 0.88), strength=1.9)
    m_win = bh.make_emissive("m_win", (1.0, 0.86, 0.30), strength=2.6)
    m_win_a, win_a_bsdf = iso.make_emissive_material("m_rc_win_a", (1.0, 0.86, 0.30), strength=2.6)
    m_win_b, win_b_bsdf = iso.make_emissive_material("m_rc_win_b", (1.0, 0.86, 0.30), strength=2.6)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"RecCUG_{d_name}", d_name, start_r=0.25, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    bh.add_cyl("PavBase", 0.285, 0.038, (0.0, 0.0, 0.019), m_arch, vertices=36)
    # Real Fresnel glass atrium walls over warmly lit golden interior
    bh.add_glass_window_band(
        "AtriumGlass", (0.0, 0.0, 0.066), radius=0.286, height=0.054,
        mullions=16, m_glass=m_glass, m_mullion=m_arch, m_interior_glow=m_win,
        light_color=(1.0, 0.84, 0.34), light_energy=0.32, core_ratio=0.80,
    )
    bh.add_cyl("PavDeckRim", 0.294, 0.022, (0.0, 0.0, 0.106), m_silver, vertices=36)
    bh.add_cyl("PavTerraceTan", 0.278, 0.014, (0.0, 0.0, 0.120), m_tan, vertices=36)
    bh.add_cyl("PavTier2", 0.232, 0.072, (0.0, 0.0, 0.158), m_arch, vertices=36)

    for k in range(4):
        ang = math.radians(k * 90.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"DormerBody_{k}", scale=(0.115, 0.142, 0.056), location=(ca * 0.185, sa * 0.185, 0.172), rotation=(0.0, 0.0, ang), mat=m_silver, bevel=0.004)
        iso.add_cube(f"DormerWin_{k}", scale=(0.016, 0.122, 0.032), location=(ca * 0.242, sa * 0.242, 0.168), rotation=(0.0, 0.0, ang), mat=m_win_a if k % 2 == 0 else m_win_b, bevel=0.001)
        iso.add_cube(f"DormerRoof_{k}", scale=(0.110, 0.132, 0.014), location=(ca * 0.185, sa * 0.185, 0.205), rotation=(0.0, 0.0, ang), mat=m_tan, bevel=0.003)

    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        arch_pts = [(ca * (0.340 * (1.0 - s / 8.0) + 0.055 * (s / 8.0)), sa * (0.340 * (1.0 - s / 8.0) + 0.055 * (s / 8.0)), 0.012 + 0.212 * math.sin((s / 8.0) * math.pi * 0.52)) for s in range(9)]
        iso.add_tube_curve(f"VaultArch_{k}", arch_pts, 0.032, m_arch, resolution=6)
        iso.add_cube(f"ArchFoot_{k}", scale=(0.074, 0.070, 0.044), location=(ca * 0.325, sa * 0.325, 0.022), rotation=(0.0, 0.0, ang), mat=m_arch, bevel=0.006)
        bh.add_cyl(f"ArchBolt_{k}", 0.0055, 0.012, (ca * 0.348, sa * 0.348, 0.046), m_silver, vertices=6)

    bh.add_bolted_flange("ApexDeck", 0.140, 0.042, (0.0, 0.0, 0.212), m_arch, m_silver, bolts=12)
    bh.add_cyl("ApexCyanRing", 0.120, 0.026, (0.0, 0.0, 0.236), m_cyan, vertices=32)
    for k in range(8):
        a = math.radians(k * 45.0)
        iso.add_cube(f"ApexMull_{k}", scale=(0.038, 0.008, 0.030), location=(math.cos(a) * 0.105, math.sin(a) * 0.105, 0.240), rotation=(0.0, 0.0, a), mat=m_arch, bevel=0.001)
    bh.add_cyl("ApexSilverCap", 0.088, 0.030, (0.0, 0.0, 0.242), m_silver, vertices=28)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(cyan_bsdf, ("Emission Strength",), 1.3 + 1.05 * wa)
        iso.set_input(win_a_bsdf, ("Emission Strength",), 1.9 + 1.2 * wa)
        iso.set_input(win_b_bsdf, ("Emission Strength",), 1.9 + 1.2 * wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_recreation_center()
