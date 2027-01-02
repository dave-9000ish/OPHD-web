#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD RoboMiner (6f loop).

Matched faithfully to data/robots/robominer.png:
  - Crimson-red & gunmetal-grey 6-wheeled core-drilling rover with rear antenna
  - Vertical dark-steel percussion drill tower & silver drill rod boring into rock collar pad
  - 6f animation: reciprocating vertical drill stroke + rotating collar + pulsing green LED
  - Also renders clean standalone vehicle icon frame to .build/blender_frames/robot_icons/robominer.png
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "robominer")))
ICON_OUT = REPO_ROOT / ".build" / "blender_frames" / "robot_icons" / "robominer.png"
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6


def _build_miner_body(parent, scale: float = 1.0, offset: tuple[float, float, float] = (0.0, 0.0, 0.0)):
    m_red = iso.make_metal_material("m_mn_red", (0.58, 0.08, 0.06), metallic=0.30, roughness=0.42, color_var=0.10)
    m_grey = iso.make_metal_material("m_mn_grey", (0.38, 0.42, 0.40), metallic=0.52, roughness=0.38)
    m_dark = iso.make_metal_material("m_mn_dark", (0.07, 0.08, 0.09), metallic=0.54, roughness=0.48)
    m_steel = iso.make_metal_material("m_mn_steel", (0.64, 0.68, 0.72), metallic=0.72, roughness=0.28)
    m_led, led_bsdf = iso.make_emissive_material("m_mn_led", (0.14, 0.96, 0.24), strength=2.8)

    def _att(obj):
        obj.parent = parent
        return obj

    ox, oy, oz = offset
    _att(iso.add_cube("MnBody", scale=(0.136 * scale, 0.076 * scale, 0.060 * scale), location=(ox, oy, oz + 0.048 * scale), mat=m_red, bevel=0.014 * scale))
    _att(iso.add_cube("MnTrim", scale=(0.140 * scale, 0.032 * scale, 0.046 * scale), location=(ox, oy, oz + 0.058 * scale), mat=m_grey, bevel=0.006 * scale))
    _att(bh.add_sphere("MnLed", 0.010 * scale, (ox + 0.045 * scale, oy - 0.025 * scale, oz + 0.078 * scale), m_led, segments=8, rings=6))

    for wx in (-0.046, 0.0, 0.046):
        for wy in (-0.044, 0.044):
            w = bh.add_cyl(f"MnW_{wx:+.2f}_{wy:+.2f}", 0.023 * scale, 0.018 * scale, (ox + wx * scale, oy + wy * scale, oz + 0.023 * scale), m_dark, vertices=12)
            w.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            _att(w)
            hub = bh.add_cyl(f"MnH_{wx:+.2f}_{wy:+.2f}", 0.009 * scale, 0.022 * scale, (ox + wx * scale, oy + wy * scale, oz + 0.023 * scale), m_steel, vertices=8)
            hub.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            _att(hub)

    _att(bh.add_cyl("MnAnt", 0.004 * scale, 0.130 * scale, (ox - 0.058 * scale, oy, oz + 0.132 * scale), m_grey, vertices=6))

    # Front percussion drill tower + reciprocating hammer
    _att(iso.add_cube("DrillArm", scale=(0.042 * scale, 0.038 * scale, 0.022 * scale), location=(ox + 0.082 * scale, oy, oz + 0.048 * scale), mat=m_grey, bevel=0.004 * scale))
    drill_pivot = bpy.data.objects.new("DrillPivot", None)
    drill_pivot.location = (ox + 0.105 * scale, oy, oz)
    iso.link_obj(drill_pivot)
    _att(drill_pivot)

    def _datt(obj):
        obj.parent = drill_pivot
        obj.matrix_parent_inverse = drill_pivot.matrix_world.inverted()
        return obj

    _datt(bh.add_cyl("DrillRod", 0.010 * scale, 0.082 * scale, (ox + 0.105 * scale, oy, oz + 0.038 * scale), m_steel, vertices=10))
    _datt(bh.add_cyl("DrillHammer", 0.025 * scale, 0.072 * scale, (ox + 0.105 * scale, oy, oz + 0.098 * scale), m_dark, vertices=12))
    _datt(bh.add_torus("DrillCollar", 0.026 * scale, 0.005 * scale, (ox + 0.105 * scale, oy, oz + 0.068 * scale), m_steel, major_seg=12, minor_seg=6))
    return drill_pivot, led_bsdf


def build_robominer() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_pad = iso.make_metal_material("m_mn_pad", (0.20, 0.14, 0.11), metallic=0.04, roughness=0.92, noise_scale=56.0, bump_strength=0.22, color_var=0.22)
    m_rim = iso.make_metal_material("m_mn_rim", (0.10, 0.065, 0.045), metallic=0.04, roughness=0.96, noise_scale=60.0, bump_strength=0.24)
    m_bolt = iso.make_metal_material("m_mn_bolt", (0.58, 0.60, 0.62), metallic=0.60, roughness=0.40)

    # Freshly cleared square rock drill pad + corner markers matching data/robots/robominer.png
    iso.add_cube("DrillPad", scale=(0.245, 0.245, 0.012), location=(0.06, -0.02, 0.006), mat=m_pad, bevel=0.004)
    bh.add_torus("BoreRing", 0.055, 0.010, (0.065, -0.02, 0.014), m_rim, major_seg=18, minor_seg=6)
    for kx in (-0.105, 0.105):
        for ky in (-0.105, 0.105):
            bh.add_cyl(f"PadCorner_{kx:+.2f}_{ky:+.2f}", 0.016, 0.018, (0.06 + kx, -0.02 + ky, 0.010), m_bolt, vertices=6)

    rover_pivot = bpy.data.objects.new("RoverPivot", None)
    iso.link_obj(rover_pivot)
    drill_pivot, led_bsdf = _build_miner_body(rover_pivot, scale=1.08, offset=(-0.055, -0.02, 0.010))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for i in range(NUM_FRAMES):
        t = i / float(NUM_FRAMES)
        stroke = -0.014 * (0.5 + 0.5 * math.sin(2.0 * math.pi * t))
        drill_pivot.location = (0.058, -0.02, 0.010 + stroke)
        drill_pivot.rotation_euler = (0.0, 0.0, math.radians(i * 60.0))
        iso.set_input(led_bsdf, ("Emission Strength",), 4.2 if i in (0, 2, 4) else 1.1)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)

    # Clean standalone vehicle icon (no ground pad)
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    icon_pivot = bpy.data.objects.new("IconPivot", None)
    iso.link_obj(icon_pivot)
    _build_miner_body(icon_pivot, scale=2.20, offset=(-0.04, 0.0, 0.0))
    ICON_OUT.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(ICON_OUT)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered {NUM_FRAMES} frames -> {OUT_DIR} + icon -> {ICON_OUT}", flush=True)


if __name__ == "__main__":
    build_robominer()
