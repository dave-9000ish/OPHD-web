#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Surface Lab (Hot Lab).

Matched faithfully to assets/ui/guide_structures/hot_lab.png:
  - 4 ground-clipped flush colony tube arms (E/N/W/S) + concrete base apron
  - Giant central silver-white spherical bio-lab dome with curved dark bmesh meridian ribs
    (add_curved_meridian_rib), 2 wrap-around rows of cool ice-blue-white windows behind
    vertical mullions, burnt-orange shoulder collar with rivets, emerald-green top ring
  - 4 smaller diagonal containment pods with fiery crimson portholes (G <= 0.015), burnt-orange
    shoulder collars, curved dark ribs, royal-blue caps & pressurized bridge ducts to core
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "labo_surface")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_labo_surface() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_white = iso.make_metal_material("m_white", (0.70, 0.74, 0.78), metallic=0.18, roughness=0.40, noise_scale=48.0, bump_strength=0.08, color_var=0.10, dust_factor=0.05)
    m_silver = iso.make_metal_material("m_silver", (0.60, 0.65, 0.72), metallic=0.44, roughness=0.34, noise_scale=50.0, bump_strength=0.08, dust_factor=0.04)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.054), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.06)
    m_orange = iso.make_metal_material("m_orange", (0.80, 0.34, 0.02), metallic=0.26, roughness=0.36, color_var=0.08, dust_factor=0.04)
    m_green_cap = iso.make_metal_material("m_green_cap", (0.05, 0.48, 0.09), metallic=0.22, roughness=0.38)
    m_blue_cap = iso.make_metal_material("m_blue_cap", (0.08, 0.30, 0.80), metallic=0.26, roughness=0.36)
    m_olive = iso.make_metal_material("m_olive", (0.16, 0.17, 0.14), metallic=0.32, roughness=0.50, color_var=0.14, dust_factor=0.08)

    m_win = bh.make_emissive("m_win", (1.0, 0.80, 0.24), strength=1.35)
    m_ice_lo, ice_lo_bsdf = iso.make_emissive_material("m_ice_lo", (0.26, 0.78, 1.0), strength=2.1)
    m_ice_hi, ice_hi_bsdf = iso.make_emissive_material("m_ice_hi", (0.26, 0.78, 1.0), strength=2.1)
    m_red_a, red_a_bsdf = iso.make_emissive_material("m_red_a", (1.0, 0.015, 0.004), strength=2.05)
    m_red_b, red_b_bsdf = iso.make_emissive_material("m_red_b", (1.0, 0.015, 0.004), strength=2.05)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"HLArt_{d_name}", d_name, start_r=0.22, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    bh.add_cyl("HLFoot", 0.246, 0.012, (0.0, 0.0, 0.006), m_concrete, vertices=28)
    bh.add_cyl("HLBase", 0.23, 0.055, (0.0, 0.0, 0.028), m_dark, vertices=28)

    cz, cr = 0.205, 0.215
    bh.add_sphere("MainDome", cr, (0.0, 0.0, cz), m_white, segments=40, rings=22)
    bh.add_torus("MainDarkBand", cr * 0.99, 0.014, (0.0, 0.0, cz - 0.042), m_dark, major_seg=40, minor_seg=8)
    for rz in (-0.008, 0.028):
        rr = math.sqrt(max(1e-5, cr * cr - rz * rz))
        bh.add_cyl(f"MainWin_{rz:.3f}", rr + 0.002, 0.026, (0.0, 0.0, cz + rz), m_ice_lo if rz < 0 else m_ice_hi, vertices=36)
    for k in range(28):
        ang = math.radians(k * (360.0 / 28.0))
        iso.add_cube(f"MainMull_{k}", scale=(0.010, 0.009, 0.072), location=(math.cos(ang) * (cr + 0.002), math.sin(ang) * (cr + 0.002), cz + 0.010), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)
    r_sh = math.sqrt(max(1e-5, cr * cr - 0.082 * 0.082))
    bh.add_torus("MainOrangeShoulder", r_sh + 0.002, 0.024, (0.0, 0.0, cz + 0.082), m_orange, major_seg=36, minor_seg=8)
    bh.add_sphere("MainCrown", cr * 0.84, (0.0, 0.0, cz + 0.075), m_silver, scale=(1.0, 1.0, 0.72), segments=32, rings=14)
    for k in range(8):
        bh.add_curved_meridian_rib(
            f"MainRib_{k}", 0.0, 0.0, cr * 0.84, cz + 0.075, 0.72,
            theta=math.radians(k * 45.0), phi_start=0.35, phi_end=1.18,
            width=0.012, thick=0.008, mat=m_dark, steps=8,
        )
    bh.add_bolted_flange("MainGreenCap", 0.106, 0.018, (0.0, 0.0, cz + 0.200), m_green_cap, m_dark, bolts=8)

    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        px, py = ca * 0.295, sa * 0.295
        pz, pr = 0.115, 0.118
        # Pressurized elevated bridge duct linking each satellite pod to the central dome
        bh.add_rigid_pipe_segment(f"PodBridge_{k}", (ca * 0.15, sa * 0.15, 0.10), (px, py, 0.10), 0.032, m_dark, vertices=12)
        bh.add_cyl(f"PodFoot_{k}", 0.114, 0.016, (px, py, 0.008), m_concrete, vertices=22)
        bh.add_sphere(f"Pod_{k}", pr, (px, py, pz), m_olive, segments=28, rings=14)
        for rz in (-0.022, 0.014):
            rr = math.sqrt(max(1e-5, pr * pr - rz * rz)) + 0.002
            for wi in range(12):
                wa = math.radians(wi * 30.0)
                iso.add_cube(f"PodPort_{k}_{rz:.2f}_{wi}", scale=(0.012, 0.024, 0.018), location=(px + math.cos(wa) * rr, py + math.sin(wa) * rr, pz + rz), rotation=(0.0, 0.0, wa), mat=m_red_a if k % 2 == 0 else m_red_b, bevel=0.002)
        r_psh = math.sqrt(max(1e-5, pr * pr - 0.048 * 0.048))
        bh.add_torus(f"PodOrange_{k}", r_psh + 0.002, 0.014, (px, py, pz + 0.048), m_orange, major_seg=24, minor_seg=6)
        bh.add_sphere(f"PodCrown_{k}", pr * 0.84, (px, py, pz + 0.040), m_silver, scale=(1.0, 1.0, 0.72), segments=22, rings=10)
        for ri in range(6):
            bh.add_curved_meridian_rib(
                f"PodRib_{k}_{ri}", px, py, pr * 0.84, pz + 0.040, 0.72,
                theta=math.radians(ri * 60.0), phi_start=0.38, phi_end=1.18,
                width=0.009, thick=0.006, mat=m_dark, steps=6,
            )
        bh.add_bolted_flange(f"PodBlueCap_{k}", 0.060, 0.012, (px, py, pz + 0.114), m_blue_cap, m_dark, bolts=6)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(ice_lo_bsdf, ("Emission Strength",), 1.55 + 1.1 * wa)
        iso.set_input(ice_hi_bsdf, ("Emission Strength",), 1.55 + 1.1 * wb)
        iso.set_input(red_a_bsdf, ("Emission Strength",), 1.2 + 1.4 * wa)
        iso.set_input(red_b_bsdf, ("Emission Strength",), 1.2 + 1.4 * wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_labo_surface()
