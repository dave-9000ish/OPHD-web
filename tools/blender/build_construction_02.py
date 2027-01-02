#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD construction_02 (6f loop).

Matched faithfully to data/structures/construction_02.png (underground construction site):
  - Circular excavated steel/concrete floor plate with truss bracing
  - Arched copper-brown structural rib cage / cavern bracing dome
  - Central olive-green hanging hoist/gantry pod with white lattice rail
  - 6 perimeter floodlight bollards with warm yellow-white lamps
  - Yellow & cobalt-blue equipment crates + stacked brown pipe bundles
  - 6f animation: subtle hoist pod vertical travel (+/-0.008), pulsing floodlights,
    brief interior welding arc flash (f1, f4)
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "construction_02")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def _add_arch_rib(name: str, angle: float, r: float, h: float, mat, steps: int = 12) -> None:
    ca, sa = math.cos(angle), math.sin(angle)
    pts = []
    for s in range(steps + 1):
        t = s / float(steps)
        phi = t * math.pi
        rr = math.cos(phi) * r
        zz = math.sin(phi) * h + 0.018
        pts.append((ca * rr, sa * rr, zz))
    for s in range(steps):
        bh.add_rigid_pipe_segment(f"{name}_{s}", pts[s], pts[s + 1], 0.010, mat, vertices=6)


def build_construction_02() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_pad = iso.make_metal_material("m_pad", (0.28, 0.32, 0.38), metallic=0.22, roughness=0.68, noise_scale=52.0, bump_strength=0.14, color_var=0.14)
    m_dark = iso.make_metal_material("m_dark", (0.07, 0.08, 0.10), metallic=0.52, roughness=0.48, noise_scale=48.0, bump_strength=0.12)
    m_copper = iso.make_metal_material("m_copper", (0.48, 0.22, 0.07), metallic=0.46, roughness=0.48, noise_scale=44.0, bump_strength=0.12, color_var=0.12)
    m_steel = iso.make_metal_material("m_steel", (0.58, 0.62, 0.66), metallic=0.62, roughness=0.36)
    m_olive = iso.make_metal_material("m_olive", (0.36, 0.48, 0.26), metallic=0.26, roughness=0.44, color_var=0.08)
    m_yellow = iso.make_metal_material("m_yellow", (0.76, 0.64, 0.05), metallic=0.22, roughness=0.44, color_var=0.10)
    m_blue = iso.make_metal_material("m_blue", (0.08, 0.20, 0.62), metallic=0.22, roughness=0.44, color_var=0.10)
    m_rust = iso.make_metal_material("m_rust", (0.36, 0.15, 0.05), metallic=0.42, roughness=0.56)

    m_flood, flood_bsdf = iso.make_emissive_material("m_flood", (1.0, 0.90, 0.36), strength=3.0)
    m_weld, weld_bsdf = iso.make_emissive_material("m_weld", (0.62, 0.94, 1.0), strength=0.0)

    # 1. Circular excavated steel floor plate + inner truss rails
    bh.add_cyl("FloorPad", 0.310, 0.018, (0.0, 0.0, 0.009), m_pad, vertices=36)
    bh.add_torus("FloorRim", 0.312, 0.010, (0.0, 0.0, 0.018), m_dark, major_seg=36, minor_seg=8)
    for k in (-0.11, -0.04, 0.04, 0.11):
        bh.add_rigid_pipe_segment(f"FloorTruss_{k:+.2f}", (-0.23, k, 0.026), (0.23, k, 0.026), 0.006, m_dark, vertices=6)
    for k in (-0.15, 0.0, 0.15):
        bh.add_rigid_pipe_segment(f"FloorCross_{k:+.2f}", (k, -0.18, 0.024), (k, 0.18, 0.024), 0.006, m_dark, vertices=6)

    # 2. Arched copper-brown structural rib cage / cavern bracing dome
    for ri, ang_deg in enumerate((0.0, 45.0, 90.0, 135.0)):
        _add_arch_rib(f"ArchRib_{ri}", math.radians(ang_deg), r=0.258, h=0.205, mat=m_copper, steps=14)
    bh.add_torus("ArchBelt", 0.236, 0.008, (0.0, 0.0, 0.092), m_dark, major_seg=32, minor_seg=6)
    bh.add_torus("ArchCrown", 0.120, 0.007, (0.0, 0.0, 0.198), m_steel, major_seg=24, minor_seg=6)

    # 3. Central olive-green hanging hoist pod (moves gently vertically)
    hoist_pivot = bpy.data.objects.new("HoistPivot", None)
    hoist_pivot.location = (0.0, 0.0, 0.0)
    iso.link_obj(hoist_pivot)

    def _attach(obj):
        obj.parent = hoist_pivot
        return obj

    _attach(iso.add_cube("HoistCab", scale=(0.105, 0.068, 0.072), location=(-0.03, -0.05, 0.118), rotation=(0.0, 0.0, 0.55), mat=m_olive, bevel=0.004))
    _attach(iso.add_cube("HoistTop", scale=(0.054, 0.048, 0.048), location=(-0.03, -0.05, 0.168), rotation=(0.0, 0.0, 0.55), mat=m_olive, bevel=0.003))
    _attach(bh.add_rigid_pipe_segment("HoistRail", (-0.16, -0.02, 0.140), (0.14, 0.02, 0.140), 0.006, m_steel, vertices=6))
    _attach(bh.add_cyl("HoistMast", 0.005, 0.088, (-0.03, -0.05, 0.060), m_steel, vertices=6))

    # Welding arc inside cavern cage
    bh.add_sphere("WeldArc", 0.018, (0.06, -0.02, 0.068), m_weld, segments=10, rings=8)
    weld_lt_d = bpy.data.lights.new("WeldLight", type="POINT")
    weld_lt_d.color = (0.60, 0.92, 1.0)
    weld_lt_d.energy = 0.0
    weld_lt_d.shadow_soft_size = 0.03
    weld_lt = bpy.data.objects.new("WeldLight", weld_lt_d)
    weld_lt.location = (0.06, -0.02, 0.086)
    iso.link_obj(weld_lt)

    # 4. 6 perimeter floodlight bollards
    for fi in range(6):
        ang = math.radians(fi * 60.0 + 30.0)
        fx, fy = math.cos(ang) * 0.315, math.sin(ang) * 0.315
        bh.add_cyl(f"Bollard_{fi}", 0.015, 0.130, (fx, fy, 0.065), m_steel, vertices=8)
        iso.add_cube(f"BollCap_{fi}", scale=(0.044, 0.028, 0.022), location=(fx, fy, 0.134), rotation=(0.0, 0.0, ang + math.pi * 0.5), mat=m_dark, bevel=0.003)
        iso.add_cube(f"BollLamp_{fi}", scale=(0.034, 0.012, 0.015), location=(fx * 0.96, fy * 0.96, 0.133), rotation=(0.0, 0.0, ang + math.pi * 0.5), mat=m_flood, bevel=0.002)

    # 5. Equipment crates & pipe bundles
    iso.add_cube("CrateY1", scale=(0.072, 0.072, 0.064), location=(-0.315, 0.065, 0.032), rotation=(0.0, 0.0, 0.12), mat=m_yellow, bevel=0.004)
    iso.add_cube("CrateY2", scale=(0.068, 0.068, 0.060), location=(0.285, -0.115, 0.030), rotation=(0.0, 0.0, -0.08), mat=m_yellow, bevel=0.004)
    iso.add_cube("CrateB1", scale=(0.066, 0.066, 0.058), location=(0.335, -0.185, 0.029), rotation=(0.0, 0.0, 0.06), mat=m_blue, bevel=0.004)
    iso.add_cube("FrontPad", scale=(0.15, 0.11, 0.016), location=(-0.05, -0.32, 0.008), mat=m_pad, bevel=0.002)
    for pi in range(3):
        bh.add_rigid_pipe_segment(f"PipeF_{pi}", (-0.11, -0.30 - pi * 0.018, 0.026), (-0.02, -0.34 - pi * 0.018, 0.026), 0.011, m_rust, vertices=8)
    iso.add_cube("CrateYSmall", scale=(0.046, 0.038, 0.040), location=(0.01, -0.31, 0.032), mat=m_yellow, bevel=0.003)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        hoist_pivot.location = (0.0, 0.0, 0.008 * math.sin(2.0 * math.pi * t))
        welding = i in (1, 4)
        iso.set_input(weld_bsdf, ("Emission Strength",), 7.5 if welding else 0.0)
        weld_lt_d.energy = 0.85 if welding else 0.0
        iso.set_input(flood_bsdf, ("Emission Strength",), 2.5 + 0.8 * wave)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_construction_02()
