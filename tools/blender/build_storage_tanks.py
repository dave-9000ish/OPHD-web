#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Storage Tanks (storage_tanks).

Matched against assets/ui/guide_structures/storage_tanks.png and data/structures/storage_tanks.png:
  - 4 glossy dark gunmetal-blue spherical pressure vessels with deep midnight-navy bands & silver rim rings
  - Warm olive-ochre industrial base catwalk & copper-rust steel cradles
  - Sleek dark-charcoal overhead spider transfer manifold + bright crimson pressure-relief bypass loops
  - Exterior grey-steel connector pipe stubs and dark gauge boxes on vertical stanchions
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

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "storage_tanks")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "storage_tanks.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_storage_tanks() -> None:
    # Darker glossy steel-blue spheres matching guide_structures/storage_tanks.png
    m_tank = iso.make_metal_material(
        "mat_tank_steel", (0.20, 0.27, 0.36), metallic=0.64, roughness=0.34, noise_scale=46.0, bump_strength=0.08
    )
    m_silver = iso.make_metal_material(
        "mat_tank_silver", (0.44, 0.50, 0.58), metallic=0.68, roughness=0.30, noise_scale=52.0, bump_strength=0.05
    )
    m_band = iso.make_metal_material(
        "mat_tank_navy", (0.015, 0.036, 0.165), metallic=0.36, roughness=0.40, noise_scale=44.0, bump_strength=0.06
    )
    m_dark = iso.make_metal_material(
        "mat_manifold_dark", (0.06, 0.07, 0.09), metallic=0.52, roughness=0.50, noise_scale=48.0, bump_strength=0.14
    )
    m_sage = iso.make_metal_material(
        "mat_pipe_sage", (0.30, 0.38, 0.18), metallic=0.32, roughness=0.52, noise_scale=46.0, bump_strength=0.12
    )
    m_leg = iso.make_metal_material(
        "mat_leg_ochre", (0.58, 0.26, 0.06), metallic=0.46, roughness=0.50, noise_scale=42.0, bump_strength=0.12
    )
    m_red = iso.make_metal_material(
        "mat_bypass_red", (0.64, 0.05, 0.05), metallic=0.34, roughness=0.42, noise_scale=38.0, bump_strength=0.08
    )

    tank_coords = [(-0.205, -0.205), (-0.205, 0.205), (0.205, -0.205), (0.205, 0.205)]
    tank_r = 0.140
    tank_cz = 0.180

    # 1. Warm olive-sage industrial ground pipework & catwalk lattice (compact inside tile diamond)
    for coord in (-0.37, -0.035, 0.035, 0.37):
        iso.add_cylinder(
            f"GridPipeX_{coord:.2f}",
            radius=0.014,
            depth=0.76,
            location=(0.0, coord, 0.015),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=14,
            mat=m_sage,
        )
        iso.add_cylinder(
            f"GridPipeY_{coord:.2f}",
            radius=0.014,
            depth=0.76,
            location=(coord, 0.0, 0.015),
            rotation=(math.pi / 2.0, 0.0, 0.0),
            vertices=14,
            mat=m_sage,
        )

    # Metallic grey-steel exit pipe stubs projecting cleanly along SE and SW edges
    for idx, (ex, ey, rot_z) in enumerate((
        (0.405, -0.205, 0.0),
        (0.405, 0.205, 0.0),
        (-0.205, -0.405, math.pi / 2.0),
        (0.205, -0.405, math.pi / 2.0),
    )):
        iso.add_cylinder(
            f"EdgePipe_{idx}",
            radius=0.020,
            depth=0.056,
            location=(ex, ey, 0.020),
            rotation=(0.0, math.pi / 2.0, rot_z),
            vertices=16,
            mat=m_silver,
        )
        iso.add_cylinder(
            f"EdgeFlange_{idx}",
            radius=0.025,
            depth=0.014,
            location=(ex + (0.022 if rot_z == 0.0 else 0.0), ey - (0.022 if rot_z != 0.0 else 0.0), 0.020),
            rotation=(0.0, math.pi / 2.0, rot_z),
            vertices=16,
            mat=m_dark,
        )

    # 2. Build each of the 4 pressurized spherical storage tanks + cradles + navy belts + crimson bypass loops
    for i, (tx, ty) in enumerate(tank_coords):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=36, ring_count=22, radius=tank_r, location=(tx, ty, tank_cz))
        sph = bpy.context.active_object
        sph.name = f"TankSphere_{i}"
        iso.set_smooth(sph, split_angle_deg=0.0)
        sph.data.materials.append(m_tank)

        # Deep midnight-navy equatorial pressure belt with crisp silver retaining rings
        iso.add_cylinder(
            f"TankBelt_{i}",
            radius=tank_r * 1.014,
            depth=0.056,
            location=(tx, ty, tank_cz - 0.008),
            vertices=36,
            mat=m_band,
        )
        for z_off in (-0.036, 0.020):
            iso.add_torus(
                f"TankTrim_{i}_{z_off:.3f}",
                major_radius=tank_r * 1.008,
                minor_radius=0.0055,
                location=(tx, ty, tank_cz + z_off),
                major_segments=36,
                minor_segments=8,
                mat=m_silver,
            )

        # Upper bolted navy collar ring + silver bolt heads
        iso.add_torus(
            f"TankCrownRing_{i}",
            major_radius=tank_r * 0.66,
            minor_radius=0.014,
            location=(tx, ty, tank_cz + 0.112),
            major_segments=32,
            minor_segments=10,
            mat=m_band,
        )
        for b in range(8):
            bang = math.radians(b * 45.0)
            iso.add_cylinder(
                f"TankBolt_{i}_{b}",
                radius=0.007,
                depth=0.014,
                location=(tx + math.cos(bang) * tank_r * 0.66, ty + math.sin(bang) * tank_r * 0.66, tank_cz + 0.123),
                vertices=8,
                mat=m_silver,
            )

        # Top valve manifold boss
        iso.add_cylinder(
            f"TankTopBoss_{i}",
            radius=0.030,
            depth=0.028,
            location=(tx, ty, tank_cz + tank_r + 0.006),
            vertices=18,
            mat=m_dark,
        )

        # Crimson pressure relief bypass loop arching up one side of each tank
        iso.add_tube_curve(
            f"TankRedPipe_{i}",
            [
                (tx - tank_r * 0.96, ty - 0.02, 0.022),
                (tx - tank_r * 1.07, ty - 0.02, tank_cz),
                (tx - tank_r * 0.62, ty - 0.02, tank_cz + tank_r * 0.96),
                (tx, ty - 0.01, tank_cz + tank_r + 0.018),
            ],
            bevel_depth=0.010,
            mat=m_red,
        )

        # 4 diagonal copper-rust steel legs cradling the sphere
        for leg_idx in range(4):
            ang = math.radians(leg_idx * 90.0 + 45.0)
            ca, sa = math.cos(ang), math.sin(ang)
            iso.add_tube_curve(
                f"TankLeg_{i}_{leg_idx}",
                [
                    (tx + ca * 0.155, ty + sa * 0.155, 0.012),
                    (tx + ca * 0.115, ty + sa * 0.115, 0.126),
                ],
                bevel_depth=0.009,
                mat=m_leg,
                resolution=4,
            )
        for side_ang in (0.0, 90.0, 180.0, 270.0):
            rad = math.radians(side_ang)
            iso.add_cube(
                f"LegTie_{i}_{int(side_ang)}",
                scale=(0.012, 0.21, 0.012),
                location=(tx + math.cos(rad) * 0.105, ty + math.sin(rad) * 0.105, 0.068),
                rotation=(0.0, 0.0, rad),
                mat=m_leg,
                bevel=0.001,
            )

        # Dark gauge box + small red indicator dial on vertical stanchions (front-facing SE/SW tanks)
        if tx > 0 or ty < 0:
            gx, gy = tx + 0.115, ty - 0.095
            for s_off in (-0.022, 0.022):
                iso.add_cylinder(
                    f"GaugePost_{i}_{s_off:.2f}",
                    radius=0.008,
                    depth=0.11,
                    location=(gx + s_off, gy, 0.060),
                    vertices=10,
                    mat=m_sage,
                )
            iso.add_cube(
                f"GaugeBox_{i}",
                scale=(0.068, 0.036, 0.044),
                location=(gx, gy, 0.125),
                mat=m_dark,
                bevel=0.003,
            )
            iso.add_cylinder(
                f"GaugeDial_{i}",
                radius=0.010,
                depth=0.010,
                location=(gx, gy - 0.018, 0.125),
                rotation=(math.pi / 2.0, 0.0, 0.0),
                vertices=12,
                mat=m_red,
            )

    # 3. Central elevated 4-way dark steel overhead spider manifold connecting all 4 tank tops
    hub_z = tank_cz + tank_r + 0.068
    iso.add_cylinder("CenterRiser", radius=0.022, depth=hub_z, location=(0.0, 0.0, hub_z * 0.5), vertices=18, mat=m_dark)
    iso.add_cylinder("CenterHubCap", radius=0.036, depth=0.034, location=(0.0, 0.0, hub_z), vertices=20, mat=m_silver)

    for i, (tx, ty) in enumerate(tank_coords):
        iso.add_tube_curve(
            f"OverheadArm_{i}",
            [
                (0.0, 0.0, hub_z - 0.006),
                (tx * 0.55, ty * 0.55, hub_z - 0.014),
                (tx, ty, tank_cz + tank_r + 0.012),
            ],
            bevel_depth=0.015,
            mat=m_dark,
            resolution=6,
        )


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_storage_tanks()

    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
    out_path = FRAMES_DIR / "frame_00.png"
    bpy.context.scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    print(f"Rendered {out_path} and saved {BLEND_OUT}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
