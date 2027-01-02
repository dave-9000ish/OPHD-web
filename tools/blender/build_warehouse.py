#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Warehouse (warehouse).

Matched faithfully to assets/ui/guide_structures/warehouse.png:
  - Twin parallel olive-sage corrugated Quonset-arch storage bays separated by a recessed
    concrete/steel utility spine with piping & catwalk
  - Crisp raised arched rib trusses studded with hex bolt heads along both vaults
  - Neat 3x2 grids of dark recessed rooftop skylight/vent louvers per vault bay
  - Recessed SE cargo airlock bulkheads with steel wheel hubs, safety bollards, amber clearance
    lights, and a pair of small industrial cargo drums tucked neatly inside the yard
  - Ground-clipped flush colony tube arms matching build_tubes_hd.py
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "warehouse")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "warehouse.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_warehouse() -> None:
    m_olive = iso.make_metal_material(
        "mat_wh_olive", (0.26, 0.35, 0.27), metallic=0.34, roughness=0.52,
        noise_scale=52.0, bump_strength=0.14, color_var=0.16, ao_factor=0.88, dust_factor=0.16,
    )
    m_olive_rib = iso.make_metal_material(
        "mat_wh_olive_rib", (0.14, 0.20, 0.15), metallic=0.44, roughness=0.50,
        noise_scale=54.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.16,
    )
    m_steel = iso.make_metal_material(
        "mat_wh_steel", (0.30, 0.36, 0.42), metallic=0.58, roughness=0.42,
        noise_scale=46.0, bump_strength=0.10, color_var=0.12, ao_factor=0.84, dust_factor=0.10,
    )
    m_dark = iso.make_metal_material(
        "mat_wh_dark", (0.055, 0.065, 0.080), metallic=0.50, roughness=0.54,
        noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18,
    )
    m_concrete = iso.make_metal_material(
        "mat_wh_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86,
        noise_scale=54.0, bump_strength=0.18, color_var=0.16, ao_factor=0.82, dust_factor=0.26,
    )
    m_pane = iso.make_metal_material(
        "mat_wh_pane", (0.035, 0.052, 0.072), metallic=0.22, roughness=0.20, noise_scale=64.0, bump_strength=0.04, color_var=0.06,
    )
    m_bronze = iso.make_metal_material(
        "mat_wh_bronze", (0.46, 0.26, 0.10), metallic=0.46, roughness=0.46, noise_scale=48.0, bump_strength=0.12, color_var=0.14,
    )
    m_orange_cap = iso.make_metal_material(
        "mat_wh_orange_cap", (0.68, 0.26, 0.04), metallic=0.34, roughness=0.42, noise_scale=44.0, bump_strength=0.08,
    )
    m_yellow = iso.make_metal_material("mat_wh_yellow", (0.80, 0.60, 0.04), metallic=0.20, roughness=0.44, dust_factor=0.06)
    m_tube_steel = iso.make_metal_material(
        "mat_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28
    )
    m_tube_dark = iso.make_metal_material(
        "mat_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30
    )
    m_lamp = bh.make_emissive("mat_wh_lamp", (1.0, 0.86, 0.56), strength=1.8)
    m_win = bh.make_emissive("mat_window_yellow", (1.0, 0.74, 0.18), strength=1.35)
    m_dot_cyan = bh.make_emissive("mat_dot_cyan", (0.10, 0.62, 1.0), strength=1.5)

    # 1. Ground-clipped flush colony tube arms matched to build_tubes_hd.py
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"WhArm_{d_name}", d_name, start_r=0.285 if d_name in ("E", "W") else 0.340, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, m_dot=(m_dot_cyan if d_name == "S" else None),
            add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.085,
        )

    # 2. Central recessed concrete utility spine with pipes, bolted collars & cross-corridor arch
    iso.add_cube("ValleyFloor", scale=(0.82, 0.19, 0.018), location=(0.0, 0.0, 0.009), mat=m_concrete, bevel=0.002)
    bh.add_cyl("ValleyPipe", 0.022, 0.78, (0.0, 0.0, 0.032), m_steel, rotation=(0.0, math.pi / 2.0, 0.0), vertices=16)
    for vx in (-0.28, -0.14, 0.14, 0.28):
        bh.add_bolted_flange(f"VPipeCollar_{vx:+.2f}", 0.028, 0.014, (vx, 0.0, 0.032), m_dark, m_steel, bolts=6, rotation=(0.0, math.pi / 2.0, 0.0))
    cross = bh.add_cyl("CrossTube", 0.072, 0.68, (0.0, 0.0, 0.008), m_tube_steel, rotation=(math.pi / 2.0, 0.0, 0.0), vertices=26)
    iso._clip_mesh_above_ground(cross, 0.0)

    # 3. Twin parallel corrugated Quonset-arch storage bays with bolted rib trusses & louver grids
    bay_len = 0.80
    bay_r = 0.146
    for b_idx, by in enumerate((-0.228, 0.228)):
        iso.add_cube(f"BayPlinth_{b_idx}", scale=(bay_len + 0.030, bay_r * 2.06, 0.016), location=(0.0, by, 0.008), mat=m_concrete, bevel=0.002)
        hull = bh.add_cyl(f"BayHull_{b_idx}", bay_r, bay_len, (0.0, by, 0.014), m_olive, rotation=(0.0, math.pi / 2.0, 0.0), vertices=36)
        iso._clip_mesh_above_ground(hull, 0.014)

        mid_band = bh.add_cyl(f"BayMidSteel_{b_idx}", bay_r + 0.006, 0.115, (0.0, by, 0.014), m_steel, rotation=(0.0, math.pi / 2.0, 0.0), vertices=36)
        iso._clip_mesh_above_ground(mid_band, 0.012)

        rib_xs = (-0.392, -0.290, -0.182, -0.068, 0.068, 0.182, 0.290, 0.392)
        for r_i, rx in enumerate(rib_xs):
            is_end = r_i in (0, len(rib_xs) - 1)
            rib = bh.add_cyl(
                f"BayRib_{b_idx}_{r_i}", bay_r + (0.012 if is_end else 0.009),
                0.022 if is_end else 0.014, (rx, by, 0.014),
                m_steel if is_end else m_olive_rib,
                rotation=(0.0, math.pi / 2.0, 0.0), vertices=36,
            )
            iso._clip_mesh_above_ground(rib, 0.012)
            # Raised hex bolt heads along each arch rib
            for b_ang in (-48.0, -24.0, 0.0, 24.0, 48.0):
                ar = math.radians(b_ang)
                bh.add_cyl(
                    f"RibBolt_{b_idx}_{r_i}_{int(b_ang)}", 0.0036, 0.007,
                    (rx, by + math.sin(ar) * (bay_r + 0.011), 0.014 + math.cos(ar) * (bay_r + 0.011)),
                    m_steel if not is_end else m_dark, rotation=(-ar, 0.0, 0.0), vertices=6,
                )

        # Neat recessed skylight/vent louver grids
        for seg_x in (-0.340, -0.236, -0.124, 0.124, 0.236, 0.340):
            for side_ang in (-32.0, -11.0, 11.0, 32.0):
                arad = math.radians(side_ang)
                py = by + math.sin(arad) * (bay_r + 0.003)
                pz = 0.014 + math.cos(arad) * (bay_r + 0.003)
                for sub_x in (-0.024, 0.024):
                    iso.add_cube(
                        f"RoofPane_{b_idx}_{seg_x:.2f}_{int(side_ang)}_{sub_x:.2f}",
                        scale=(0.036, 0.034, 0.008),
                        location=(seg_x + sub_x, py, pz),
                        rotation=(-arad, 0.0, 0.0), mat=m_pane, bevel=0.001,
                    )

        iso.add_cube(f"RidgeTrim_{b_idx}", scale=(bay_len - 0.02, 0.014, 0.010), location=(0.0, by, 0.014 + bay_r + 0.006), mat=m_olive_rib, bevel=0.001)
        for end_x in (-0.362, 0.362):
            iso.add_cube(f"RoofVentCap_{b_idx}_{end_x:.2f}", scale=(0.030, 0.038, 0.018), location=(end_x, by, 0.014 + bay_r + 0.010), mat=m_orange_cap, bevel=0.002)

        # Detailed recessed SE loading airlock bulkhead + wheel hub + yellow bollards + amber clearance lights
        door_x = bay_len * 0.5 + 0.002
        end_cap = bh.add_cyl(f"EndCap_{b_idx}", bay_r - 0.004, 0.016, (door_x, by, 0.014), m_steel, rotation=(0.0, math.pi / 2.0, 0.0), vertices=32)
        iso._clip_mesh_above_ground(end_cap, 0.014)
        door_frame = bh.add_cyl(f"DoorFrame_{b_idx}", 0.082, 0.016, (door_x + 0.006, by, 0.014), m_dark, rotation=(0.0, math.pi / 2.0, 0.0), vertices=24)
        iso._clip_mesh_above_ground(door_frame, 0.014)
        door_leaf = bh.add_cyl(f"DoorLeaf_{b_idx}", 0.068, 0.016, (door_x + 0.009, by, 0.014), m_bronze, rotation=(0.0, math.pi / 2.0, 0.0), vertices=24)
        iso._clip_mesh_above_ground(door_leaf, 0.014)
        iso.add_cube(f"DoorSeam_{b_idx}", scale=(0.012, 0.006, 0.072), location=(door_x + 0.014, by, 0.050), mat=m_dark, bevel=0.0005)
        iso.add_torus(f"DoorWheel_{b_idx}", major_radius=0.026, minor_radius=0.006, location=(door_x + 0.016, by, 0.052), rotation=(0.0, math.pi / 2.0, 0.0), major_segments=20, minor_segments=8, mat=m_steel)
        bh.add_cyl(f"DoorHub_{b_idx}", 0.012, 0.014, (door_x + 0.014, by, 0.052), m_dark, rotation=(0.0, math.pi / 2.0, 0.0), vertices=14)
        for l_off in (-0.064, 0.064):
            iso.add_cube(f"BayLight_{b_idx}_{l_off:.2f}", scale=(0.010, 0.022, 0.012), location=(door_x + 0.008, by + l_off, 0.096), mat=m_lamp, bevel=0.001)
            # Safety bollards flanking each bay entrance
            bh.add_cyl(f"Bollard_{b_idx}_{l_off:.2f}", 0.007, 0.032, (door_x + 0.028, by + l_off * 1.38, 0.016), m_yellow, vertices=8)

    # Small industrial cargo drums nestled cleanly in the valley apron
    bh.add_industrial_drum("WhDrum0", 0.21, -0.052, 0.020, 0.050, m_olive, m_yellow, m_dark, m_steel, z_base=0.016)
    bh.add_industrial_drum("WhDrum1", 0.255, -0.048, 0.019, 0.048, m_orange_cap, m_steel, m_dark, m_steel, z_base=0.016)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_warehouse()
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
