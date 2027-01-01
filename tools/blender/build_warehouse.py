#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Warehouse (warehouse).

Matched against assets/ui/guide_structures/warehouse.png and data/structures/warehouse.png:
  - Twin parallel ribbed olive-slate Quonset storage tunnels separated by a deep recessed utility trough
  - Multi-pane glazed dark skylight/vent grids framed in steel along the arched roofs
  - Small burnt-orange metallic corner ridge vents at the ends (no oversized yellow blobs)
  - Arched recessed SE cargo bulkheads with warm bronze-amber airlock doors and steel wheel hubs
  - Pixel-flush 4-way tube connector stubs with glowing side viewports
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "warehouse")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "warehouse.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_warehouse() -> None:
    m_olive = iso.make_metal_material(
        "mat_wh_olive", (0.16, 0.23, 0.18), metallic=0.42, roughness=0.52, noise_scale=52.0, bump_strength=0.14
    )
    m_olive_rib = iso.make_metal_material(
        "mat_wh_olive_rib", (0.10, 0.15, 0.12), metallic=0.48, roughness=0.54, noise_scale=52.0, bump_strength=0.12
    )
    m_steel = iso.make_metal_material(
        "mat_wh_steel", (0.28, 0.34, 0.40), metallic=0.58, roughness=0.44, noise_scale=46.0, bump_strength=0.10
    )
    m_dark = iso.make_metal_material(
        "mat_wh_dark", (0.06, 0.07, 0.09), metallic=0.48, roughness=0.56, noise_scale=48.0, bump_strength=0.14
    )
    m_pane = iso.make_metal_material(
        "mat_wh_pane", (0.04, 0.06, 0.08), metallic=0.25, roughness=0.24, noise_scale=60.0, bump_strength=0.04
    )
    m_bronze = iso.make_metal_material(
        "mat_wh_bronze", (0.44, 0.24, 0.10), metallic=0.46, roughness=0.48, noise_scale=48.0, bump_strength=0.12
    )
    m_orange_cap = iso.make_metal_material(
        "mat_wh_orange_cap", (0.64, 0.24, 0.04), metallic=0.38, roughness=0.44, noise_scale=44.0, bump_strength=0.08
    )
    m_lamp, _ = iso.make_emissive_material("mat_wh_lamp", (1.0, 0.88, 0.62), strength=1.5)
    m_win, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.74, 0.18), strength=1.7)

    # 1. Four pixel-flush standard tube stubs
    iso.add_standard_tube_stubs(m_steel, m_dark, m_win, axes=("NW", "NE", "SW", "SE"), start_r=0.20, end_r=0.495)

    # 2. Recessed low dark corridor floor & central utility pipe between the twin Quonset bays
    # (Leaves the deep valley between both arches completely open just like guide_structures/warehouse.png!)
    iso.add_cube("ValleyFloor", scale=(0.82, 0.18, 0.022), location=(0.0, 0.0, 0.011), mat=m_dark, bevel=0.002)
    iso.add_cylinder(
        "ValleyPipe",
        radius=0.024,
        depth=0.78,
        location=(0.0, 0.0, 0.032),
        rotation=(0.0, math.pi / 2.0, 0.0),
        vertices=16,
        mat=m_steel,
    )
    # Low central cross-corridor arch linking NE-SW tube stubs across the valley
    cross = iso.add_cylinder(
        "CrossTube",
        radius=0.072,
        depth=0.68,
        location=(0.0, 0.0, 0.008),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        vertices=24,
        mat=m_steel,
    )
    iso._clip_mesh_above_ground(cross, 0.0)

    # 3. Twin parallel arched Quonset storage bays running along X (NW -> SE)
    bay_len = 0.82
    bay_r = 0.146
    for b_idx, by in enumerate((-0.228, 0.228)):
        # Ground concrete plinth under each bay
        iso.add_cube(
            f"BayPlinth_{b_idx}",
            scale=(bay_len + 0.025, bay_r * 2.04, 0.018),
            location=(0.0, by, 0.009),
            mat=m_dark,
            bevel=0.002,
        )

        # Main corrugated olive-slate Quonset tunnel hull
        hull = iso.add_cylinder(
            f"BayHull_{b_idx}",
            radius=bay_r,
            depth=bay_len,
            location=(0.0, by, 0.014),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=36,
            mat=m_olive,
        )
        iso._clip_mesh_above_ground(hull, 0.014)

        # Central steel cross-collar band (narrower & crisper)
        mid_band = iso.add_cylinder(
            f"BayMidSteel_{b_idx}",
            radius=bay_r + 0.006,
            depth=0.115,
            location=(0.0, by, 0.014),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=36,
            mat=m_steel,
        )
        iso._clip_mesh_above_ground(mid_band, 0.012)

        # Crisp raised structural arch ribs dividing the bay into modular panels
        rib_xs = (-0.402, -0.295, -0.185, -0.068, 0.068, 0.185, 0.295, 0.402)
        for r_i, rx in enumerate(rib_xs):
            is_end = r_i in (0, len(rib_xs) - 1)
            rib = iso.add_cylinder(
                f"BayRib_{b_idx}_{r_i}",
                radius=bay_r + (0.012 if is_end else 0.009),
                depth=0.022 if is_end else 0.014,
                location=(rx, by, 0.014),
                rotation=(0.0, math.pi / 2.0, 0.0),
                vertices=36,
                mat=m_steel if is_end else m_olive_rib,
            )
            iso._clip_mesh_above_ground(rib, 0.012)

        # Multi-pane recessed glazed roof skylight/solar louver grids (3x2 mini-panes per bay section)
        for seg_x in (-0.348, -0.240, -0.126, 0.126, 0.240, 0.348):
            # Recessed grid frame along top-right & top-left slopes of the arch
            for side_ang in (-32.0, -11.0, 11.0, 32.0):
                arad = math.radians(side_ang)
                px = seg_x
                py = by + math.sin(arad) * (bay_r + 0.003)
                pz = 0.014 + math.cos(arad) * (bay_r + 0.003)
                # Two crisp dark glazed panes per angular slot with thin olive/steel divider gap
                for sub_x in (-0.024, 0.024):
                    iso.add_cube(
                        f"RoofPane_{b_idx}_{seg_x:.2f}_{int(side_ang)}_{sub_x:.2f}",
                        scale=(0.036, 0.034, 0.008),
                        location=(px + sub_x, py, pz),
                        rotation=(-arad, 0.0, 0.0),
                        mat=m_pane,
                        bevel=0.001,
                    )

        # Longitudinal steel ridge spine trim
        iso.add_cube(
            f"RidgeTrim_{b_idx}",
            scale=(bay_len - 0.02, 0.014, 0.010),
            location=(0.0, by, 0.014 + bay_r + 0.006),
            mat=m_olive_rib,
            bevel=0.001,
        )

        # Small burnt-orange metallic corner vents tucked neatly at the very ridge ends
        for end_x in (-0.372, 0.372):
            iso.add_cube(
                f"RoofVentCap_{b_idx}_{end_x:.2f}",
                scale=(0.030, 0.038, 0.016),
                location=(end_x, by, 0.014 + bay_r + 0.010),
                mat=m_orange_cap,
                bevel=0.002,
            )

        # Detailed arched SE (+X) cargo bulkhead with recessed bronze cargo door & mechanical airlock wheel
        door_x = bay_len * 0.5 + 0.002
        end_cap = iso.add_cylinder(
            f"EndCap_{b_idx}",
            radius=bay_r - 0.004,
            depth=0.016,
            location=(door_x, by, 0.014),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=32,
            mat=m_steel,
        )
        iso._clip_mesh_above_ground(end_cap, 0.014)

        # Dark recessed doorway frame arch
        door_frame = iso.add_cylinder(
            f"DoorFrame_{b_idx}",
            radius=0.082,
            depth=0.016,
            location=(door_x + 0.006, by, 0.014),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=24,
            mat=m_dark,
        )
        iso._clip_mesh_above_ground(door_frame, 0.014)

        # Warm bronze-terracotta recessed cargo bulkhead leaves
        door_leaf = iso.add_cylinder(
            f"DoorLeaf_{b_idx}",
            radius=0.068,
            depth=0.016,
            location=(door_x + 0.009, by, 0.014),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=24,
            mat=m_bronze,
        )
        iso._clip_mesh_above_ground(door_leaf, 0.014)

        # Vertical split-door seam + circular steel airlock wheel hub
        iso.add_cube(
            f"DoorSeam_{b_idx}",
            scale=(0.012, 0.006, 0.072),
            location=(door_x + 0.014, by, 0.050),
            mat=m_dark,
            bevel=0.0005,
        )
        iso.add_torus(
            f"DoorWheel_{b_idx}",
            major_radius=0.026,
            minor_radius=0.006,
            location=(door_x + 0.016, by, 0.052),
            rotation=(0.0, math.pi / 2.0, 0.0),
            major_segments=20,
            minor_segments=8,
            mat=m_steel,
        )
        iso.add_cylinder(
            f"DoorHub_{b_idx}",
            radius=0.012,
            depth=0.014,
            location=(door_x + 0.014, by, 0.052),
            rotation=(0.0, math.pi / 2.0, 0.0),
            vertices=14,
            mat=m_dark,
        )

        # Subtle warm recessed bay flank lights above the arch
        for l_off in (-0.062, 0.062):
            iso.add_cube(
                f"BayLight_{b_idx}_{l_off:.2f}",
                scale=(0.010, 0.022, 0.012),
                location=(door_x + 0.008, by + l_off, 0.096),
                mat=m_lamp,
                bevel=0.001,
            )


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_warehouse()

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
