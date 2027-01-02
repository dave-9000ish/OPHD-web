#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD Communications Tower (8f loop).

Matched faithfully to assets/ui/guide_structures/comm_tower.png:
  - 4 concave white parabolic dishes remain STATIONARY at 0/90/180/270 deg (user rule:
    subtle glint/beacon pulse ONLY, no spinning dishes!)
  - High-res slate-blue Tesla sphere with riveted equatorial seam & caged pulsing pure-crimson
    aviation beacon (G <= 0.015 so zero orange clipping!) + subtle red spill light
  - Crisp emerald-green helical coil around inner dark core with 3 vertical insulator rods
    & ceramic spacer rings
  - Bolted gallery deck, access hatch on ribbed pedestal, concrete footing ring, twin copper
    armored conduits with clamp brackets leading to a detailed telemetry console with recessed
    blue LCD rows, status LEDs, keypad & subtle blue screen light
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "communications_tower")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 8
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_communications_tower() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.054), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_charcoal = iso.make_metal_material("m_charcoal", (0.095, 0.100, 0.108), metallic=0.50, roughness=0.46, noise_scale=48.0, bump_strength=0.12, color_var=0.14, ao_factor=0.86, dust_factor=0.14)
    m_grey = iso.make_metal_material("m_grey", (0.30, 0.32, 0.34), metallic=0.50, roughness=0.40, noise_scale=50.0, bump_strength=0.10, color_var=0.12, dust_factor=0.10)
    m_white = iso.make_metal_material("m_white", (0.76, 0.76, 0.78), metallic=0.12, roughness=0.38, noise_scale=52.0, bump_strength=0.06, color_var=0.06, dust_factor=0.02)
    m_sphere = iso.make_metal_material("m_sphere", (0.34, 0.43, 0.54), metallic=0.36, roughness=0.28, noise_scale=52.0, bump_strength=0.05, color_var=0.09, dust_factor=0.02)
    m_rust = iso.make_metal_material("m_rust", (0.24, 0.062, 0.028), metallic=0.36, roughness=0.48, noise_scale=44.0, bump_strength=0.14, color_var=0.16, dust_factor=0.12)
    m_orange = iso.make_metal_material("m_orange", (0.64, 0.28, 0.042), metallic=0.52, roughness=0.36, noise_scale=44.0, bump_strength=0.08, color_var=0.12)
    m_green = iso.make_metal_material("m_green", (0.042, 0.52, 0.020), metallic=0.28, roughness=0.28, noise_scale=48.0, bump_strength=0.06, color_var=0.10, dust_factor=0.04)
    green_bsdf = next((n for n in m_green.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if green_bsdf is not None:
        iso.set_input(green_bsdf, ("Emission Color", "Emission"), (0.05, 0.76, 0.02, 1.0))
        iso.set_input(green_bsdf, ("Emission Strength",), 0.06)
    m_console = iso.make_metal_material("m_console", (0.13, 0.125, 0.082), metallic=0.38, roughness=0.56, noise_scale=46.0, bump_strength=0.12, color_var=0.14, dust_factor=0.14)
    m_ceramic = iso.make_metal_material("m_ceramic", (0.72, 0.68, 0.62), metallic=0.06, roughness=0.32, color_var=0.06)

    m_blue_a, blue_bsdf_a = iso.make_emissive_material("m_blue_a", (0.08, 0.52, 1.0), strength=1.55)
    m_blue_b, blue_bsdf_b = iso.make_emissive_material("m_blue_b", (0.08, 0.52, 1.0), strength=1.55)
    m_blue_c, blue_bsdf_c = iso.make_emissive_material("m_blue_c", (0.08, 0.52, 1.0), strength=1.55)
    blue_bsdfs = (blue_bsdf_a, blue_bsdf_b, blue_bsdf_c)
    blue_mats = (m_blue_a, m_blue_b, m_blue_c)
    # Pure crimson aviation beacon (G <= 0.015 so zero orange clipping!)
    m_beacon, beacon_bsdf = iso.make_emissive_material("m_beacon", (1.0, 0.014, 0.004), strength=1.80)

    cx, cy = -0.07, -0.03

    # 1. Concrete footing ring + beveled bolted pedestal + ribbed inner cylinder & access hatch
    bh.add_cyl("PlinthConc", 0.222, 0.014, (cx, cy, 0.007), m_concrete, vertices=36)
    bh.add_cyl("PlinthOuter", 0.205, 0.042, (cx, cy, 0.025), m_dark, vertices=32)
    bh.add_cone("PlinthBevel", 0.205, 0.178, 0.022, (cx, cy, 0.057), m_charcoal, vertices=32)
    for bi in range(12):
        ba = 2.0 * math.pi * bi / 12.0
        bh.add_cyl(f"PlinthBolt_{bi}", 0.0048, 0.008, (cx + math.cos(ba) * 0.192, cy + math.sin(ba) * 0.192, 0.048), m_grey, vertices=6)

    bh.add_cyl("InnerCyl", 0.088, 0.118, (cx, cy, 0.112), m_grey, vertices=24)
    # Recessed access hatch facing SW-SE front
    h_ang = math.radians(-42.0)
    iso.add_cube("PedHatchFrame", scale=(0.014, 0.036, 0.054), location=(cx + math.cos(h_ang) * 0.088, cy + math.sin(h_ang) * 0.088, 0.102), rotation=(0.0, 0.0, h_ang), mat=m_dark, bevel=0.002)
    iso.add_cube("PedHatchDoor", scale=(0.012, 0.026, 0.044), location=(cx + math.cos(h_ang) * 0.092, cy + math.sin(h_ang) * 0.092, 0.102), rotation=(0.0, 0.0, h_ang), mat=m_charcoal, bevel=0.002)
    for k in range(12):
        ang = math.radians(k * 30.0)
        iso.add_cube(f"CylRib_{k}", scale=(0.010, 0.008, 0.108), location=(cx + math.cos(ang) * 0.089, cy + math.sin(ang) * 0.089, 0.112), rotation=(0.0, 0.0, ang), mat=m_charcoal, bevel=0.001)
    for k in range(8):
        ang = math.radians(k * 45.0 + 22.5)
        bh.add_cyl(f"RustStrut_{k}", 0.0058, 0.125, (cx + math.cos(ang) * 0.118, cy + math.sin(ang) * 0.118, 0.116), m_rust, vertices=8)
        bh.add_cyl(f"StrutFoot_{k}", 0.011, 0.010, (cx + math.cos(ang) * 0.118, cy + math.sin(ang) * 0.118, 0.064), m_dark, vertices=6)

    # Bolted gallery deck & upper recessed drum
    bh.add_bolted_flange("GalleryRim", 0.136, 0.024, (cx, cy, 0.176), m_grey, m_dark, bolts=12)
    bh.add_cyl("GalleryCore", 0.108, 0.072, (cx, cy, 0.220), m_dark, vertices=24)
    bh.add_torus("GalleryBand", 0.110, 0.008, (cx, cy, 0.205), m_charcoal, major_seg=24, minor_seg=6)
    bh.add_bolted_flange("CoilBaseCap", 0.078, 0.030, (cx, cy, 0.264), m_grey, m_dark, bolts=8)

    # 2. STATIONARY 4-dish collar locked to 0/90/180/270 deg with yokes & coax loops
    pivot = bpy.data.objects.new("DishArrayPivot", None)
    pivot.location = (cx, cy, 0.228)
    iso.link_obj(pivot)
    for k in range(4):
        ang = math.radians(k * 90.0)
        dx, dy = math.cos(ang), math.sin(ang)
        arm = iso.add_cube(f"DishArm_{k}", scale=(0.056, 0.020, 0.020), location=(dx * 0.114, dy * 0.114, -0.010), rotation=(0.0, 0.0, ang), mat=m_rust, bevel=0.002)
        arm.parent = pivot
        yoke = bh.add_cyl(f"DishYoke_{k}", 0.014, 0.028, (dx * 0.136, dy * 0.136, 0.004), m_dark, vertices=10)
        yoke.parent = pivot
        bh.add_parabolic_dish(
            f"Dish_{k}", radius=0.074, depth=0.026, thickness=0.009,
            location=(dx * 0.146, dy * 0.146, 0.010), rotation=(0.0, math.radians(58.0), ang),
            m_dish=m_white, m_rim=m_grey, m_feed=m_dark, segs=24, rings=4, parent=pivot,
        )
        pin = bh.add_cyl(f"Dipole_{k}", 0.0045, 0.072, (dx * 0.106, dy * 0.106, 0.058), m_grey, rotation=(-dy * 0.30, dx * 0.30, 0.0), vertices=6)
        pin.parent = pivot
        tip = bh.add_sphere(f"DipoleTip_{k}", 0.0085, (dx * 0.118, dy * 0.118, 0.094), m_grey, segments=8, rings=6)
        tip.parent = pivot

    # 3. Emerald-green helical coil + inner dark core + 3 insulator rods & ceramic spacer rings
    bh.add_cyl("CorePole", 0.019, 0.25, (cx, cy, 0.395), m_dark, vertices=12)
    for k in range(3):
        ra = math.radians(k * 120.0 + 30.0)
        rx, ry = cx + math.cos(ra) * 0.044, cy + math.sin(ra) * 0.044
        bh.add_cyl(f"InsRod_{k}", 0.0035, 0.220, (rx, ry, 0.392), m_charcoal, vertices=6)
        for sz in (0.33, 0.39, 0.45):
            bh.add_cyl(f"InsRing_{k}_{sz:.2f}", 0.008, 0.010, (rx, ry, sz), m_ceramic, vertices=10)
    helix_pts = []
    turns, steps = 5.5, 56
    for s in range(steps + 1):
        u = s / float(steps)
        a = u * turns * math.pi * 2.0
        helix_pts.append((cx + math.cos(a) * 0.062, cy + math.sin(a) * 0.062, 0.285 + u * 0.215))
    iso.add_tube_curve("GreenHelix", helix_pts, 0.0088, m_green, resolution=6)

    # 4. High-res slate-blue Tesla sphere with riveted equatorial seam & caged crimson beacon
    bh.add_bolted_flange("SphereCollar", 0.040, 0.022, (cx, cy, 0.506), m_dark, m_grey, bolts=8)
    bh.add_sphere("TopSphere", 0.074, (cx, cy, 0.578), m_sphere, segments=32, rings=20)
    bh.add_torus("SphereSeam", 0.075, 0.0036, (cx, cy, 0.578), m_dark, major_seg=32, minor_seg=6)
    for bi in range(12):
        ba = 2.0 * math.pi * bi / 12.0
        bh.add_sphere(f"SphereRivet_{bi}", 0.0036, (cx + math.cos(ba) * 0.076, cy + math.sin(ba) * 0.076, 0.578), m_grey, segments=6, rings=4)
    bh.add_cyl("BeaconPed", 0.020, 0.014, (cx, cy, 0.646), m_dark, vertices=12)
    bh.add_sphere("TopBeacon", 0.017, (cx, cy, 0.658), m_beacon, segments=12, rings=8)
    beacon_light_data = bpy.data.lights.new("BeaconGlintLight", type="POINT")
    beacon_light_data.color = (1.0, 0.020, 0.005)
    beacon_light_data.energy = 0.20
    beacon_light_data.shadow_soft_size = 0.022
    beacon_light = bpy.data.objects.new("BeaconGlintLight", beacon_light_data)
    beacon_light.location = (cx, cy, 0.664)
    iso.link_obj(beacon_light)

    # 5. Telemetry ground console with concrete pad, recessed blue LCD rows, LEDs & clamped copper conduits
    bx, by = 0.24, 0.17
    iso.add_cube("ConsolePad", scale=(0.265, 0.148, 0.010), location=(bx, by, 0.005), mat=m_concrete, bevel=0.002)
    iso.add_cube("Console", scale=(0.24, 0.125, 0.056), location=(bx, by, 0.032), mat=m_console, bevel=0.005)
    iso.add_cube("LedBezel", scale=(0.198, 0.078, 0.010), location=(bx, by, 0.058), mat=m_dark, bevel=0.002)
    for r in range(2):
        for c in range(6):
            lx = bx - 0.075 + c * 0.030
            ly = by - 0.018 + r * 0.036
            iso.add_cube(f"Led_{r}_{c}", scale=(0.020, 0.022, 0.008), location=(lx, ly, 0.062), mat=blue_mats[(c + r * 2) % 3], bevel=0.001)
    # Subtle blue screen light above the console
    con_lt_d = bpy.data.lights.new("ConsoleScreenLight", type="POINT")
    con_lt_d.color = (0.10, 0.56, 1.0)
    con_lt_d.energy = 0.12
    con_lt_d.shadow_soft_size = 0.05
    con_lt = bpy.data.objects.new("ConsoleScreenLight", con_lt_d)
    con_lt.location = (bx, by, 0.095)
    iso.link_obj(con_lt)

    for off in (-0.028, 0.028):
        iso.add_tube_curve(
            f"OrangeCable_{off}",
            [(cx + 0.13, cy + off + 0.02, 0.032), (0.05, 0.06 + off, 0.056), (bx - 0.10, by + off, 0.034)],
            0.012, m_orange, resolution=6,
        )
        iso.add_cube(f"CableClamp_{off}", scale=(0.018, 0.030, 0.024), location=(0.05, 0.06 + off, 0.050), mat=m_dark, bevel=0.002)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        # User rule: dishes stay completely stationary — glint & beacon pulse ONLY!
        pivot.rotation_euler = (0.0, 0.0, 0.0)
        pulse = 0.5 + 0.5 * math.sin(t * math.pi * 2.0)
        iso.set_input(beacon_bsdf, ("Emission Strength",), 1.0 + 1.65 * pulse)
        beacon_light_data.energy = 0.08 + 0.22 * pulse
        if green_bsdf is not None:
            glint_wave = 0.5 + 0.5 * math.sin(t * math.pi * 2.0 + math.pi * 0.4)
            iso.set_input(green_bsdf, ("Emission Strength",), 0.04 + 0.12 * glint_wave)
        for p_idx, b_bsdf in enumerate(blue_bsdfs):
            shimmer = 0.5 + 0.5 * math.sin(t * math.pi * 2.0 + p_idx * (2.0 * math.pi / 3.0))
            iso.set_input(b_bsdf, ("Emission Strength",), 1.15 + 0.85 * shimmer)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_communications_tower()
