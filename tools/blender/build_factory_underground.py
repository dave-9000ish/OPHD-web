#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Underground Factory (factory_underground).

Matched against assets/ui/guide_structures/ug_factory.png and data/structures/factory_underground.png:
  - Stacked twin metallic steel-grey industrial torus assembly rings with dark inner core
  - Vertical olive-green structural clamp ribs encircling both torus decks + thin yellow hazard trim stripes
  - 4 copper-orange rooftop heat-exchanger/manifold pods seated symmetrically around the upper torus
  - Twin opposing West (-135 deg) & East (+45 deg) cylindrical control towers with cog-toothed burnt-orange bases,
    glowing warm-white wrap-around observation windows, cobalt brow bands, and burnt-orange domed caps
  - Pixel-flush 4-way standard tube stubs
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "factory_underground")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "factory_underground.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_underground_factory() -> None:
    m_steel = iso.make_metal_material(
        "mat_ugf_steel", (0.29, 0.35, 0.42), metallic=0.56, roughness=0.44, noise_scale=46.0, bump_strength=0.10
    )
    m_silver = iso.make_metal_material(
        "mat_ugf_silver", (0.48, 0.54, 0.60), metallic=0.62, roughness=0.36, noise_scale=52.0, bump_strength=0.06
    )
    m_dark = iso.make_metal_material(
        "mat_ugf_dark", (0.06, 0.07, 0.09), metallic=0.50, roughness=0.56, noise_scale=48.0, bump_strength=0.14
    )
    m_green = iso.make_metal_material(
        "mat_ugf_green", (0.14, 0.38, 0.05), metallic=0.34, roughness=0.44, noise_scale=42.0, bump_strength=0.10
    )
    m_orange = iso.make_metal_material(
        "mat_ugf_orange", (0.62, 0.24, 0.03), metallic=0.42, roughness=0.46, noise_scale=42.0, bump_strength=0.10
    )
    m_blue = iso.make_metal_material(
        "mat_ugf_blue", (0.05, 0.16, 0.44), metallic=0.40, roughness=0.42, noise_scale=44.0, bump_strength=0.06
    )
    m_yellow = iso.make_metal_material(
        "mat_ugf_yellow", (0.76, 0.60, 0.06), metallic=0.30, roughness=0.40, noise_scale=48.0, bump_strength=0.04
    )
    m_obs_glow, _ = iso.make_emissive_material("mat_ugf_obs", (1.0, 0.94, 0.64), strength=2.6)
    m_win_tube, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.6)

    # 1. Four pixel-flush standard tube stubs
    iso.add_standard_tube_stubs(m_steel, m_dark, m_win_tube, axes=("NW", "NE", "SW", "SE"), start_r=0.22, end_r=0.495)

    # 2. Dark central core recessed inside the double torus ring
    iso.add_cylinder("InnerCore", radius=0.165, depth=0.055, location=(0.0, 0.0, 0.028), vertices=28, mat=m_dark)

    # 3. Stacked twin industrial torus rings (lower deck z=0.064, upper deck z=0.164)
    ring_r = 0.238
    tube_r = 0.056
    for deck_i, dz in enumerate((0.064, 0.168)):
        iso.add_torus(
            f"FactoryTorus_{deck_i}",
            major_radius=ring_r,
            minor_radius=tube_r,
            location=(0.0, 0.0, dz),
            major_segments=48,
            minor_segments=18,
            mat=m_steel,
        )
        # Thin yellow hazard equator accent ring along the outer face
        iso.add_torus(
            f"HazardBand_{deck_i}",
            major_radius=ring_r + tube_r * 0.96,
            minor_radius=0.006,
            location=(0.0, 0.0, dz - 0.012),
            major_segments=48,
            minor_segments=8,
            mat=m_yellow,
        )

    # Dark recess spacer collar between lower and upper rings
    iso.add_torus(
        "RingSpacer",
        major_radius=ring_r,
        minor_radius=0.028,
        location=(0.0, 0.0, 0.116),
        major_segments=40,
        minor_segments=12,
        mat=m_dark,
    )

    # 4. Vertical olive-green structural clamp ribs encircling the twin torus rings
    # Placed in pairs along the cardinal/diagonal sectors matching guide_structures/ug_factory.png
    rib_angles = (-160, -110, -70, -52, -38, -20, 20, 70, 110, 128, 142, 160)
    for r_i, deg in enumerate(rib_angles):
        ang = math.radians(deg)
        ca, sa = math.cos(ang), math.sin(ang)
        # Outer vertical green wrap curving over upper torus & down over lower torus
        pts = [
            (ca * (ring_r - tube_r * 0.95), sa * (ring_r - tube_r * 0.95), 0.168),
            (ca * ring_r, sa * ring_r, 0.168 + tube_r + 0.006),
            (ca * (ring_r + tube_r + 0.006), sa * (ring_r + tube_r + 0.006), 0.168),
            (ca * (ring_r + tube_r + 0.004), sa * (ring_r + tube_r + 0.004), 0.064),
            (ca * (ring_r + tube_r * 0.72), sa * (ring_r + tube_r * 0.72), 0.016),
        ]
        iso.add_tube_curve(f"GreenRib_{r_i}", pts, bevel_depth=0.0115, mat=m_green, resolution=5)

    # 5. Four copper-orange & olive rooftop heat-exchanger modules along the top of the upper torus
    for m_i, deg in enumerate((-90.0, 0.0, 90.0, 180.0)):
        ang = math.radians(deg)
        ca, sa = math.cos(ang), math.sin(ang)
        mx, my = ca * ring_r, sa * ring_r
        iso.add_cube(
            f"RoofPodBase_{m_i}",
            scale=(0.054, 0.138, 0.022),
            location=(mx, my, 0.168 + tube_r + 0.006),
            rotation=(0.0, 0.0, ang),
            mat=m_orange,
            bevel=0.003,
        )
        # Paired dark vent grilles on top of each orange manifold pod
        tx, ty = -sa, ca
        for off in (-0.036, 0.036):
            iso.add_cube(
                f"RoofPodVent_{m_i}_{off:.2f}",
                scale=(0.034, 0.038, 0.014),
                location=(mx + tx * off, my + ty * off, 0.168 + tube_r + 0.018),
                rotation=(0.0, 0.0, ang),
                mat=m_dark,
                bevel=0.001,
            )

    # 6. Twin opposing West (-135 deg) & East (+45 deg) cylindrical control towers
    for side_name, ang_deg in (("West", -135.0), ("East", 45.0)):
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        tx, ty = ca * 0.325, sa * 0.325

        # Cog/gear-toothed burnt-orange cylindrical base drum
        iso.add_cylinder(f"TowerBase_{side_name}", radius=0.102, depth=0.092, location=(tx, ty, 0.046), vertices=24, mat=m_orange)
        for tooth in range(16):
            tang = math.radians(tooth * 22.5)
            iso.add_cube(
                f"TowerCog_{side_name}_{tooth}",
                scale=(0.024, 0.018, 0.088),
                location=(tx + math.cos(tang) * 0.106, ty + math.sin(tang) * 0.106, 0.045),
                rotation=(0.0, 0.0, tang),
                mat=m_orange,
                bevel=0.002,
            )

        # Brushed-silver cylindrical mid-shaft
        iso.add_cylinder(f"TowerCollar_{side_name}", radius=0.096, depth=0.022, location=(tx, ty, 0.102), vertices=28, mat=m_silver)
        iso.add_cylinder(f"TowerShaft_{side_name}", radius=0.082, depth=0.105, location=(tx, ty, 0.162), vertices=28, mat=m_silver)
        iso.add_cylinder(f"TowerNeck_{side_name}", radius=0.094, depth=0.022, location=(tx, ty, 0.212), vertices=28, mat=m_dark)

        # Glowing warm-white wrap-around observation deck + vertical dark mullions
        iso.add_cylinder(f"TowerObsGlow_{side_name}", radius=0.090, depth=0.036, location=(tx, ty, 0.238), vertices=28, mat=m_obs_glow)
        for m_idx in range(10):
            mang = math.radians(m_idx * 36.0)
            iso.add_cube(
                f"TowerMullion_{side_name}_{m_idx}",
                scale=(0.010, 0.008, 0.038),
                location=(tx + math.cos(mang) * 0.092, ty + math.sin(mang) * 0.092, 0.238),
                rotation=(0.0, 0.0, mang),
                mat=m_dark,
                bevel=0.001,
            )

        # Cobalt-blue brow band + silver upper crown + burnt-orange dome cap
        iso.add_cylinder(f"TowerBlueRim_{side_name}", radius=0.095, depth=0.016, location=(tx, ty, 0.262), vertices=28, mat=m_blue)
        iso.add_cylinder(f"TowerCrown_{side_name}", radius=0.092, depth=0.018, location=(tx, ty, 0.278), vertices=28, mat=m_silver)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=0.068, location=(tx, ty, 0.284))
        dome = bpy.context.active_object
        dome.name = f"TowerDome_{side_name}"
        dome.scale = (1.0, 1.0, 0.62)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        iso.set_smooth(dome, split_angle_deg=0.0)
        dome.data.materials.append(m_orange)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_underground_factory()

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
