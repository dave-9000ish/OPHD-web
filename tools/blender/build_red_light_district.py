#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Red Light District.

Matched faithfully to assets/ui/guide_structures/red_light.png (rich deep neon-violet
and crimson — NEVER pastel pink!):
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm) bathed in controlled
    deep violet underside glow
  - Sleek dark gunmetal circular club drum with riveted metallic rim ribs, glowing
    neon-violet perimeter band, recessed radial pure-crimson wedge panels (G <= 0.015),
    and bolted dark center pad
  - Twin cantilevered circular lounge balconies on left & right enclosed in SMOKED
    shadowless Fresnel glass domes revealing glowing deep magenta-crimson bar lights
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "red_light_district")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_red_light_district() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.045, 0.046, 0.056), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.04)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.44, 0.44, 0.50), metallic=0.58, roughness=0.36, noise_scale=52.0, bump_strength=0.10, dust_factor=0.02)
    m_dark = iso.make_metal_material("m_dark", (0.036, 0.036, 0.044), metallic=0.52, roughness=0.48, noise_scale=48.0, bump_strength=0.14, color_var=0.12, ao_factor=0.88, dust_factor=0.04)
    m_steel = iso.make_metal_material("m_steel", (0.20, 0.21, 0.24), metallic=0.58, roughness=0.38, dust_factor=0.02)
    m_red_panel = iso.make_metal_material("m_red_panel", (0.68, 0.020, 0.010), metallic=0.26, roughness=0.36, color_var=0.08)
    m_gold = iso.make_metal_material("m_gold", (0.72, 0.50, 0.14), metallic=0.64, roughness=0.30)
    m_glass = iso.make_glass_material("m_club_glass", tint_rgb=(0.45, 0.14, 0.38), refl_lo=0.12, refl_hi=0.44, roughness=0.05)

    m_magenta, mag_bsdf = iso.make_emissive_material("m_magenta", (0.72, 0.02, 0.32), strength=1.35)
    m_violet, vio_bsdf = iso.make_emissive_material("m_violet", (0.30, 0.015, 0.84), strength=1.35)
    m_red_glow, red_bsdf = iso.make_emissive_material("m_red_glow", (1.0, 0.014, 0.008), strength=1.70)
    m_red_l, red_l_bsdf = iso.make_emissive_material("m_red_l", (1.0, 0.014, 0.008), strength=1.70)
    m_red_r, red_r_bsdf = iso.make_emissive_material("m_red_r", (1.0, 0.014, 0.008), strength=1.70)
    rl_lights = []

    for d_name, dx, dy, ang in (("E", 1, 0, 0.0), ("N", 0, 1, math.pi * 0.5), ("W", -1, 0, math.pi), ("S", 0, -1, math.pi * 1.5)):
        bh.add_flush_ug_tube_arm(f"RLUG_{d_name}", d_name, start_r=0.20, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)
        collar = bh.add_cyl(f"RLCollar_{d_name}", iso.TUBE_RADIUS + 0.018, 0.030, (dx * 0.245, dy * 0.245, iso.TUBE_CENTER_Z + 0.014), m_magenta, rotation=(0.0, math.pi * 0.5, ang), vertices=26)
        iso._clip_mesh_above_ground(collar, 0.0)
        if d_name in ("S", "E"):
            pl_d = bpy.data.lights.new(f"RLLight_{d_name}", type="POINT")
            pl_d.color = (0.72, 0.04, 0.68)
            pl_d.energy = 0.11
            pl_d.shadow_soft_size = 0.04
            pl = bpy.data.objects.new(f"RLLight_{d_name}", pl_d)
            pl.location = (dx * 0.30, dy * 0.30, 0.11)
            iso.link_obj(pl)
            rl_lights.append(pl_d)

    bh.add_cyl("ClubDrum", 0.240, 0.210, (0.0, 0.0, 0.105), m_dark, vertices=36)
    bh.add_cyl("ClubVioletBand", 0.246, 0.032, (0.0, 0.0, 0.168), m_violet, vertices=36)
    for k in range(12):
        a = math.radians(k * 30.0)
        iso.add_cube(f"DrumRib_{k}", scale=(0.016, 0.012, 0.195), location=(math.cos(a) * 0.244, math.sin(a) * 0.244, 0.105), rotation=(0.0, 0.0, a), mat=m_steel, bevel=0.002)
    bh.add_bolted_flange("ClubRoofDeck", 0.260, 0.024, (0.0, 0.0, 0.214), m_dark, m_steel, bolts=16)
    for k in range(8):
        ang = math.radians(k * 45.0)
        iso.add_cube(f"RedWedge_{k}", scale=(0.095, 0.088, 0.014), location=(math.cos(ang) * 0.188, math.sin(ang) * 0.188, 0.224), rotation=(0.0, 0.0, ang), mat=m_red_panel, bevel=0.002)
    bh.add_torus("CenterGlowRing", 0.108, 0.0085, (0.0, 0.0, 0.228), m_red_glow, major_seg=32, minor_seg=6)
    bh.add_bolted_flange("CenterPad", 0.102, 0.016, (0.0, 0.0, 0.228), m_dark, m_steel, bolts=8)

    # Twin cantilevered circular lounge balconies enclosed in smoked shadowless Fresnel glass domes
    for b_name, sgn in (("L", -1.0), ("R", 1.0)):
        bx, by = sgn * 0.265, sgn * 0.265
        iso.add_tube_curve(f"BalconyNeck_{b_name}", [(sgn * 0.16, sgn * 0.16, 0.115), (sgn * 0.23, sgn * 0.23, 0.145), (bx, by, 0.235)], 0.050, m_violet, resolution=6)
        bh.add_bolted_flange(f"BalcDeck_{b_name}", 0.096, 0.022, (bx, by, 0.244), m_gold, m_dark, bolts=8)
        bh.add_cyl(f"BalcRed_{b_name}", 0.070, 0.026, (bx, by, 0.266), m_red_l if b_name == "L" else m_red_r, vertices=20)
        bh.add_cyl(f"BalcVio_{b_name}", 0.048, 0.042, (bx, by, 0.284), m_violet, vertices=16)
        g_dome = bh.add_sphere(f"BalcGlass_{b_name}", 0.088, (bx, by, 0.258), m_glass, scale=(1.0, 1.0, 1.08), segments=24, rings=12)
        g_dome.visible_shadow = False

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(mag_bsdf, ("Emission Strength",), 0.88 + 0.94 * wa)
        iso.set_input(vio_bsdf, ("Emission Strength",), 0.88 + 0.94 * wb)
        iso.set_input(red_bsdf, ("Emission Strength",), 1.2 + 1.0 * wa)
        iso.set_input(red_l_bsdf, ("Emission Strength",), 1.1 + 1.15 * wa)
        iso.set_input(red_r_bsdf, ("Emission Strength",), 1.1 + 1.15 * wb)
        for li, ld in enumerate(rl_lights):
            ld.energy = 0.08 + 0.06 * (wa if li == 0 else wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_red_light_district()
