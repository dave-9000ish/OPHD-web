#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Air Shaft (Underground).

Matched faithfully to assets/ui/guide_structures/air_shaft.png (now linked as guide_ref!):
  - 4 corrugated underground bellows arms (add_flush_ug_tube_arm)
  - Ribbed black/white flared collar supporting tall cylindrical main ventilation shaft with
    bold crimson conduit stripe, bolted collar rings & golden-yellow circular exhaust turbine
  - Left tall dark-steel scrubber cylinder with emerald-green band rings, curved copper
    bypass pipes, blue base status LEDs & grated access bridge
  - Right tall open orange-rust X-braced lattice elevator/service tower (add_lattice_tower)
    with internal hoist cables, kept safely inside frame (max z <= 0.52 -> top_alpha == 0!)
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "air_shaft_ug")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_air_shaft_ug() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_ug_dark = iso.make_metal_material("m_ug_dark", (0.048, 0.052, 0.062), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.04)
    m_ug_silver = iso.make_metal_material("m_ug_silver", (0.44, 0.47, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.02)
    m_white = iso.make_metal_material("m_white", (0.70, 0.72, 0.70), metallic=0.20, roughness=0.42, noise_scale=48.0, bump_strength=0.09, color_var=0.10, dust_factor=0.02)
    m_grey = iso.make_metal_material("m_grey", (0.28, 0.32, 0.36), metallic=0.46, roughness=0.40, noise_scale=48.0, bump_strength=0.11, color_var=0.12, dust_factor=0.04)
    m_dark = iso.make_metal_material("m_dark", (0.042, 0.044, 0.050), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.06)
    m_crimson = iso.make_metal_material("m_crimson", (0.68, 0.022, 0.012), metallic=0.24, roughness=0.38)
    m_orange = iso.make_metal_material("m_orange", (0.74, 0.28, 0.022), metallic=0.30, roughness=0.40, color_var=0.10)
    m_green = iso.make_metal_material("m_green", (0.08, 0.48, 0.10), metallic=0.26, roughness=0.38)
    m_blue = iso.make_metal_material("m_blue", (0.06, 0.30, 0.82), metallic=0.28, roughness=0.36)
    m_pad = iso.make_metal_material("m_pad", (0.34, 0.40, 0.32), metallic=0.08, roughness=0.78, noise_scale=54.0, bump_strength=0.16)
    m_yellow, yellow_bsdf = iso.make_emissive_material("m_yellow", (1.0, 0.84, 0.10), strength=1.8)
    m_blue_dots = [
        iso.make_emissive_material(f"m_blue_dot_{gi}", (0.20, 0.66, 1.0), strength=2.2)
        for gi in range(3)
    ]
    m_lift_lamp = bh.make_emissive("m_lift_lamp", (1.0, 0.86, 0.30), strength=2.4)

    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(f"ASUG_{d_name}", d_name, start_r=0.18, end_r=0.495, m_ug_dark=m_ug_dark, m_ug_silver=m_ug_silver)

    # Central flared ribbed collar + tall cylindrical ventilation shaft
    bh.add_cone("CollarBase", 0.225, 0.145, 0.115, (0.0, 0.0, 0.058), m_ug_dark, vertices=28)
    for k in range(12):
        ang = math.radians(k * 30.0)
        bh.add_rigid_pipe_segment(f"CollarRib_{k}", (math.cos(ang) * 0.218, math.sin(ang) * 0.218, 0.008), (math.cos(ang) * 0.142, math.sin(ang) * 0.142, 0.112), 0.015, m_ug_silver, vertices=6)

    sh_h = 0.36
    bh.add_cyl("MainShaft", 0.115, sh_h, (0.0, 0.0, 0.112 + sh_h * 0.5), m_white, vertices=32)
    iso.add_cube(
        "ShaftSidePanel",
        scale=(0.042, 0.018, sh_h * 0.88),
        location=(-0.072, -0.088, 0.112 + sh_h * 0.48),
        rotation=(0.0, 0.0, math.atan2(-0.088, -0.072) + math.pi * 0.5),
        mat=m_dark,
        bevel=0.002,
    )
    for k in range(6):
        ang = math.radians(k * 60.0 + 15.0)
        iso.add_cube(
            f"ShaftSeam_{k}",
            scale=(0.010, 0.008, sh_h * 0.94),
            location=(math.cos(ang) * 0.116, math.sin(ang) * 0.116, 0.112 + sh_h * 0.49),
            rotation=(0.0, 0.0, ang),
            mat=m_grey,
            bevel=0.001,
        )
    for cz in (0.22, 0.34):
        bh.add_bolted_flange(f"ShaftRing_{cz:.2f}", 0.120, 0.014, (0.0, 0.0, cz), m_grey, m_dark, bolts=10)
    iso.add_cube("RedStripe", scale=(0.028, 0.026, sh_h * 0.90), location=(0.095, -0.072, 0.112 + sh_h * 0.48), rotation=(0.0, 0.0, -0.6), mat=m_crimson, bevel=0.002)
    for bz in (0.18, 0.25):
        iso.add_cube(f"RedBand_{bz:.2f}", scale=(0.032, 0.030, 0.014), location=(0.095, -0.072, bz), rotation=(0.0, 0.0, -0.6), mat=m_white, bevel=0.001)
    top_z = 0.112 + sh_h
    bh.add_torus("TopRimW", 0.112, 0.016, (0.0, 0.0, top_z), m_white, major_seg=32, minor_seg=8)
    bh.add_torus("TopRimB", 0.088, 0.014, (0.0, 0.0, top_z + 0.004), m_blue, major_seg=28, minor_seg=6)
    bh.add_cyl("TopCoreY", 0.072, 0.012, (0.0, 0.0, top_z), m_yellow, vertices=24)

    # Left tall scrubber cylinder with green band rings, copper bypass pipes & blue base LEDs
    lx, ly, lh = -0.255, -0.255, 0.43
    bh.add_bolted_flange("LeftBase", 0.078, 0.018, (lx, ly, 0.010), m_dark, m_grey, bolts=8)
    bh.add_cyl("LeftTower", 0.068, lh, (lx, ly, lh * 0.5), m_grey, vertices=24)
    for rz in (0.10, 0.21, 0.32, 0.41):
        bh.add_torus(f"LeftRing_{rz:.2f}", 0.072, 0.0085, (lx, ly, rz), m_green if rz in (0.21, 0.32) else m_dark, major_seg=24, minor_seg=6)
    bh.add_torus("LeftTopBlue", 0.062, 0.010, (lx, ly, lh + 0.002), m_blue, major_seg=24, minor_seg=6)
    for k in range(8):
        ang = math.radians(k * 45.0)
        iso.add_cube(f"LBlueDot_{k}", scale=(0.014, 0.014, 0.016), location=(lx + math.cos(ang) * 0.068, ly + math.sin(ang) * 0.068, 0.048), rotation=(0.0, 0.0, ang), mat=m_blue_dots[k % 3][0], bevel=0.001)
    bh.add_cyl("LGreenPipeA", 0.009, 0.35, (lx + 0.025, ly - 0.068, 0.22), m_green, vertices=8)
    bh.add_cyl("LGreenPipeB", 0.009, 0.24, (lx + 0.068, ly - 0.018, 0.25), m_green, vertices=8)
    bh.add_cyl("LOrangePipe", 0.009, 0.16, (lx + 0.068, ly - 0.036, 0.09), m_orange, vertices=8)
    bh.add_catwalk("LeftBridge", (lx * 0.5, ly * 0.5, 0.278), length=0.25, width=0.032, rail_sides=("S",), m_grate=m_dark, m_dark=m_dark, m_rail=m_grey, rotation_z=math.pi * 0.25)

    # Right tall open orange-rust X-braced lattice tower (max z = 0.50 -> top_alpha == 0)
    rx, ry = 0.255, 0.255
    bh.add_cyl("RightPad", 0.102, 0.018, (rx, ry, 0.009), m_pad, vertices=18)
    iso.add_cube("RightRamp", scale=(0.088, 0.052, 0.012), location=(rx + 0.072, ry - 0.072, 0.008), rotation=(0.0, 0.0, -0.78), mat=m_pad, bevel=0.002)
    m_orange_brace = iso.make_metal_material("m_orange_brace", (0.58, 0.22, 0.02), metallic=0.32, roughness=0.44, color_var=0.10)
    bh.add_lattice_tower("AirLattice", (rx, ry), z0=0.018, height=0.47, r_bot=0.078, r_top=0.056, tiers=7, mat_a=m_orange, mat_b=m_orange_brace, leg_r=0.0062, brace_r=0.0022)
    # Internal hoist cable guides + animated LiftCar cage
    for ox in (-0.016, 0.016):
        bh.add_cyl(f"HoistCable_{ox:+.2f}", 0.0024, 0.46, (rx + ox, ry, 0.25), m_ug_silver, vertices=6)
    lift_root = bpy.data.objects.new("LiftCarRoot", None)
    lift_root.location = (rx, ry, 0.18)
    iso.link_obj(lift_root)
    lc_body = iso.add_cube("LiftCarBody", scale=(0.056, 0.056, 0.050), location=(0.0, 0.0, 0.0), mat=m_dark, bevel=0.003)
    lc_top = iso.add_cube("LiftCarTop", scale=(0.062, 0.062, 0.010), location=(0.0, 0.0, 0.026), mat=m_orange, bevel=0.002)
    lc_lamp = iso.add_cube("LiftCarLamp", scale=(0.036, 0.060, 0.014), location=(0.0, 0.0, 0.004), mat=m_lift_lamp, bevel=0.001)
    for part in (lc_body, lc_top, lc_lamp):
        part.parent = lift_root

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        lift_root.location = (rx, ry, 0.23 + 0.145 * math.sin(2.0 * math.pi * t))
        iso.set_input(yellow_bsdf, ("Emission Strength",), 1.3 + 1.0 * wave)
        for gi, (_, g_bsdf) in enumerate(m_blue_dots):
            gw = 0.5 + 0.5 * math.sin(2.0 * math.pi * (t - gi / 3.0))
            iso.set_input(g_bsdf, ("Emission Strength",), 0.7 + 2.2 * gw)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_air_shaft_ug()
