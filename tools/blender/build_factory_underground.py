#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Underground Factory (factory_underground).

Matched faithfully to assets/ui/guide_structures/ug_factory.png:
  - CRITICAL FIX: Switched from surface tubes to corrugated UNDERGROUND bellows arms
    (add_flush_ug_tube_arm) matched pixel-for-pixel to build_tubes_hd.py
  - Twin stacked armored steel-grey torus assembly rings with recessed dark core,
    riveted seam plates, yellow hazard trim, and crisp emerald-green clamping ribs
  - 4 copper-orange rooftop heat-exchanger pods with bolted vent grilles
  - Twin opposing West (-135) & East (+45) watchtower turrets on gear-tooth bronze/copper
    foundation bases with REAL shadowless Fresnel glass wraparound observation bands
    (add_glass_window_band) over warm glowing interiors + glossy copper dome caps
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "factory_underground")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "factory_underground.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_underground_factory() -> dict:
    m_steel = iso.make_metal_material("mat_ugf_steel", (0.30, 0.36, 0.44), metallic=0.54, roughness=0.44, noise_scale=46.0, bump_strength=0.11, color_var=0.15, ao_factor=0.86, dust_factor=0.16)
    m_silver = iso.make_metal_material("mat_ugf_silver", (0.50, 0.56, 0.62), metallic=0.62, roughness=0.34, noise_scale=52.0, bump_strength=0.08, color_var=0.10, ao_factor=0.84, dust_factor=0.08)
    m_ug_silver = iso.make_metal_material("mat_ug_silver", (0.44, 0.48, 0.54), metallic=0.58, roughness=0.40, noise_scale=52.0, bump_strength=0.10, color_var=0.12, dust_factor=0.14)
    m_dark = iso.make_metal_material("mat_ugf_dark", (0.055, 0.065, 0.082), metallic=0.52, roughness=0.54, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_green = iso.make_metal_material("mat_ugf_green", (0.12, 0.42, 0.06), metallic=0.34, roughness=0.40, noise_scale=44.0, bump_strength=0.10, color_var=0.12, dust_factor=0.08)
    m_orange = iso.make_metal_material("mat_ugf_orange", (0.64, 0.25, 0.03), metallic=0.48, roughness=0.36, noise_scale=44.0, bump_strength=0.10, color_var=0.14, dust_factor=0.10)
    m_blue = iso.make_metal_material("mat_ugf_blue", (0.05, 0.18, 0.48), metallic=0.40, roughness=0.40, noise_scale=44.0, bump_strength=0.06)
    m_yellow = iso.make_metal_material("mat_ugf_yellow", (0.80, 0.62, 0.05), metallic=0.26, roughness=0.40, noise_scale=48.0, bump_strength=0.05)
    m_glass = iso.make_glass_material("mat_ugf_glass", tint_rgb=(0.98, 0.94, 0.78), refl_lo=0.05, refl_hi=0.24, roughness=0.05)
    m_obs_glow = bh.make_emissive("mat_ugf_obs", (1.0, 0.90, 0.48), strength=3.2)
    m_ring_leds = [
        iso.make_emissive_material(f"mat_ugf_wave_{gi}", (1.0, 0.86, 0.34), strength=2.2)
        for gi in range(3)
    ]

    # 1. Corrugated underground bellows tube arms matching build_tubes_hd.py
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(
            f"UGFArm_{d_name}", d_name, start_r=0.245, end_r=0.495,
            m_ug_dark=m_dark, m_ug_silver=m_ug_silver, add_end_cap=True,
        )

    # 2. Recessed dark central core & concrete-ribbed inner floor
    bh.add_cyl("InnerCore", 0.165, 0.056, (0.0, 0.0, 0.028), m_dark, vertices=28)
    bh.add_bolted_flange("InnerHub", 0.072, 0.024, (0.0, 0.0, 0.062), m_steel, m_dark, bolts=8)

    # Compact rotating twin-arm overhead transfer gantry inside the central open ring court
    gantry_root = bpy.data.objects.new("GantryArmRoot", None)
    gantry_root.location = (0.0, 0.0, 0.118)
    iso.link_obj(gantry_root)
    g_beam = iso.add_cube("GantryBeam", scale=(0.285, 0.022, 0.016), location=(0.0, 0.0, 0.0), mat=m_orange, bevel=0.002)
    g_hub = bh.add_cyl("GantryHub", 0.032, 0.032, (0.0, 0.0, 0.004), m_silver, vertices=16)
    g_lamp_a = iso.add_cube("GantryLampA", scale=(0.024, 0.028, 0.012), location=(0.132, 0.0, 0.008), mat=m_ring_leds[0][0], bevel=0.001)
    g_lamp_b = iso.add_cube("GantryLampB", scale=(0.024, 0.028, 0.012), location=(-0.132, 0.0, 0.008), mat=m_ring_leds[0][0], bevel=0.001)
    for part in (g_beam, g_hub, g_lamp_a, g_lamp_b):
        part.parent = gantry_root

    # Interior assembly-line wave bays along inner ring wall (3 phase groups)
    for wi in range(12):
        wa = math.radians(wi * 30.0)
        iso.add_cube(
            f"InnerBayWin_{wi}",
            scale=(0.014, 0.036, 0.024),
            location=(math.cos(wa) * 0.184, math.sin(wa) * 0.184, 0.168),
            rotation=(0.0, 0.0, wa),
            mat=m_ring_leds[wi % 3][0],
            bevel=0.001,
        )

    # 3. Stacked twin industrial torus rings with riveted seam plates & yellow hazard trim
    ring_r, tube_r = 0.238, 0.056
    for deck_i, dz in enumerate((0.064, 0.168)):
        iso.add_torus(f"FactoryTorus_{deck_i}", major_radius=ring_r, minor_radius=tube_r, location=(0.0, 0.0, dz), major_segments=48, minor_segments=18, mat=m_steel)
        iso.add_torus(f"HazardBand_{deck_i}", major_radius=ring_r + tube_r * 0.96, minor_radius=0.006, location=(0.0, 0.0, dz - 0.012), major_segments=48, minor_segments=8, mat=m_yellow)
    iso.add_torus("RingSpacer", major_radius=ring_r, minor_radius=0.028, location=(0.0, 0.0, 0.116), major_segments=40, minor_segments=12, mat=m_dark)

    # Emerald-green clamping ribs + riveted anchor brackets
    for r_i, deg in enumerate((-160, -110, -70, -52, -38, -20, 20, 70, 110, 128, 142, 160)):
        ang = math.radians(deg)
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [
            (ca * (ring_r - tube_r * 0.95), sa * (ring_r - tube_r * 0.95), 0.168),
            (ca * ring_r, sa * ring_r, 0.168 + tube_r + 0.006),
            (ca * (ring_r + tube_r + 0.006), sa * (ring_r + tube_r + 0.006), 0.168),
            (ca * (ring_r + tube_r + 0.004), sa * (ring_r + tube_r + 0.004), 0.064),
            (ca * (ring_r + tube_r * 0.72), sa * (ring_r + tube_r * 0.72), 0.016),
        ]
        iso.add_tube_curve(f"GreenRib_{r_i}", pts, bevel_depth=0.0115, mat=m_green, resolution=5)
        # Overhead rivet clamp plate on top of ring
        iso.add_cube(f"RibClamp_{r_i}", scale=(0.032, 0.024, 0.010), location=(ca * ring_r, sa * ring_r, 0.168 + tube_r + 0.008), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)

    # 4. Copper-orange rooftop heat-exchanger pods with bolted dark vent grilles
    for m_i, deg in enumerate((-90.0, 0.0, 90.0, 180.0)):
        ang = math.radians(deg)
        ca, sa = math.cos(ang), math.sin(ang)
        mx, my = ca * ring_r, sa * ring_r
        iso.add_cube(f"RoofPodBase_{m_i}", scale=(0.056, 0.140, 0.022), location=(mx, my, 0.168 + tube_r + 0.006), rotation=(0.0, 0.0, ang), mat=m_orange, bevel=0.003)
        tx, ty = -sa, ca
        for off in (-0.038, 0.038):
            iso.add_cube(f"RoofPodVent_{m_i}_{off:.2f}", scale=(0.036, 0.038, 0.014), location=(mx + tx * off, my + ty * off, 0.168 + tube_r + 0.018), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)

    # 5. Twin opposing West & East watchtower turrets with gear-tooth copper bases,
    # shadowless Fresnel glass observation bands & glossy copper domes
    for side_name, ang_deg in (("West", -135.0), ("East", 45.0)):
        ang = math.radians(ang_deg)
        tx, ty = math.cos(ang) * 0.325, math.sin(ang) * 0.325
        bh.add_cyl(f"TowerBase_{side_name}", 0.102, 0.092, (tx, ty, 0.046), m_orange, vertices=24)
        for tooth in range(16):
            tang = math.radians(tooth * 22.5)
            iso.add_cube(f"TowerCog_{side_name}_{tooth}", scale=(0.024, 0.018, 0.088), location=(tx + math.cos(tang) * 0.106, ty + math.sin(tang) * 0.106, 0.045), rotation=(0.0, 0.0, tang), mat=m_orange, bevel=0.002)
        bh.add_cyl(f"TowerCollar_{side_name}", 0.096, 0.022, (tx, ty, 0.102), m_silver, vertices=28)
        bh.add_cyl(f"TowerShaft_{side_name}", 0.082, 0.105, (tx, ty, 0.162), m_silver, vertices=28)
        bh.add_cyl(f"TowerNeck_{side_name}", 0.094, 0.022, (tx, ty, 0.212), m_dark, vertices=28)
        bh.add_glass_window_band(
            f"TowerObs_{side_name}", (tx, ty, 0.238), radius=0.092, height=0.038,
            mullions=10, m_glass=m_glass, m_mullion=m_dark, m_interior_glow=m_obs_glow,
            light_color=(1.0, 0.86, 0.38), light_energy=0.22, core_ratio=0.78,
        )
        bh.add_cyl(f"TowerBlueRim_{side_name}", 0.096, 0.016, (tx, ty, 0.262), m_blue, vertices=28)
        bh.add_cyl(f"TowerCrown_{side_name}", 0.092, 0.018, (tx, ty, 0.278), m_silver, vertices=28)
        bh.add_sphere(f"TowerDome_{side_name}", 0.068, (tx, ty, 0.284), m_orange, scale=(1.0, 1.0, 0.62), segments=24, rings=14)
        bh.add_cyl(f"TowerFinial_{side_name}", 0.012, 0.018, (tx, ty, 0.326), m_dark, vertices=10)

    # Outer assembly status windows around lower ring for clear external readability
    for wi in range(12):
        wa = math.radians(wi * 30.0 + 15.0)
        iso.add_cube(
            f"OuterBayWin_{wi}",
            scale=(0.014, 0.028, 0.018),
            location=(math.cos(wa) * (ring_r + tube_r - 0.002), math.sin(wa) * (ring_r + tube_r - 0.002), 0.168),
            rotation=(0.0, 0.0, wa),
            mat=m_ring_leds[wi % 3][0],
            bevel=0.001,
        )

    return {
        "gantry_root": gantry_root,
        "ring_leds": m_ring_leds,
    }


def main() -> int:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    anim = build_underground_factory()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        # Symmetric twin-arm beam: 30 deg/frame -> 180 deg across 6 frames = seamless loop!
        anim["gantry_root"].rotation_euler = (0.0, 0.0, math.radians(30.0 * i))
        for gi, (_, g_bsdf) in enumerate(anim["ring_leds"]):
            gw = 0.5 + 0.5 * math.sin(2.0 * math.pi * (t - gi / 3.0))
            iso.set_input(g_bsdf, ("Emission Strength",), 0.9 + 2.4 * gw)
        out_path = FRAMES_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {FRAMES_DIR}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
