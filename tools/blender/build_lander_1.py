#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Cargo Lander (lander_1).

Matched faithfully to data/structures/lander_1.png:
  - Vertical truncated-cone Apollo-style cargo descent capsule on dark bolted lower skirt
  - 4 shock-absorbing landing legs with hydraulic pistons & angled footpads
  - 6 emerald-accented thruster nozzle pods ringed around the shoulder/base
  - Sloped silver-grey hull with royal-blue mid-belt, crimson upper band, vertical armor ribs,
    riveted seams, recessed glowing amber portholes, curved copper conduits, and bolted top
    docking/recovery ring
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "lander_1")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_lander_1() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_hull = iso.make_metal_material("m_hull", (0.58, 0.60, 0.62), metallic=0.40, roughness=0.34, noise_scale=52.0, bump_strength=0.09, color_var=0.12, ao_factor=0.84, dust_factor=0.06)
    m_dark = iso.make_metal_material("m_dark", (0.048, 0.052, 0.058), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.12)
    m_slate = iso.make_metal_material("m_slate", (0.22, 0.27, 0.33), metallic=0.46, roughness=0.42, noise_scale=48.0, bump_strength=0.11, color_var=0.12, dust_factor=0.08)
    m_blue = iso.make_metal_material("m_blue", (0.08, 0.28, 0.78), metallic=0.28, roughness=0.36, color_var=0.08)
    m_crimson = iso.make_metal_material("m_crimson", (0.70, 0.032, 0.02), metallic=0.24, roughness=0.36, color_var=0.08)
    m_green = iso.make_metal_material("m_green", (0.10, 0.54, 0.14), metallic=0.24, roughness=0.40)
    m_orange = iso.make_metal_material("m_orange", (0.76, 0.32, 0.025), metallic=0.32, roughness=0.38)
    m_win = bh.make_emissive("m_win", (1.0, 0.88, 0.28), strength=1.9)

    bh.add_bolted_flange("SkirtBase", 0.208, 0.054, (0.0, 0.0, 0.050), m_dark, m_hull, bolts=12)
    bh.add_torus("SkirtOrange", 0.209, 0.0085, (0.0, 0.0, 0.032), m_orange, major_seg=32, minor_seg=6)
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        bh.add_cyl(f"Pad_{k}", 0.044, 0.012, (ca * 0.222, sa * 0.222, 0.006), m_hull, vertices=12)
        bh.add_rigid_pipe_segment(f"Leg_{k}", (ca * 0.175, sa * 0.175, 0.056), (ca * 0.222, sa * 0.222, 0.010), 0.011, m_dark, vertices=6)
        bh.add_rigid_pipe_segment(f"Piston_{k}", (ca * 0.192, sa * 0.192, 0.095), (ca * 0.222, sa * 0.222, 0.012), 0.0055, m_hull, vertices=6)
    for k in range(6):
        ang = math.radians(k * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        bh.add_cone(f"Thruster_{k}", 0.028, 0.020, 0.068, (ca * 0.218, sa * 0.218, 0.064), m_dark, vertices=14)
        bh.add_torus(f"ThrG_{k}", 0.025, 0.0055, (ca * 0.218, sa * 0.218, 0.072), m_green, major_seg=14, minor_seg=6)

    bh.add_cone("HullCone", 0.202, 0.098, 0.255, (0.0, 0.0, 0.195), m_hull, vertices=36)
    bh.add_cone("BlueBand", 0.134, 0.120, 0.036, (0.0, 0.0, 0.254), m_blue, vertices=36)
    bh.add_cone("RedBand", 0.116, 0.100, 0.036, (0.0, 0.0, 0.292), m_crimson, vertices=36)
    bh.add_torus("HullSeam", 0.168, 0.0036, (0.0, 0.0, 0.175), m_dark, major_seg=36, minor_seg=6)

    for k in range(6):
        ang = math.radians(k * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"Rib_{k}", scale=(0.022, 0.022, 0.145), location=(ca * 0.172, sa * 0.172, 0.155), rotation=(0.0, -0.36, ang), mat=m_slate, bevel=0.003)
        iso.add_tube_curve(f"CrownPipe_{k}", [(ca * 0.138, sa * 0.138, 0.240), (ca * 0.125, sa * 0.125, 0.295), (ca * 0.095, sa * 0.095, 0.322)], 0.0055, m_orange, resolution=5)
        wa = ang + math.radians(30.0)
        wca, wsa = math.cos(wa), math.sin(wa)
        for wz, wr in ((0.120, 0.184), (0.155, 0.170)):
            iso.add_cube(f"PortFr_{k}_{wz:.2f}", scale=(0.014, 0.048, 0.022), location=(wca * wr, wsa * wr, wz), rotation=(0.0, -0.36, wa), mat=m_dark, bevel=0.001)
            iso.add_cube(f"Port_{k}_{wz:.2f}", scale=(0.016, 0.040, 0.016), location=(wca * wr, wsa * wr, wz), rotation=(0.0, -0.36, wa), mat=m_win, bevel=0.001)

    bh.add_bolted_flange("DockCollar", 0.098, 0.030, (0.0, 0.0, 0.326), m_dark, m_hull, bolts=10)
    bh.add_bolted_flange("TopHatch", 0.068, 0.016, (0.0, 0.0, 0.346), m_hull, m_dark, bolts=6)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out = OUT_DIR / "frame_000.png"
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered 1 frame -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_lander_1()
