#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Commercial Facility.

Matched faithfully to assets/ui/guide_structures/commercial.png:
  - 4 corrugated underground bellows arms emerging from wide silver-steel portal sleeves
    with warm-amber side windows & bolted copper-orange collar rims
  - 2-story Art-Deco buttressed silver rotunda with 2 tiers of glowing golden-cream arcade
    windows behind REAL shadowless Fresnel glass (add_glass_window_band) & vertical silver piers
  - Faceted glowing amber-gold geodesic glass dome framed by 8 curved dark-bronze meridian ribs
    (add_curved_meridian_rib) & warm internal Cycles point light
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "commercial")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_commercial() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, dust_factor=0.05)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, color_var=0.12, dust_factor=0.03)
    m_silver = iso.make_metal_material("m_silver", (0.54, 0.58, 0.63), metallic=0.44, roughness=0.32, noise_scale=50.0, bump_strength=0.08, color_var=0.10, ao_factor=0.84, dust_factor=0.02)
    m_dark = iso.make_metal_material("m_dark", (0.060, 0.066, 0.076), metallic=0.52, roughness=0.48, noise_scale=48.0, bump_strength=0.12, color_var=0.12, dust_factor=0.05)
    m_blue = iso.make_metal_material("m_blue", (0.09, 0.28, 0.74), metallic=0.30, roughness=0.34, color_var=0.08, dust_factor=0.02)
    m_copper = iso.make_metal_material("m_copper", (0.76, 0.34, 0.05), metallic=0.44, roughness=0.34, color_var=0.10, dust_factor=0.02)
    m_gold_glass = iso.make_glass_material("m_gold_glass", tint_rgb=(1.0, 0.74, 0.28), refl_lo=0.08, refl_hi=0.36, roughness=0.06)
    m_win_glass = iso.make_glass_material("m_win_glass", tint_rgb=(1.0, 0.94, 0.76), refl_lo=0.04, refl_hi=0.22, roughness=0.05)
    m_gold_core, gold_core_bsdf = iso.make_emissive_material("m_gold_core", (1.0, 0.44, 0.03), strength=1.35)
    m_win = bh.make_emissive("m_win", (1.0, 0.84, 0.30), strength=2.2)
    m_win_a, win_a_bsdf = iso.make_emissive_material("m_com_win_a", (1.0, 0.86, 0.34), strength=2.2)
    m_win_b, win_b_bsdf = iso.make_emissive_material("m_com_win_b", (1.0, 0.82, 0.28), strength=2.2)

    for d_idx, d_name in enumerate(("E", "N", "W", "S")):
        ang = math.radians(d_idx * 90.0)
        dx, dy = math.cos(ang), math.sin(ang)
        px, py = -dy, dx
        bh.add_flush_ug_tube_arm(f"ComUG_{d_name}", d_name, start_r=0.31, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)
        sleeve = bh.add_cyl(f"ComSleeve_{d_name}", 0.102, 0.165, (dx * 0.26, dy * 0.26, iso.TUBE_CENTER_Z + 0.022), m_silver, rotation=(0.0, math.pi * 0.5, ang), vertices=28)
        iso._clip_mesh_above_ground(sleeve, 0.0)
        rim = bh.add_cyl(f"ComRim_{d_name}", 0.109, 0.028, (dx * 0.335, dy * 0.335, iso.TUBE_CENTER_Z + 0.022), m_copper, rotation=(0.0, math.pi * 0.5, ang), vertices=28)
        iso._clip_mesh_above_ground(rim, 0.0)
        for side in (-1.0, 1.0):
            iso.add_cube(f"ComSW_{d_name}_{int(side)}", scale=(0.088, 0.014, 0.032), location=(dx * 0.265 + px * side * 0.098, dy * 0.265 + py * side * 0.098, 0.068), rotation=(0.0, 0.0, ang), mat=m_win_a if (d_idx + (1 if side > 0 else 0)) % 2 == 0 else m_win_b, bevel=0.002)

    # 2-story Art-Deco rotunda with Fresnel glass arcade window tiers
    bh.add_cyl("RotundaBase", 0.252, 0.095, (0.0, 0.0, 0.048), m_silver, vertices=40)
    for tz in (0.125, 0.175):
        bh.add_glass_window_band(
            f"Arcade_{tz:.3f}", (0.0, 0.0, tz), radius=0.246, height=0.034,
            mullions=20, m_glass=m_win_glass, m_mullion=m_dark, m_interior_glow=m_win, core_ratio=0.88,
        )
    for rz in (0.098, 0.150, 0.200):
        bh.add_cyl(f"Span_{rz:.3f}", 0.252, 0.016, (0.0, 0.0, rz), m_silver, vertices=40)

    # 4 bold vertical buttress piers with cobalt-blue accent strips & bolted bases
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"Rib_{k}", scale=(0.044, 0.048, 0.252), location=(ca * 0.246, sa * 0.246, 0.126), rotation=(0.0, 0.0, ang), mat=m_silver, bevel=0.005)
        iso.add_cube(f"RibBlue_{k}", scale=(0.012, 0.028, 0.215), location=(ca * 0.265, sa * 0.265, 0.145), rotation=(0.0, 0.0, ang), mat=m_blue, bevel=0.002)

    # Stepped parapet + cobalt accent ring + glowing amber-gold geodesic glass dome & curved ribs
    bh.add_bolted_flange("Parapet", 0.258, 0.048, (0.0, 0.0, 0.228), m_silver, m_dark, bolts=16)
    bh.add_cyl("ParapetIn", 0.216, 0.036, (0.0, 0.0, 0.264), m_silver, vertices=36)
    bh.add_cyl("BlueRing", 0.222, 0.018, (0.0, 0.0, 0.258), m_blue, vertices=36)

    bh.add_sphere("GoldInnerCore", 0.142, (0.0, 0.0, 0.270), m_gold_core, scale=(1.0, 1.0, 0.68), segments=28, rings=14)
    gold_dome = bh.add_sphere("GoldDomeGlass", 0.190, (0.0, 0.0, 0.270), m_gold_glass, scale=(1.0, 1.0, 0.72), segments=32, rings=16)
    gold_dome.visible_shadow = False
    for k in range(8):
        bh.add_curved_meridian_rib(
            f"DomeRib_{k}", 0.0, 0.0, 0.190, 0.270, 0.72,
            theta=math.radians(k * 45.0), phi_start=0.06, phi_end=1.28,
            width=0.012, thick=0.008, mat=m_dark, steps=10,
        )
    bh.add_torus("DomeBaseRim", 0.190, 0.010, (0.0, 0.0, 0.278), m_dark, major_seg=36, minor_seg=6)
    bh.add_bolted_flange("DomeApex", 0.056, 0.016, (0.0, 0.0, 0.398), m_copper, m_dark, bolts=8)

    dome_lt_d = bpy.data.lights.new("ComDomeLight", type="POINT")
    dome_lt_d.color = (1.0, 0.72, 0.22)
    dome_lt_d.energy = 0.22
    dome_lt_d.shadow_soft_size = 0.08
    dome_lt = bpy.data.objects.new("ComDomeLight", dome_lt_d)
    dome_lt.location = (0.0, 0.0, 0.335)
    iso.link_obj(dome_lt)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(gold_core_bsdf, ("Emission Strength",), 1.05 + 0.55 * wa)
        dome_lt_d.energy = 0.17 + 0.10 * wa
        iso.set_input(win_a_bsdf, ("Emission Strength",), 1.65 + 1.15 * wa)
        iso.set_input(win_b_bsdf, ("Emission Strength",), 1.65 + 1.15 * wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_commercial()
