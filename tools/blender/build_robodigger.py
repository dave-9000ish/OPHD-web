#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD RoboDigger (6f loop).

Matched faithfully to data/robots/robodigger.png:
  - Burnt-orange/ochre & dark charcoal 6-wheeled tunneling rover with rear antenna
  - Triple-disc/conical rotary tunnel-boring cutter head biting into a sculpted dark-earth mound
  - 6f animation: rotating cutter head (60 deg/frame), blinking amber strobe, subtle vibration
  - Also renders clean standalone vehicle icon frame to .build/blender_frames/robot_icons/robodigger.png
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "robodigger")))
ICON_OUT = REPO_ROOT / ".build" / "blender_frames" / "robot_icons" / "robodigger.png"
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6


def _build_digger_body(parent, scale: float = 1.0, offset: tuple[float, float, float] = (0.0, 0.0, 0.0)):
    m_ochre = iso.make_metal_material("m_dg_ochre", (0.68, 0.34, 0.06), metallic=0.28, roughness=0.46, color_var=0.12)
    m_char = iso.make_metal_material("m_dg_char", (0.10, 0.10, 0.12), metallic=0.48, roughness=0.52)
    m_steel = iso.make_metal_material("m_dg_steel", (0.48, 0.52, 0.56), metallic=0.68, roughness=0.32)
    m_strobe, strobe_bsdf = iso.make_emissive_material("m_dg_strobe", (1.0, 0.72, 0.08), strength=3.0)

    def _att(obj):
        obj.parent = parent
        return obj

    ox, oy, oz = offset
    _att(iso.add_cube("DgBody", scale=(0.140 * scale, 0.076 * scale, 0.060 * scale), location=(ox, oy, oz + 0.048 * scale), mat=m_ochre, bevel=0.014 * scale))
    _att(iso.add_cube("DgSpine", scale=(0.095 * scale, 0.080 * scale, 0.042 * scale), location=(ox - 0.010 * scale, oy, oz + 0.056 * scale), mat=m_char, bevel=0.008 * scale))
    _att(bh.add_sphere("DgStrobe", 0.012 * scale, (ox + 0.025 * scale, oy, oz + 0.086 * scale), m_strobe, segments=10, rings=8))

    for wx in (-0.046, 0.0, 0.046):
        for wy in (-0.044, 0.044):
            w = bh.add_cyl(f"DgW_{wx:+.2f}_{wy:+.2f}", 0.023 * scale, 0.018 * scale, (ox + wx * scale, oy + wy * scale, oz + 0.023 * scale), m_char, vertices=12)
            w.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            _att(w)
            hub = bh.add_cyl(f"DgH_{wx:+.2f}_{wy:+.2f}", 0.009 * scale, 0.022 * scale, (ox + wx * scale, oy + wy * scale, oz + 0.023 * scale), m_steel, vertices=8)
            hub.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            _att(hub)

    _att(bh.add_cyl("DgAnt", 0.004 * scale, 0.130 * scale, (ox - 0.058 * scale, oy, oz + 0.132 * scale), m_char, vertices=6))

    # Triple-disc conical tunnel-boring cutter head
    cutter_pivot = bpy.data.objects.new("CutterPivot", None)
    cutter_pivot.location = (ox + 0.095 * scale, oy, oz + 0.042 * scale)
    iso.link_obj(cutter_pivot)
    _att(cutter_pivot)

    def _catt(obj):
        obj.parent = cutter_pivot
        obj.matrix_parent_inverse = cutter_pivot.matrix_world.inverted()
        return obj

    for di, (dx, dy, dr) in enumerate((
        (0.0, -0.024, 0.036),
        (0.0, 0.024, 0.036),
        (0.030, 0.0, 0.028),
    )):
        disc = bh.add_cyl(f"Cutter_{di}", dr * scale, 0.022 * scale, (ox + (0.095 + dx) * scale, oy + dy * scale, oz + 0.042 * scale), m_steel, vertices=12)
        disc.rotation_euler = (0.0, math.pi * 0.5, 0.0)
        _catt(disc)
    return cutter_pivot, strobe_bsdf


def build_robodigger() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_earth = iso.make_metal_material("m_earth", (0.21, 0.13, 0.085), metallic=0.02, roughness=0.95, noise_scale=38.0, bump_strength=0.45, color_var=0.28)
    m_earth_dark = iso.make_metal_material("m_earth_dark", (0.095, 0.058, 0.038), metallic=0.02, roughness=0.96, noise_scale=42.0, bump_strength=0.40, color_var=0.24)

    # Rugged faceted excavation mound & spoil pile matching data/robots/robodigger.png
    mound_parts = [
        ("MoundCore", (0.16, 0.05, 0.025), (0.24, 0.19, 0.13), (0.12, -0.18, 0.45), m_earth),
        ("MoundPeak", (0.18, 0.08, 0.072), (0.14, 0.11, 0.085), (-0.15, 0.22, 1.05), m_earth),
        ("MoundRidgeA", (0.24, 0.01, 0.038), (0.13, 0.10, 0.075), (0.20, 0.15, 0.25), m_earth_dark),
        ("MoundRidgeB", (0.12, 0.12, 0.042), (0.13, 0.11, 0.078), (-0.18, 0.12, 2.1), m_earth),
        ("MoundSlopeF", (0.28, -0.05, 0.018), (0.11, 0.09, 0.046), (0.10, 0.25, 0.8), m_earth),
        ("MoundBack", (0.06, -0.06, 0.012), (0.18, 0.12, 0.038), (0.08, -0.12, 0.55), m_earth_dark),
        ("MoundTail", (-0.14, -0.05, 0.008), (0.18, 0.10, 0.030), (-0.06, 0.09, 0.35), m_earth_dark),
        ("Clod_0", (0.08, 0.06, 0.062), (0.065, 0.055, 0.045), (0.35, 0.22, 0.9), m_earth_dark),
        ("Clod_1", (0.22, 0.11, 0.048), (0.075, 0.062, 0.052), (-0.28, 0.35, 1.4), m_earth),
        ("Clod_2", (0.31, 0.04, 0.022), (0.068, 0.052, 0.038), (0.25, -0.22, 0.3), m_earth_dark),
        ("Clod_3", (0.02, -0.11, 0.016), (0.062, 0.048, 0.032), (-0.15, 0.28, 2.2), m_earth),
        ("Clod_4", (-0.22, -0.03, 0.012), (0.058, 0.046, 0.026), (0.18, -0.16, 1.1), m_earth_dark),
        ("Clod_5", (0.15, -0.07, 0.028), (0.072, 0.058, 0.044), (0.22, 0.18, 0.7), m_earth_dark),
    ]
    for mn, mloc, msc, mrot, mmat in mound_parts:
        iso.add_cube(mn, scale=msc, location=mloc, rotation=mrot, mat=mmat, bevel=0.012)

    rover_pivot = bpy.data.objects.new("RoverPivot", None)
    iso.link_obj(rover_pivot)
    cutter_pivot, strobe_bsdf = _build_digger_body(rover_pivot, scale=1.08, offset=(-0.05, -0.02, 0.015))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for i in range(NUM_FRAMES):
        rover_pivot.location = (0.003 * (1 if i % 2 == 0 else -1), 0.0, 0.002 * (1 if i % 2 == 0 else -1))
        cutter_pivot.rotation_euler = (math.radians(i * 60.0), 0.0, 0.0)
        iso.set_input(strobe_bsdf, ("Emission Strength",), 4.8 if i in (0, 1, 2) else 0.6)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)

    # Clean standalone vehicle icon (no earth mound)
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    icon_pivot = bpy.data.objects.new("IconPivot", None)
    iso.link_obj(icon_pivot)
    _build_digger_body(icon_pivot, scale=2.20, offset=(-0.03, 0.0, 0.0))
    ICON_OUT.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(ICON_OUT)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered {NUM_FRAMES} frames -> {OUT_DIR} + icon -> {ICON_OUT}", flush=True)


if __name__ == "__main__":
    build_robodigger()
