#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Underground Laboratory.

Matched faithfully to assets/ui/guide_structures/laboratory.png:
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - Wide silver-steel & olive cleanroom dome with electric-cyan pressure-seal light ring,
    burnt-orange collar, curved dark meridian ribs (add_curved_meridian_rib), and bolted
    deep-navy sensor skylight cap
  - 4 radial cryo-pods with translucent amber-yellow Fresnel glass specimen domes enclosing
    warmly lit golden cores, bridge beams with crimson LEDs, and curved orange/green manifolds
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "laboratory_underground")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_laboratory_underground() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.05)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.03)
    m_olive = iso.make_metal_material("m_olive", (0.20, 0.19, 0.13), metallic=0.32, roughness=0.48, noise_scale=46.0, bump_strength=0.12, color_var=0.14, dust_factor=0.06)
    m_grey = iso.make_metal_material("m_grey", (0.46, 0.48, 0.52), metallic=0.42, roughness=0.34, noise_scale=50.0, bump_strength=0.08, dust_factor=0.04)
    m_dark = iso.make_metal_material("m_dark", (0.044, 0.046, 0.052), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.06)
    m_orange = iso.make_metal_material("m_orange", (0.78, 0.32, 0.02), metallic=0.28, roughness=0.36, dust_factor=0.04)
    m_blue = iso.make_metal_material("m_blue", (0.09, 0.30, 0.76), metallic=0.30, roughness=0.34, dust_factor=0.02)
    m_navy = iso.make_metal_material("m_navy", (0.03, 0.06, 0.28), metallic=0.36, roughness=0.28)
    m_green = iso.make_metal_material("m_green", (0.08, 0.48, 0.11), metallic=0.24, roughness=0.40)
    m_amber_glass = iso.make_glass_material("m_lab_amber", tint_rgb=(1.0, 0.84, 0.36), refl_lo=0.08, refl_hi=0.34, roughness=0.06)
    m_gold_a, gold_a_bsdf = iso.make_emissive_material("m_gold_a", (1.0, 0.72, 0.08), strength=1.7)
    m_gold_b, gold_b_bsdf = iso.make_emissive_material("m_gold_b", (1.0, 0.72, 0.08), strength=1.7)
    m_cyan, cyan_bsdf = iso.make_emissive_material("m_cyan", (0.18, 0.76, 1.0), strength=2.3)
    m_red, red_bsdf = iso.make_emissive_material("m_red", (1.0, 0.02, 0.006), strength=2.0)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"LabUG_{d_name}", d_name, start_r=0.19, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    bh.add_cyl("LabBase", 0.232, 0.095, (0.0, 0.0, 0.048), m_dark, vertices=36)
    bh.add_cyl("LabCyanRing", 0.236, 0.030, (0.0, 0.0, 0.110), m_cyan, vertices=36)
    bh.add_cyl("LabDrum", 0.226, 0.072, (0.0, 0.0, 0.156), m_olive, vertices=36)
    bh.add_torus("LabOrangeCollar", 0.226, 0.016, (0.0, 0.0, 0.194), m_orange, major_seg=36, minor_seg=8)
    bh.add_sphere("LabDome", 0.214, (0.0, 0.0, 0.192), m_grey, scale=(1.0, 1.0, 0.56), segments=36, rings=16)
    for k in range(8):
        bh.add_curved_meridian_rib(
            f"LabRib_{k}", 0.0, 0.0, 0.214, 0.192, 0.56,
            theta=math.radians(k * 45.0 + 22.5), phi_start=0.16, phi_end=1.18,
            width=0.013, thick=0.008, mat=m_dark, steps=8,
        )
    bh.add_bolted_flange("LabSkylightRim", 0.104, 0.016, (0.0, 0.0, 0.304), m_grey, m_dark, bolts=10)
    bh.add_cyl("LabSkylight", 0.090, 0.018, (0.0, 0.0, 0.306), m_navy, vertices=28)

    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        px, py = -sa, ca
        rx, ry = ca * 0.315, sa * 0.315
        bh.add_bolted_flange(f"AuxRim_{k}", 0.118, 0.018, (rx, ry, 0.009), m_grey, m_dark, bolts=8)
        bh.add_cyl(f"AuxBase_{k}", 0.106, 0.068, (rx, ry, 0.046), m_dark, vertices=26)
        bh.add_cyl(f"AuxBlue_{k}", 0.103, 0.042, (rx, ry, 0.096), m_blue, vertices=26)
        # Translucent amber-yellow Fresnel glass specimen dome over warmly lit golden core
        bh.add_sphere(f"AuxCore_{k}", 0.060, (rx, ry, 0.118), m_gold_a if k % 2 == 0 else m_gold_b, scale=(1.0, 1.0, 0.48), segments=18, rings=8)
        gd = bh.add_sphere(f"AuxCap_{k}", 0.096, (rx, ry, 0.116), m_amber_glass, scale=(1.0, 1.0, 0.54), segments=24, rings=12)
        gd.visible_shadow = False
        iso.add_cube(f"AuxBridge_{k}", scale=(0.135, 0.042, 0.032), location=(ca * 0.255, sa * 0.255, 0.184), rotation=(0.0, 0.0, ang), mat=m_olive, bevel=0.003)
        iso.add_cube(f"AuxRed_{k}", scale=(0.032, 0.022, 0.016), location=(ca * 0.295, sa * 0.295, 0.204), rotation=(0.0, 0.0, ang), mat=m_red, bevel=0.002)
        iso.add_tube_curve(f"AuxPipeO_{k}", [(rx + px * 0.065, ry + py * 0.065, 0.165), (rx + px * 0.102, ry + py * 0.102, 0.125), (rx + px * 0.098, ry + py * 0.098, 0.018)], 0.0088, m_orange, resolution=5)
        iso.add_tube_curve(f"AuxPipeG_{k}", [(rx - px * 0.065, ry - py * 0.065, 0.165), (rx - px * 0.102, ry - py * 0.102, 0.125), (rx - px * 0.098, ry - py * 0.098, 0.018)], 0.0088, m_green, resolution=5)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(cyan_bsdf, ("Emission Strength",), 1.45 + 1.0 * wa)
        iso.set_input(gold_a_bsdf, ("Emission Strength",), 1.2 + 1.05 * wa)
        iso.set_input(gold_b_bsdf, ("Emission Strength",), 1.2 + 1.05 * wb)
        iso.set_input(red_bsdf, ("Emission Strength",), 1.0 + 1.6 * wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_laboratory_underground()
