#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD Mass Driver (8f firing).

Matched faithfully to assets/ui/guide_structures/mass_driver.png:
  - 4 ground-clipped flush colony tube arms (E/N/W/S) into heavy bolted octagonal gunmetal base
    with orange accent belt, concrete apron pads, warm-orange louvers, and arched steel coolant pipes
  - Twin ground capacitor banks on concrete pads with glowing cyan fin bars & clamped orange conduits
  - Rear-left sensor turret with concave parabolic radar dish & tiny crimson-beacon mast
  - HERO open-lattice electromagnetic railgun barrel: 10 bolted gantry rings, twin heavy rails,
    X-braced underside truss framing glowing stacked cobalt/cyan accelerator coils + real blue
    firing Cycles POINT light traveling from breech to muzzle across the 8f 'firing' oneshot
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "mass_driver")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 8
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_mass_driver() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.054), metallic=0.52, roughness=0.50, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_gunmetal = iso.make_metal_material("m_gunmetal", (0.22, 0.25, 0.28), metallic=0.48, roughness=0.42, noise_scale=46.0, bump_strength=0.11, color_var=0.14, ao_factor=0.86, dust_factor=0.10)
    m_steel = iso.make_metal_material("m_steel", (0.34, 0.37, 0.40), metallic=0.56, roughness=0.36, noise_scale=50.0, bump_strength=0.09, color_var=0.10, dust_factor=0.08)
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_orange = iso.make_metal_material("m_orange", (0.78, 0.32, 0.025), metallic=0.26, roughness=0.38, noise_scale=44.0, bump_strength=0.08, color_var=0.10)
    m_white = iso.make_metal_material("m_white", (0.70, 0.70, 0.72), metallic=0.14, roughness=0.38, dust_factor=0.02)

    m_win = bh.make_emissive("m_win", (1.0, 0.76, 0.16), strength=1.35)
    m_vent_o = bh.make_emissive("m_vent_o", (1.0, 0.24, 0.02), strength=1.9)
    m_cap_blue = bh.make_emissive("m_cap_blue", (0.18, 0.66, 1.0), strength=2.1)
    m_pivot_blue = bh.make_emissive("m_pivot_blue", (0.10, 0.50, 1.0), strength=2.2)
    m_beacon = bh.make_emissive("m_beacon", (1.0, 0.014, 0.004), strength=2.0)
    m_slug, slug_bsdf = iso.make_emissive_material("m_slug", (0.58, 0.92, 1.0), strength=0.0)
    m_muzzle, muzzle_bsdf = iso.make_emissive_material("m_muzzle", (0.68, 0.95, 1.0), strength=0.0)

    coil_mats, coil_bsdfs = [], []
    for ci in range(10):
        cm, cb = iso.make_emissive_material(f"m_coil_{ci}", (0.10, 0.52, 1.0), strength=1.95)
        coil_mats.append(cm)
        coil_bsdfs.append(cb)

    # 1. Ground-clipped flush colony tube arms
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"MDArm_{d_name}", d_name, start_r=0.225, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    # 2. Bolted octagonal turret base + orange accent belt + front vents + coolant pipes
    bh.add_cyl("TurretFoot", 0.278, 0.014, (0.0, 0.0, 0.007), m_concrete, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_cyl("TurretBase", 0.258, 0.070, (0.0, 0.0, 0.040), m_dark, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_bolted_flange("TurretTier2", 0.218, 0.040, (0.0, 0.0, 0.090), m_gunmetal, m_steel, bolts=12)
    bh.add_torus("TurretOrangeBelt", 0.240, 0.014, (0.0, 0.0, 0.074), m_orange, major_seg=24, minor_seg=6)
    for k in range(2):
        ang = math.radians(-110.0 + k * 55.0)
        iso.add_cube(f"BaseVent_{k}", scale=(0.018, 0.056, 0.026), location=(math.cos(ang) * 0.244, math.sin(ang) * 0.244, 0.038), rotation=(0.0, 0.0, ang), mat=m_vent_o, bevel=0.002)
        iso.add_cube(f"BaseVentLv_{k}", scale=(0.022, 0.058, 0.005), location=(math.cos(ang) * 0.247, math.sin(ang) * 0.247, 0.038), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.0005)
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_tube_curve(f"CoolPipe_{k}", [(ca * 0.245, sa * 0.245, 0.028), (ca * 0.220, sa * 0.220, 0.118), (ca * 0.165, sa * 0.165, 0.105)], 0.013, m_steel, resolution=5)
        bh.add_bolted_flange(f"CoolFlange_{k}", 0.020, 0.012, (ca * 0.245, sa * 0.245, 0.024), m_dark, m_steel, bolts=4)

    # 3. Twin ground capacitor banks on concrete pads + glowing cyan bars + clamped orange conduits
    for side_name, bx, by, rot_z in (("L", -0.34, -0.22, -0.35), ("R", 0.34, -0.22, 0.35)):
        iso.add_cube(f"CapPad_{side_name}", scale=(0.150, 0.112, 0.010), location=(bx, by, 0.005), rotation=(0.0, 0.0, rot_z), mat=m_concrete, bevel=0.002)
        box = iso.add_cube(f"CapBank_{side_name}", scale=(0.132, 0.095, 0.044), location=(bx, by, 0.028), rotation=(0.0, 0.0, rot_z), mat=m_dark, bevel=0.004)
        for bi in range(3):
            bar = iso.add_cube(f"CapBar_{side_name}_{bi}", scale=(0.112, 0.016, 0.012), location=(0.0, -0.024 + bi * 0.024, 0.026), mat=m_cap_blue, bevel=0.002)
            bar.parent = box
        sgn = -1.0 if side_name == "L" else 1.0
        for ci, coff in enumerate((-0.020, 0.020)):
            iso.add_tube_curve(f"CapCable_{side_name}_{ci}", [(bx - sgn * 0.055, by + coff, 0.026), (bx * 0.62, by * 0.58 + coff, 0.054), (sgn * 0.21, -0.11 + coff, 0.044)], 0.0105, m_orange, resolution=5)
            iso.add_cube(f"CapClamp_{side_name}_{ci}", scale=(0.016, 0.018, 0.022), location=(bx * 0.62, by * 0.58 + coff, 0.048), mat=m_dark, bevel=0.001)

    # 4. Rear-left sensor turret with concave parabolic radar dish & crimson-beacon mast
    sx, sy = -0.29, 0.16
    bh.add_cyl("SensShaft", 0.036, 0.150, (sx, sy, 0.075), m_gunmetal, vertices=16)
    bh.add_cyl("SensWin", 0.042, 0.022, (sx, sy, 0.156), m_win, vertices=16)
    bh.add_cone("SensCap", 0.048, 0.024, 0.024, (sx, sy, 0.178), m_dark, vertices=16)
    bh.add_parabolic_dish(
        "SensDish", radius=0.054, depth=0.020, thickness=0.007,
        location=(sx, sy, 0.212), rotation=(0.0, math.radians(52.0), math.radians(-30.0)),
        m_dish=m_white, m_rim=m_dark, m_feed=m_dark, m_tip=m_cap_blue, segs=20, rings=3,
    )
    bh.add_cyl("SensMast", 0.008, 0.125, (sx + 0.056, sy + 0.045, 0.200), m_dark, vertices=8)
    bh.add_sphere("SensBeacon", 0.014, (sx + 0.056, sy + 0.045, 0.268), m_beacon, segments=10, rings=8)

    # 5. Bolted trussed A-frame pivot yoke + hydraulic pistons + HERO open-lattice railgun barrel
    piv_z = 0.175
    for side in (-1.0, 1.0):
        px = side * 0.095
        bh.add_rigid_pipe_segment(f"YokeA_{int(side)}", (px, -0.088, 0.095), (px, 0.0, piv_z), 0.0115, m_gunmetal, vertices=6)
        bh.add_rigid_pipe_segment(f"YokeB_{int(side)}", (px, 0.088, 0.095), (px, 0.0, piv_z), 0.0115, m_gunmetal, vertices=6)
        bh.add_torus(f"PivotGlow_{int(side)}", 0.032, 0.006, (px, 0.0, piv_z), m_pivot_blue, rotation=(0.0, math.pi * 0.5, 0.0), major_seg=18, minor_seg=6)
        bh.add_rigid_pipe_segment(f"Piston_{int(side)}", (px * 0.72, 0.155, 0.092), (px * 0.72, 0.195, 0.305), 0.0088, m_steel, vertices=8)

    barrel_pivot = bpy.data.objects.new("BarrelPivot", None)
    barrel_pivot.location = (0.0, 0.0, piv_z)
    barrel_pivot.rotation_euler = (math.radians(-42.0), 0.0, 0.0)
    iso.link_obj(barrel_pivot)

    barrel_len = 0.62
    breech = iso.add_cube("Breech", scale=(0.164, 0.144, 0.180), location=(0.0, 0.0, -0.045), mat=m_gunmetal, bevel=0.008)
    breech.parent = barrel_pivot
    for side in (-1.0, 1.0):
        rail = iso.add_cube(f"Rail_{int(side)}", scale=(0.046, 0.064, barrel_len), location=(side * 0.072, 0.014, barrel_len * 0.42), mat=m_gunmetal, bevel=0.004)
        rail.parent = barrel_pivot
        truss = iso.add_cube(f"Truss_{int(side)}", scale=(0.018, 0.022, barrel_len * 0.92), location=(side * 0.068, -0.046, barrel_len * 0.40), mat=m_dark, bevel=0.002)
        truss.parent = barrel_pivot
    # 10 open-lattice gantry rings + X-struts framing glowing stacked accelerator coils
    for ci in range(10):
        cz = 0.052 + ci * 0.052
        for side in (-1.0, 1.0):
            coil = iso.add_cube(f"Coil_{ci}_{int(side)}", scale=(0.034, 0.052, 0.034), location=(side * 0.032, 0.014, cz), mat=coil_mats[ci], bevel=0.002)
            coil.parent = barrel_pivot
        tie = iso.add_cube(f"Tie_{ci}", scale=(0.166, 0.018, 0.014), location=(0.0, -0.040, cz), mat=m_gunmetal, bevel=0.001)
        tie.parent = barrel_pivot
        arch = iso.add_cube(f"GantryArch_{ci}", scale=(0.168, 0.014, 0.012), location=(0.0, 0.048, cz), mat=m_steel if ci % 2 == 0 else m_dark, bevel=0.001)
        arch.parent = barrel_pivot
        if ci < 9:
            for side in (-1.0, 1.0):
                st = bh.add_rigid_pipe_segment(f"SideX_{ci}_{int(side)}", (side * 0.072, 0.048, cz), (side * 0.072, -0.040, cz + 0.052), 0.0042, m_dark, vertices=6)
                st.parent = barrel_pivot
    muzzle_ring = iso.add_cube("MuzzleBrake", scale=(0.190, 0.092, 0.038), location=(0.0, 0.008, barrel_len * 0.90), mat=m_dark, bevel=0.004)
    muzzle_ring.parent = barrel_pivot

    slug = bh.add_sphere("PlasmaSlug", 0.028, (0.0, 0.012, 0.12), m_slug, scale=(0.8, 0.8, 1.9), segments=10, rings=8)
    slug.parent = barrel_pivot
    muzzle = bh.add_sphere("MuzzleFlare", 0.052, (0.0, 0.012, 0.57), m_muzzle, segments=12, rings=8)
    muzzle.parent = barrel_pivot

    fire_lt_d = bpy.data.lights.new("RailFireLight", type="POINT")
    fire_lt_d.color = (0.28, 0.78, 1.0)
    fire_lt_d.energy = 0.25
    fire_lt_d.shadow_soft_size = 0.05
    fire_lt = bpy.data.objects.new("RailFireLight", fire_lt_d)
    fire_lt.parent = barrel_pivot
    fire_lt.location = (0.0, 0.03, 0.30)
    iso.link_obj(fire_lt)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        if i == 0:
            for cb in coil_bsdfs:
                iso.set_input(cb, ("Emission Strength",), 1.95)
            iso.set_input(slug_bsdf, ("Emission Strength",), 0.0)
            slug.scale = (0.01, 0.01, 0.01)
            iso.set_input(muzzle_bsdf, ("Emission Strength",), 0.0)
            muzzle.scale = (0.01, 0.01, 0.01)
            fire_lt_d.energy = 0.22
        elif 1 <= i <= 6:
            prog = (i - 1) / 5.0
            slug_z = 0.08 + prog * 0.50
            slug.location = (0.0, 0.012, slug_z)
            slug.scale = (0.9, 0.9, 2.0)
            fire_lt.location = (0.0, 0.035, slug_z)
            fire_lt_d.energy = 0.65
            iso.set_input(slug_bsdf, ("Emission Strength",), 5.5)
            for ci, cb in enumerate(coil_bsdfs):
                cz = 0.052 + ci * 0.052
                boost = max(0.0, 1.0 - abs(cz - slug_z) / 0.14)
                iso.set_input(cb, ("Emission Strength",), 1.2 + 4.8 * boost)
            if i in (5, 6):
                flare_sc = 1.15 if i == 5 else 0.72
                muzzle.scale = (flare_sc, flare_sc, flare_sc)
                iso.set_input(muzzle_bsdf, ("Emission Strength",), 5.0 if i == 5 else 2.8)
            else:
                muzzle.scale = (0.01, 0.01, 0.01)
                iso.set_input(muzzle_bsdf, ("Emission Strength",), 0.0)
        else:
            for cb in coil_bsdfs:
                iso.set_input(cb, ("Emission Strength",), 0.95)
            slug.scale = (0.01, 0.01, 0.01)
            iso.set_input(slug_bsdf, ("Emission Strength",), 0.0)
            muzzle.scale = (0.01, 0.01, 0.01)
            iso.set_input(muzzle_bsdf, ("Emission Strength",), 0.0)
            fire_lt_d.energy = 0.12

        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_mass_driver()
