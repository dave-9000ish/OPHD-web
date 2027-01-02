#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Storage Tanks (storage_tanks).

Matched faithfully to assets/ui/guide_structures/storage_tanks.png & hero Smelter tank finish:
  - 4 glossy blue-grey spherical pressure vessels with dark navy equatorial belts, riveted
    polar collars, and bold crimson clamping straps flanked by rivet studs
  - Orange-ochre A-frame cradles with bolted plates + concrete footing pads on an olive-steel
    perimeter pipe skid with bolted flange collars & valves
  - Bolted 4-way overhead steel transfer manifold with central pressure hub & red valve handwheels
  - Detailed front gauge stanchions with crimson dials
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "storage_tanks")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "storage_tanks.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_storage_tanks() -> None:
    m_tank = iso.make_metal_material("mat_tank_steel", (0.34, 0.41, 0.50), metallic=0.34, roughness=0.30, noise_scale=52.0, bump_strength=0.05, color_var=0.10, dust_factor=0.06)
    m_silver = iso.make_metal_material("mat_tank_silver", (0.50, 0.56, 0.64), metallic=0.66, roughness=0.28, noise_scale=52.0, bump_strength=0.05, color_var=0.08)
    m_band = iso.make_metal_material("mat_tank_navy", (0.018, 0.038, 0.145), metallic=0.40, roughness=0.38, noise_scale=48.0, bump_strength=0.05, color_var=0.08)
    m_dark = iso.make_metal_material("mat_manifold_dark", (0.055, 0.065, 0.080), metallic=0.54, roughness=0.50, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_concrete = iso.make_metal_material("mat_st_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_sage = iso.make_metal_material("mat_pipe_sage", (0.32, 0.40, 0.19), metallic=0.34, roughness=0.48, noise_scale=46.0, bump_strength=0.12, color_var=0.12)
    m_leg = iso.make_metal_material("mat_leg_ochre", (0.64, 0.28, 0.05), metallic=0.42, roughness=0.44, noise_scale=42.0, bump_strength=0.10, color_var=0.10)
    m_red = iso.make_metal_material("mat_bypass_red", (0.70, 0.035, 0.022), metallic=0.28, roughness=0.36, noise_scale=40.0, bump_strength=0.06)

    tank_coords = [(-0.205, -0.205), (-0.205, 0.205), (0.205, -0.205), (0.205, 0.205)]
    tank_r, tank_cz = 0.140, 0.182

    # 1. Olive-sage perimeter pipe skid with steel support brackets & exit pipe stubs
    for coord in (-0.37, -0.035, 0.035, 0.37):
        bh.add_cyl(f"GridPipeX_{coord:.2f}", 0.014, 0.76, (0.0, coord, 0.015), m_sage, rotation=(0.0, math.pi / 2.0, 0.0), vertices=14)
        bh.add_cyl(f"GridPipeY_{coord:.2f}", 0.014, 0.76, (coord, 0.0, 0.015), m_sage, rotation=(math.pi / 2.0, 0.0, 0.0), vertices=14)
    for idx, (ex, ey, rot_z) in enumerate((
        (0.405, -0.205, 0.0), (0.405, 0.205, 0.0),
        (-0.205, -0.405, math.pi / 2.0), (0.205, -0.405, math.pi / 2.0),
    )):
        bh.add_cyl(f"EdgePipe_{idx}", 0.020, 0.056, (ex, ey, 0.020), m_silver, rotation=(0.0, math.pi / 2.0, rot_z), vertices=16)
        bh.add_bolted_flange(
            f"EdgeFlange_{idx}", 0.026, 0.014,
            (ex + (0.022 if rot_z == 0.0 else 0.0), ey - (0.022 if rot_z != 0.0 else 0.0), 0.020),
            m_dark, m_silver, bolts=6, rotation=(0.0, math.pi / 2.0, rot_z),
        )

    # 2. Four hero blue-grey spherical pressure vessels + bolted cradles + crimson straps + valves
    for i, (tx, ty) in enumerate(tank_coords):
        bh.add_sphere(f"TankSphere_{i}", tank_r, (tx, ty, tank_cz), m_tank, segments=36, rings=22)
        bh.add_cyl(f"TankBelt_{i}", tank_r * 1.014, 0.056, (tx, ty, tank_cz - 0.008), m_band, vertices=36)
        for z_off in (-0.036, 0.020):
            iso.add_torus(f"TankTrim_{i}_{z_off:.3f}", major_radius=tank_r * 1.008, minor_radius=0.0055, location=(tx, ty, tank_cz + z_off), major_segments=36, minor_segments=8, mat=m_silver)
        iso.add_torus(f"TankCrownRing_{i}", major_radius=tank_r * 0.66, minor_radius=0.014, location=(tx, ty, tank_cz + 0.112), major_segments=32, minor_segments=10, mat=m_band)
        for b in range(10):
            bang = 2.0 * math.pi * b / 10.0
            bh.add_cyl(f"TankBolt_{i}_{b}", 0.006, 0.014, (tx + math.cos(bang) * tank_r * 0.66, ty + math.sin(bang) * tank_r * 0.66, tank_cz + 0.123), m_silver, vertices=6)
        bh.add_bolted_flange(f"TankTopBoss_{i}", 0.032, 0.026, (tx, ty, tank_cz + tank_r + 0.006), m_dark, m_silver, bolts=6)

        # Bold crimson clamping strap with flanking rivet studs
        strap_pts = [
            (tx - tank_r * 0.96, ty - 0.02, 0.022),
            (tx - tank_r * 1.07, ty - 0.02, tank_cz),
            (tx - tank_r * 0.62, ty - 0.02, tank_cz + tank_r * 0.96),
            (tx, ty - 0.01, tank_cz + tank_r + 0.018),
        ]
        iso.add_tube_curve(f"TankRedPipe_{i}", strap_pts, bevel_depth=0.0105, mat=m_red)
        for ri, rz in enumerate((tank_cz - 0.04, tank_cz + 0.02, tank_cz + 0.08)):
            rr_s = math.sqrt(max(1e-4, tank_r * tank_r - (rz - tank_cz) ** 2))
            for dy_s in (-0.016, 0.016):
                iso.add_cube(f"StrapRiv_{i}_{ri}_{1 if dy_s > 0 else 0}", scale=(0.0055, 0.0055, 0.0055), location=(tx - rr_s - 0.003, ty - 0.02 + dy_s, rz), mat=m_silver, bevel=0.0006)

        # 4 orange-ochre A-frame legs with concrete footing pads & bolted base plates
        for leg_idx in range(4):
            ang = math.radians(leg_idx * 90.0 + 45.0)
            ca, sa = math.cos(ang), math.sin(ang)
            bx_l, by_l = tx + ca * 0.155, ty + sa * 0.155
            bh.add_rigid_pipe_segment(f"TankLeg_{i}_{leg_idx}", (bx_l, by_l, 0.014), (tx + ca * 0.115, ty + sa * 0.115, 0.128), 0.0095, m_leg, vertices=6)
            iso.add_cube(f"FootPad_{i}_{leg_idx}", scale=(0.032, 0.032, 0.010), location=(bx_l, by_l, 0.005), rotation=(0.0, 0.0, ang), mat=m_concrete, bevel=0.002)
            iso.add_cube(f"FootPlate_{i}_{leg_idx}", scale=(0.022, 0.022, 0.005), location=(bx_l, by_l, 0.012), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)
        for side_ang in (0.0, 90.0, 180.0, 270.0):
            rad = math.radians(side_ang)
            iso.add_cube(f"LegTie_{i}_{int(side_ang)}", scale=(0.012, 0.21, 0.012), location=(tx + math.cos(rad) * 0.105, ty + math.sin(rad) * 0.105, 0.068), rotation=(0.0, 0.0, rad), mat=m_leg, bevel=0.001)

        if tx > 0 or ty < 0:
            gx, gy = tx + 0.115, ty - 0.095
            for s_off in (-0.022, 0.022):
                bh.add_cyl(f"GaugePost_{i}_{s_off:.2f}", 0.008, 0.11, (gx + s_off, gy, 0.060), m_sage, vertices=10)
            iso.add_cube(f"GaugeBox_{i}", scale=(0.068, 0.036, 0.044), location=(gx, gy, 0.125), mat=m_dark, bevel=0.003)
            bh.add_cyl(f"GaugeDial_{i}", 0.011, 0.010, (gx, gy - 0.018, 0.125), m_red, rotation=(math.pi / 2.0, 0.0, 0.0), vertices=12)

    # 3. Bolted 4-way overhead steel transfer manifold + central pressure hub + red valve handwheel
    hub_z = tank_cz + tank_r + 0.068
    bh.add_cyl("CenterRiser", 0.022, hub_z, (0.0, 0.0, hub_z * 0.5), m_dark, vertices=18)
    bh.add_bolted_flange("CenterHubCap", 0.042, 0.032, (0.0, 0.0, hub_z), m_silver, m_dark, bolts=8)
    bh.add_cyl("HubStem", 0.005, 0.024, (0.0, 0.0, hub_z + 0.024), m_silver, vertices=8)
    iso.add_torus("HubWheel", major_radius=0.020, minor_radius=0.004, location=(0.0, 0.0, hub_z + 0.036), major_segments=16, minor_segments=6, mat=m_red)

    for i, (tx, ty) in enumerate(tank_coords):
        iso.add_tube_curve(f"OverheadArm_{i}", [(0.0, 0.0, hub_z - 0.006), (tx * 0.55, ty * 0.55, hub_z - 0.014), (tx, ty, tank_cz + tank_r + 0.012)], bevel_depth=0.0155, mat=m_dark, resolution=6)
        bh.add_cyl(f"ArmFlange_{i}", 0.022, 0.012, (tx * 0.55, ty * 0.55, hub_z - 0.014), m_silver, rotation=(math.pi * 0.5, 0.0, math.atan2(ty, tx)), vertices=12)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_storage_tanks()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    out_path = FRAMES_DIR / "frame_00.png"
    bpy.context.scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    if os.environ.get("OPHD_SINGLE_FRAME", "0") != "1":
        BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
        bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    print(f"Rendered {out_path}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
