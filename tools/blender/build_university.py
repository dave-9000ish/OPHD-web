#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD University.

Matched faithfully to assets/ui/guide_structures/university.png:
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - Iconic 4-lobe cloverleaf hall with vertically fluted teal-slate curtain walls,
    dark steel plinths & recessed warm study window strips
  - Clean continuous copper-trimmed parapet roof deck raised cleanly so zero inner torus
    arc overlap shows
  - Twin graceful intertwined crossed polished copper parabolic arches anchored on bolted
    bronze pedestal shoes + recessed rooftop skylights & vent grates
  - Curved dark-steel external utility pipes in cardinal recesses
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "university")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_university() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.05)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.42, 0.46, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.03)
    m_teal = iso.make_metal_material("m_teal", (0.18, 0.40, 0.42), metallic=0.28, roughness=0.42, noise_scale=48.0, bump_strength=0.12, color_var=0.12, ao_factor=0.86, dust_factor=0.04)
    m_dark = iso.make_metal_material("m_dark", (0.060, 0.066, 0.074), metallic=0.50, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.05)
    m_deck = iso.make_metal_material("m_deck", (0.14, 0.148, 0.156), metallic=0.34, roughness=0.56, noise_scale=54.0, bump_strength=0.14, color_var=0.12, dust_factor=0.05)
    m_copper = iso.make_metal_material("m_copper", (0.80, 0.34, 0.06), metallic=0.46, roughness=0.28, noise_scale=48.0, bump_strength=0.06, color_var=0.10, dust_factor=0.02)
    m_pipe = iso.make_metal_material("m_pipe", (0.26, 0.28, 0.30), metallic=0.52, roughness=0.40, noise_scale=50.0, bump_strength=0.08, dust_factor=0.05)
    m_study_a, study_a_bsdf = iso.make_emissive_material("m_study_a", (1.0, 0.84, 0.38), strength=1.45)
    m_study_b, study_b_bsdf = iso.make_emissive_material("m_study_b", (1.0, 0.84, 0.38), strength=1.45)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"UniUG_{d_name}", d_name, start_r=0.24, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    h, lobe_r, lobe_off = 0.195, 0.165, 0.145
    iso.add_cube("UniCore", scale=(0.30, 0.30, h), location=(0.0, 0.0, h * 0.5), mat=m_teal, bevel=0.008)
    iso.add_cube("UniCoreBelt", scale=(0.308, 0.308, 0.014), location=(0.0, 0.0, 0.088), mat=m_dark, bevel=0.002)
    for k in range(4):
        sx = lobe_off if k in (0, 3) else -lobe_off
        sy = lobe_off if k in (0, 1) else -lobe_off
        bh.add_cyl(f"UniLobe_{k}", lobe_r, h, (sx, sy, h * 0.5), m_teal, vertices=32)
        bh.add_cyl(f"UniLobeBase_{k}", lobe_r + 0.008, 0.020, (sx, sy, 0.010), m_dark, vertices=32)
        bh.add_cyl(f"UniLobeBelt_{k}", lobe_r + 0.006, 0.014, (sx, sy, 0.088), m_dark, vertices=32)
        # Vertical architectural wall flutes around the outer faces
        for fi in range(12):
            fa = math.radians(fi * 30.0)
            fx, fy = sx + math.cos(fa) * (lobe_r + 0.002), sy + math.sin(fa) * (lobe_r + 0.002)
            if math.hypot(fx, fy) > 0.22:
                iso.add_cube(f"Flute_{k}_{fi}", scale=(0.008, 0.009, h - 0.026), location=(fx, fy, h * 0.5), rotation=(0.0, 0.0, fa), mat=m_dark, bevel=0.001)
        bh.add_torus(f"UniParapet_{k}", lobe_r - 0.008, 0.018, (sx, sy, h + 0.012), m_copper, major_seg=32, minor_seg=8)

    # Raised roof deck cleanly masking inner torus arcs
    iso.add_cube("RoofDeck", scale=(0.295, 0.295, 0.028), location=(0.0, 0.0, h + 0.014), mat=m_deck, bevel=0.002)
    for k in range(4):
        sx = lobe_off if k in (0, 3) else -lobe_off
        sy = lobe_off if k in (0, 1) else -lobe_off
        bh.add_cyl(f"RoofDeckLobe_{k}", lobe_r - 0.018, 0.028, (sx, sy, h + 0.014), m_deck, vertices=28)
        iso.add_cube(f"QuadSkylight_{k}", scale=(0.048, 0.048, 0.008), location=(sx * 0.92, sy * 0.92, h + 0.030), mat=m_study_a if k % 2 == 0 else m_study_b, bevel=0.001)
        iso.add_cube(f"QuadFrame_{k}", scale=(0.056, 0.056, 0.006), location=(sx * 0.92, sy * 0.92, h + 0.028), mat=m_dark, bevel=0.001)

    for side in (-1.0, 1.0):
        iso.add_cube(f"RoofFrameX_{int(side)}", scale=(0.22, 0.012, 0.010), location=(0.0, side * 0.105, h + 0.030), mat=m_pipe, bevel=0.002)
        iso.add_cube(f"RoofFrameY_{int(side)}", scale=(0.012, 0.22, 0.010), location=(side * 0.105, 0.0, h + 0.030), mat=m_pipe, bevel=0.002)

    # Intertwined crossed polished copper parabolic arches on bolted bronze pedestal shoes
    for ai, (p0, p1) in enumerate((((-0.175, -0.175), (0.175, 0.175)), ((-0.175, 0.175), (0.175, -0.175)))):
        pts = [(p0[0] + (p1[0] - p0[0]) * (s / 10.0), p0[1] + (p1[1] - p0[1]) * (s / 10.0), h + 0.024 + (0.108 if ai == 0 else 0.100) * math.sin((s / 10.0) * math.pi)) for s in range(11)]
        iso.add_tube_curve(f"CopperArch_{ai}", pts, 0.026, m_copper, resolution=6)
        for ep in (p0, p1):
            iso.add_cube(f"ArchPad_{ai}_{ep[0]:.2f}", scale=(0.060, 0.060, 0.028), location=(ep[0], ep[1], h + 0.028), mat=m_copper, bevel=0.004)
            bh.add_cyl(f"ArchBolt_{ai}_{ep[0]:.2f}", 0.006, 0.010, (ep[0], ep[1], h + 0.044), m_dark, vertices=6)

    for d_idx in range(4):
        ang = math.radians(d_idx * 90.0)
        ca, sa = math.cos(ang), math.sin(ang)
        px, py = -sa, ca
        for off in (-0.088, 0.088):
            iso.add_tube_curve(
                f"ExtPipe_{d_idx}_{off:.2f}",
                [(ca * 0.14 + px * off, sa * 0.14 + py * off, 0.125), (ca * 0.21 + px * off, sa * 0.21 + py * off, 0.120), (ca * 0.21 + px * off, sa * 0.21 + py * off, 0.008)],
                0.015, m_pipe, resolution=5,
            )

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(study_a_bsdf, ("Emission Strength",), 1.0 + 0.95 * wa)
        iso.set_input(study_b_bsdf, ("Emission Strength",), 1.0 + 0.95 * wb)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_university()
