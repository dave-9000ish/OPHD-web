#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD RoboDozer (6f loop).

Matched faithfully to data/robots/robodozer.png:
  - 6-wheeled olive-yellow & gunmetal industrial bulldozer rover with rear whip antenna
  - Curved heavy steel serrated dozer blade facing SE
  - 3 glowing emerald-green survey marker canisters SW of the dozer
  - 3 tall rust-brown perimeter hazard light stakes with warm amber bar lamps along NE edge
  - Also renders clean standalone icon frame to .build/blender_frames/robot_icons/robodozer.png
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "robodozer")))
ICON_OUT = REPO_ROOT / ".build" / "blender_frames" / "robot_icons" / "robodozer.png"
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6


def _build_rover_body(parent, scale: float = 1.0, offset: tuple[float, float, float] = (0.0, 0.0, 0.0)):
    m_olive = iso.make_metal_material("m_rd_olive", (0.50, 0.52, 0.24), metallic=0.28, roughness=0.44, color_var=0.10)
    m_steel = iso.make_metal_material("m_rd_steel", (0.40, 0.44, 0.48), metallic=0.64, roughness=0.36, color_var=0.08)
    m_dark = iso.make_metal_material("m_rd_dark", (0.09, 0.10, 0.12), metallic=0.42, roughness=0.58)
    m_band = iso.make_metal_material("m_rd_band", (0.14, 0.30, 0.54), metallic=0.30, roughness=0.40)

    def _att(obj):
        obj.parent = parent
        return obj

    ox, oy, oz = offset
    # Main rounded armored body (aligned along X axis -> faces SE in iso)
    _att(iso.add_cube("Chassis", scale=(0.135 * scale, 0.072 * scale, 0.056 * scale), location=(ox, oy, oz + 0.044 * scale), mat=m_olive, bevel=0.012 * scale))
    _att(iso.add_cube("ChassisStripe", scale=(0.042 * scale, 0.076 * scale, 0.052 * scale), location=(ox - 0.010 * scale, oy, oz + 0.044 * scale), mat=m_band, bevel=0.004 * scale))
    _att(iso.add_cube("CabRear", scale=(0.048 * scale, 0.068 * scale, 0.036 * scale), location=(ox - 0.040 * scale, oy, oz + 0.068 * scale), mat=m_steel, bevel=0.006 * scale))

    # 6 heavy rugged wheels
    for wx in (-0.046, 0.0, 0.046):
        for wy in (-0.042, 0.042):
            w = bh.add_cyl(f"Wheel_{wx:+.2f}_{wy:+.2f}", 0.022 * scale, 0.018 * scale, (ox + wx * scale, oy + wy * scale, oz + 0.022 * scale), m_dark, vertices=12)
            w.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            _att(w)
            hub = bh.add_cyl(f"Hub_{wx:+.2f}_{wy:+.2f}", 0.009 * scale, 0.022 * scale, (ox + wx * scale, oy + wy * scale, oz + 0.022 * scale), m_steel, vertices=8)
            hub.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            _att(hub)

    # Rear whip antenna
    _att(bh.add_cyl("WhipAnt", 0.0038 * scale, 0.118 * scale, (ox - 0.056 * scale, oy, oz + 0.125 * scale), m_dark, vertices=6))

    # Push arms & curved heavy serrated dozer blade
    for wy in (-0.036, 0.036):
        _att(bh.add_rigid_pipe_segment(f"PushArm_{wy:+.2f}", (ox + 0.050 * scale, oy + wy * scale, oz + 0.028 * scale), (ox + 0.095 * scale, oy + wy * scale, oz + 0.024 * scale), 0.007 * scale, m_steel, vertices=6))
    _att(iso.add_cube("DozerBlade", scale=(0.020 * scale, 0.112 * scale, 0.064 * scale), location=(ox + 0.098 * scale, oy, oz + 0.036 * scale), rotation=(0.0, -0.28, 0.0), mat=m_steel, bevel=0.005 * scale))
    _att(iso.add_cube("BladeLip", scale=(0.024 * scale, 0.114 * scale, 0.012 * scale), location=(ox + 0.112 * scale, oy, oz + 0.008 * scale), rotation=(0.0, 0.12, 0.0), mat=m_dark, bevel=0.002 * scale))
    # Serrated teeth along front blade edge
    for ti in range(5):
        ty = (-0.044 + ti * 0.022) * scale
        _att(iso.add_cube(f"Tooth_{ti}", scale=(0.016 * scale, 0.008 * scale, 0.008 * scale), location=(ox + 0.124 * scale, oy + ty, oz + 0.006 * scale), mat=m_steel, bevel=0.001 * scale))


def build_robodozer() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_rust = iso.make_metal_material("m_rust_stake", (0.34, 0.08, 0.03), metallic=0.32, roughness=0.58)
    m_cap = iso.make_metal_material("m_cap", (0.16, 0.12, 0.10), metallic=0.45, roughness=0.52)

    can_bsdfs = []
    for ci, (cx, cy) in enumerate(((-0.18, -0.14), (-0.11, -0.20), (-0.04, -0.26))):
        m_can, bsdf = iso.make_emissive_material(f"m_can_{ci}", (0.08, 0.96, 0.14), strength=2.6)
        bh.add_cyl(f"CanBody_{ci}", 0.018, 0.036, (cx, cy, 0.020), m_can, vertices=12)
        bh.add_torus(f"CanTop_{ci}", 0.018, 0.004, (cx, cy, 0.038), m_cap, major_seg=12, minor_seg=6)
        bh.add_torus(f"CanBot_{ci}", 0.018, 0.004, (cx, cy, 0.004), m_cap, major_seg=12, minor_seg=6)
        can_bsdfs.append(bsdf)

    lamp_bsdfs = []
    for si, (sx, sy) in enumerate(((0.02, 0.25), (0.14, 0.14), (0.26, 0.03))):
        bh.add_cyl(f"Stake_{si}", 0.012, 0.165, (sx, sy, 0.082), m_rust, vertices=8)
        iso.add_cube(f"StakeHousing_{si}", scale=(0.056, 0.026, 0.028), location=(sx, sy, 0.168), rotation=(0.0, 0.0, math.pi * 0.25), mat=m_cap, bevel=0.003)
        m_lamp, bsdf = iso.make_emissive_material(f"m_lamp_{si}", (1.0, 0.86, 0.20), strength=4.2)
        iso.add_cube(f"StakeLamp_{si}", scale=(0.044, 0.018, 0.016), location=(sx - 0.006, sy - 0.006, 0.168), rotation=(0.0, 0.0, math.pi * 0.25), mat=m_lamp, bevel=0.002)
        lamp_bsdfs.append(bsdf)

    rover_pivot = bpy.data.objects.new("RoverPivot", None)
    rover_pivot.location = (0.0, 0.0, 0.0)
    iso.link_obj(rover_pivot)
    _build_rover_body(rover_pivot, scale=1.05, offset=(0.0, 0.0, 0.0))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for i in range(NUM_FRAMES):
        t = i / float(NUM_FRAMES)
        # Subtle working engine rumble
        rover_pivot.location = (0.0, 0.0, 0.003 * (1 if i % 2 == 0 else -1))
        for ci, bsdf in enumerate(can_bsdfs):
            ph = (i - ci) % 3
            iso.set_input(bsdf, ("Emission Strength",), 4.0 if ph == 0 else 1.5)
        for si, bsdf in enumerate(lamp_bsdfs):
            on = (i + si) % 2 == 0
            iso.set_input(bsdf, ("Emission Strength",), 4.2 if on else 1.2)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)

    # Render clean standalone vehicle icon (no stakes or canisters)
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    icon_pivot = bpy.data.objects.new("IconPivot", None)
    iso.link_obj(icon_pivot)
    _build_rover_body(icon_pivot, scale=2.25, offset=(-0.02, 0.0, 0.0))
    ICON_OUT.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(ICON_OUT)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered {NUM_FRAMES} frames -> {OUT_DIR} + icon -> {ICON_OUT}", flush=True)


if __name__ == "__main__":
    build_robodozer()
