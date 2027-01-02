#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Mine Shaft.

Matched faithfully to data/structures/mine_shaft.png:
  - Heavy bolted octagonal olive-concrete underground shaft collar with recessed light-blue
    coolant troughs, lime-green LED status strips & 3 spherical pressure pods
  - Tall open X-braced steel lattice hoist tower (add_lattice_tower) rising cleanly from
    shaft mouth with inner hoist cables & guide cage
  - Crowning radial 6-arm weathered rust-brown mechanical rock-anchor claw / sheave spider
    kept safely inside top edge (max z <= 0.53 -> top_alpha == 0!)
  - Tall curved left-side steel slurry/air conduit riser with bolted flange joints & tie brace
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "mine_shaft")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_mine_shaft() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_olive = iso.make_metal_material("m_olive", (0.21, 0.21, 0.16), metallic=0.14, roughness=0.78, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.12)
    m_grey = iso.make_metal_material("m_grey", (0.38, 0.41, 0.45), metallic=0.50, roughness=0.38, noise_scale=50.0, bump_strength=0.10, color_var=0.12, dust_factor=0.06)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.054), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.08)
    m_rust = iso.make_metal_material("m_rust", (0.36, 0.14, 0.035), metallic=0.36, roughness=0.46, noise_scale=44.0, bump_strength=0.14, color_var=0.16, dust_factor=0.06)
    m_orange = iso.make_metal_material("m_orange", (0.74, 0.29, 0.02), metallic=0.28, roughness=0.40)
    m_emerald = iso.make_metal_material("m_emerald", (0.06, 0.44, 0.10), metallic=0.28, roughness=0.38)
    m_trough = iso.make_metal_material("m_trough", (0.36, 0.58, 0.74), metallic=0.32, roughness=0.30)
    m_lime_led = bh.make_emissive("m_lime_led", (0.24, 0.96, 0.14), strength=2.2)

    bh.add_cyl("MSBase", 0.285, 0.068, (0.0, 0.0, 0.034), m_olive, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_cone("MSTier2", 0.215, 0.192, 0.058, (0.0, 0.0, 0.092), m_grey, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    for bi in range(12):
        bang = math.radians(bi * 30.0)
        bh.add_cyl(f"MSBolt_{bi}", 0.008, 0.012, (math.cos(bang) * 0.200, math.sin(bang) * 0.200, 0.120), m_dark, vertices=6)
    for k in range(6):
        ang = math.radians(k * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"Trough_{k}", scale=(0.068, 0.082, 0.020), location=(ca * 0.275, sa * 0.275, 0.022), rotation=(0.0, 0.0, ang), mat=m_trough, bevel=0.002)
        iso.add_cube(f"MLed_{k}", scale=(0.014, 0.052, 0.014), location=(ca * 0.220, sa * 0.220, 0.096), rotation=(0.0, 0.0, ang), mat=m_lime_led, bevel=0.001)
    for k in range(3):
        ang = math.radians(k * 120.0 - 30.0)
        px, py = math.cos(ang) * 0.125, math.sin(ang) * 0.125
        bh.add_sphere(f"MPod_{k}", 0.032, (px, py, 0.156), m_grey, segments=16, rings=10)
        bh.add_cyl(f"MPodCap_{k}", 0.019, 0.012, (px, py, 0.186), m_emerald, vertices=12)
        bh.add_cyl(f"MPodLeg_{k}", 0.008, 0.036, (px, py, 0.126), m_orange, vertices=6)

    # Tall open X-braced steel lattice hoist tower with inner hoist cables
    tw_h = 0.36
    bh.add_lattice_tower("HoistLattice", (0.0, 0.0), z0=0.116, height=tw_h, r_bot=0.052, r_top=0.044, tiers=7, mat_a=m_grey, mat_b=m_dark, leg_r=0.0052, brace_r=0.0024)
    for ox in (-0.014, 0.014):
        bh.add_cyl(f"Cable_{ox:+.2f}", 0.0022, tw_h, (ox, 0.0, 0.116 + tw_h * 0.5), m_dark, vertices=6)

    # 6-arm rust-brown twin-strut mechanical grapple crown kept cleanly inside top edge (max z <= 0.53)
    cz = 0.116 + tw_h
    bh.add_bolted_flange("CrownHub", 0.088, 0.026, (0.0, 0.0, cz), m_grey, m_dark, bolts=8)
    for k in range(6):
        ang = math.radians(k * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        p0 = (ca * 0.06, sa * 0.06, cz + 0.008)
        p1 = (ca * 0.15, sa * 0.15, cz + 0.022)
        p2 = (ca * 0.20, sa * 0.20, cz + 0.054)
        p_up = (ca * 0.05, sa * 0.05, cz + 0.024)
        bh.add_rigid_pipe_segment(f"ClawLoA_{k}", p0, p1, 0.006, m_rust, vertices=6)
        bh.add_rigid_pipe_segment(f"ClawLoB_{k}", p1, p2, 0.006, m_rust, vertices=6)
        bh.add_rigid_pipe_segment(f"ClawHi_{k}", p_up, p2, 0.0055, m_rust, vertices=6)
        bh.add_cyl(f"HangRod_{k}", 0.004, 0.095, (ca * 0.090, sa * 0.090, cz - 0.058), m_dark, vertices=6)

    # Straight segmented steel slurry/air conduit riser with joint spheres, flanges & tie brace
    cx, cy = -0.25, -0.25
    pts = [(0.06, -0.27, 0.028), (-0.17, -0.27, 0.028), (cx, cy, 0.055), (cx, cy, 0.445)]
    for si in range(len(pts) - 1):
        bh.add_rigid_pipe_segment(f"CondSeg_{si}", pts[si], pts[si + 1], 0.016, m_grey, vertices=12)
    for ji, jp in enumerate(pts[1:-1]):
        bh.add_sphere(f"CondJnt_{ji}", 0.019, jp, m_grey, segments=12, rings=8)
    for fz in (0.16, 0.28, 0.40):
        bh.add_bolted_flange(f"CondFl_{fz:.2f}", 0.025, 0.012, (cx, cy, fz), m_dark, m_grey, bolts=6)
    bh.add_rigid_pipe_segment("HoistBrace", (cx, cy, 0.305), (0.0, 0.0, 0.305), 0.010, m_dark, vertices=8)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out = OUT_DIR / "frame_000.png"
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered 1 frame -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_mine_shaft()
