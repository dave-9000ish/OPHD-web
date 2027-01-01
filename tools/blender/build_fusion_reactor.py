#!/usr/bin/env python3
"""Calibrated 128x55 isometric Blender 4.0 build for the OutpostHD Fusion Reactor.

Uses tools/blender/iso_studio.py for exact camera elevation (arcsin(55/128)),
1x1 world-tile framing, upper-right directional sunlight, matte 90s sci-fi
shaders, and pixel-flush tube stubs matching data/structures/tubes.png.

Run headless via GemCAD `blender_studio_render` or directly:
  blender --background --python tools/blender/build_fusion_reactor.py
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
DEFAULT_FRAMES_DIR = REPO_ROOT / ".build" / "blender_frames" / "fusion_reactor"
DEFAULT_BLEND_OUT = SCRIPT_DIR / "fusion_reactor.blend"

FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(DEFAULT_FRAMES_DIR)))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(DEFAULT_BLEND_OUT)))

NUM_FRAMES = 12
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 36


def build_fusion_reactor() -> dict:
    """Build the Fusion Reactor in exact 1x1 tile world coordinates (z=0 ground)."""
    m_dark = iso.make_metal_material(
        "mat_hull_dark", (0.065, 0.076, 0.094), metallic=0.42, roughness=0.58, noise_scale=46.0, bump_strength=0.16, color_var=0.16
    )
    m_steel = iso.make_metal_material(
        "mat_steel_mid", (0.26, 0.32, 0.39), metallic=0.50, roughness=0.52, noise_scale=40.0, bump_strength=0.14, color_var=0.15
    )
    m_ring = iso.make_metal_material(
        "mat_steel_ring", (0.49, 0.55, 0.61), metallic=0.56, roughness=0.46, noise_scale=48.0, bump_strength=0.12, color_var=0.13
    )
    m_copper = iso.make_metal_material(
        "mat_copper_pipe", (0.52, 0.24, 0.055), metallic=0.54, roughness=0.50, noise_scale=42.0, bump_strength=0.12, color_var=0.14
    )

    m_cyan, bsdf_cyan = iso.make_emissive_material("mat_plasma_cyan", (0.05, 0.56, 1.0), strength=1.8)
    m_core, bsdf_core = iso.make_emissive_material("mat_plasma_core", (0.28, 0.88, 1.0), strength=2.6)
    m_vent, bsdf_vent = iso.make_emissive_material("mat_vent_orange", (1.0, 0.09, 0.02), strength=1.8)
    m_win, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.6)

    fin_bsdfs: list[bpy.types.Node] = []
    fin_mats: list[bpy.types.Material] = []
    for i in range(3):
        fm, fbsdf = iso.make_emissive_material(f"mat_radiator_fin_{i}", (0.05, 0.54, 1.0), strength=1.8)
        fin_mats.append(fm)
        fin_bsdfs.append(fbsdf)

    # 1. Four pixel-flush orthogonal tube connector stubs (-X, +Y, -Y, +X)
    iso.add_standard_tube_stubs(
        m_steel, m_dark, m_win, axes=("NW", "NE", "SW", "SE"), start_r=0.22, end_r=0.495
    )

    # 2. Central stepped armored containment dome (radius ~0.30, crown z ~0.285 -> y~77)
    iso.add_cylinder("BasePlinth", radius=0.305, depth=0.04, location=(0.0, 0.0, 0.02), vertices=40, mat=m_dark)

    # Glowing orange-red lower thermal vents recessed between plinth and dome skirt
    for i in range(8):
        ang = math.radians(i * 45.0 + 22.5)
        iso.add_cube(
            f"ThermalVent_{i}",
            scale=(0.068, 0.036, 0.024),
            location=(math.cos(ang) * 0.285, math.sin(ang) * 0.285, 0.052),
            rotation=(0.0, 0.0, ang + math.pi / 2.0),
            mat=m_vent,
            bevel=0.002,
        )

    bpy.ops.mesh.primitive_cone_add(
        vertices=40, radius1=0.295, radius2=0.22, depth=0.075, location=(0.0, 0.0, 0.088)
    )
    skirt = bpy.context.active_object
    skirt.name = "DomeSkirt"
    iso.set_smooth(skirt)
    skirt.data.materials.append(m_dark)

    # Copper accent collar ring
    iso.add_torus("CopperCollar", major_radius=0.278, minor_radius=0.012, location=(0.0, 0.0, 0.072), mat=m_copper)

    # Brushed steel mid-band ring
    bpy.ops.mesh.primitive_cone_add(
        vertices=40, radius1=0.225, radius2=0.17, depth=0.045, location=(0.0, 0.0, 0.145)
    )
    mid_ring = bpy.context.active_object
    mid_ring.name = "DomeMidSteel"
    iso.set_smooth(mid_ring)
    mid_ring.data.materials.append(m_ring)

    # Upper dark shoulder
    bpy.ops.mesh.primitive_cone_add(
        vertices=40, radius1=0.175, radius2=0.135, depth=0.032, location=(0.0, 0.0, 0.178)
    )
    shoulder = bpy.context.active_object
    shoulder.name = "DomeShoulder"
    iso.set_smooth(shoulder)
    shoulder.data.materials.append(m_dark)

    # 3. Four arched steel confinement buttresses at 45, 135, 225, 315 deg (N, E, S, W on screen)
    for i, ang_deg in enumerate((45, 135, 225, 315)):
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [
            (ca * 0.31, sa * 0.31, 0.012),
            (ca * 0.325, sa * 0.325, 0.105),
            (ca * 0.24, sa * 0.24, 0.170),
            (ca * 0.155, sa * 0.155, 0.185),
        ]
        iso.add_tube_curve(f"Buttress_{i}", pts, bevel_depth=0.024, mat=m_steel, resolution=5)
        iso.add_cube(
            f"ButtressNode_{i}",
            scale=(0.028, 0.028, 0.024),
            location=(ca * 0.258, sa * 0.258, 0.174),
            rotation=(0.0, 0.0, ang),
            mat=m_cyan,
            bevel=0.003,
        )

    # 4. Flanking radiator banks aligned to the isometric tile grid (rotation=0, bars along +Y SW-NE)
    banks = [
        ("L", -0.345, -0.345, -1.0),
        ("R", 0.345, 0.345, 1.0),
    ]
    for side_tag, bx, by, sgn in banks:
        # Dark armored bank base
        iso.add_cube(
            f"RadiatorBank_{side_tag}",
            scale=(0.16, 0.21, 0.068),
            location=(bx, by, 0.034),
            rotation=(0.0, 0.0, 0.0),
            mat=m_dark,
            bevel=0.003,
        )
        # Three recessed cyan radiator bars running along +Y (SW-NE)
        for f_idx, x_off in enumerate((-0.048, 0.0, 0.048)):
            iso.add_cube(
                f"RadiatorFin_{side_tag}_{f_idx}",
                scale=(0.020, 0.175, 0.032),
                location=(bx + x_off, by, 0.072),
                rotation=(0.0, 0.0, 0.0),
                mat=fin_mats[f_idx],
                bevel=0.0015,
            )
        # Four taller dark louver ribs separating the cooling bars
        for r_idx, x_off in enumerate((-0.072, -0.024, 0.024, 0.072)):
            iso.add_cube(
                f"RadiatorRib_{side_tag}_{r_idx}",
                scale=(0.018, 0.195, 0.044),
                location=(bx + x_off, by, 0.076),
                rotation=(0.0, 0.0, 0.0),
                mat=m_dark,
                bevel=0.002,
            )

        # Twin curved copper conduits linking the dome to each grid-aligned radiator bank
        for c_idx, c_off in enumerate((-0.042, 0.042)):
            sx = sgn * 0.24 - c_off
            sy = sgn * 0.24 + c_off
            mx = sgn * 0.295 - c_off * 1.1
            my = sgn * 0.295 + c_off * 1.1
            ex = bx - sgn * 0.055 - c_off * 0.9
            ey = by - sgn * 0.055 + c_off * 0.9
            iso.add_tube_curve(
                f"CopperPipe_{side_tag}_{c_idx}",
                [(sx, sy, 0.068), (mx, my, 0.034), (ex, ey, 0.054)],
                bevel_depth=0.016,
                mat=m_copper,
                resolution=5,
            )

    # 5. Animated Central Fusion Crown (rotating outer coil turret + counter-rotating plasma core)
    outer_pivot = bpy.data.objects.new("OuterTurretPivot", None)
    outer_pivot.location = (0.0, 0.0, 0.198)
    iso.link_obj(outer_pivot)

    crown_base = iso.add_cylinder(
        "CrownCollar", radius=0.138, depth=0.052, location=(0.0, 0.0, 0.016), vertices=36, mat=m_dark
    )
    crown_base.parent = outer_pivot
    crown_lip = iso.add_torus(
        "CrownLip", major_radius=0.122, minor_radius=0.017, location=(0.0, 0.0, 0.046), mat=m_ring
    )
    crown_lip.parent = outer_pivot

    for i in range(6):
        ang = math.radians(i * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        seg = iso.add_cube(
            f"FieldCoil_{i}",
            scale=(0.034, 0.046, 0.052),
            location=(ca * 0.130, sa * 0.130, 0.022),
            rotation=(0.0, 0.0, ang),
            mat=m_steel,
            bevel=0.004,
        )
        seg.parent = outer_pivot

        slot = iso.add_cube(
            f"PlasmaAperture_{i}",
            scale=(0.022, 0.056, 0.028),
            location=(ca * 0.136, sa * 0.136, 0.017),
            rotation=(0.0, 0.0, ang + math.radians(30.0)),
            mat=m_cyan,
            bevel=0.002,
        )
        slot.parent = outer_pivot

    core_well = iso.add_cylinder(
        "CrownCoreWell", radius=0.106, depth=0.054, location=(0.0, 0.0, 0.021), vertices=32, mat=m_dark
    )
    core_well.parent = outer_pivot

    inner_pivot = bpy.data.objects.new("InnerPlasmaPivot", None)
    inner_pivot.location = (0.0, 0.0, 0.232)
    iso.link_obj(inner_pivot)

    plasma_ring = iso.add_torus(
        "PlasmaTorus", major_radius=0.074, minor_radius=0.014, location=(0.0, 0.0, 0.016), mat=m_cyan
    )
    plasma_ring.parent = inner_pivot

    core_orb = iso.add_torus(
        "CoreRing", major_radius=0.046, minor_radius=0.0075, location=(0.0, 0.0, 0.020), mat=m_core
    )
    core_orb.parent = inner_pivot

    for i in range(3):
        ang = math.radians(i * 120.0)
        ca, sa = math.cos(ang), math.sin(ang)
        vane = iso.add_cube(
            f"RotorVane_{i}",
            scale=(0.092, 0.022, 0.024),
            location=(ca * 0.048, sa * 0.048, 0.025),
            rotation=(0.0, 0.0, ang),
            mat=m_dark,
            bevel=0.003,
        )
        vane.parent = inner_pivot
        node = iso.add_cube(
            f"RotorSpark_{i}",
            scale=(0.021, 0.021, 0.018),
            location=(ca * 0.080, sa * 0.080, 0.024),
            rotation=(0.0, 0.0, ang),
            mat=m_core,
            bevel=0.002,
        )
        node.parent = inner_pivot

    return {
        "outer_pivot": outer_pivot,
        "inner_pivot": inner_pivot,
        "bsdf_cyan": bsdf_cyan,
        "bsdf_core": bsdf_core,
        "bsdf_vent": bsdf_vent,
        "fin_bsdfs": fin_bsdfs,
    }


def render_animation(rig: dict) -> None:
    scene = bpy.context.scene
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    outer_pivot = rig["outer_pivot"]
    inner_pivot = rig["inner_pivot"]
    bsdf_cyan = rig["bsdf_cyan"]
    bsdf_core = rig["bsdf_core"]
    bsdf_vent = rig["bsdf_vent"]
    fin_bsdfs = rig["fin_bsdfs"]

    scene.frame_start = 1
    scene.frame_end = NUM_FRAMES

    for idx in range(NUM_FRAMES):
        t = idx / NUM_FRAMES
        phase = 2.0 * math.pi * t
        outer_pivot.rotation_euler = (0.0, 0.0, math.radians(60.0 * t))
        inner_pivot.rotation_euler = (0.0, 0.0, math.radians(-120.0 * t))

        plasma_pulse = 0.5 + 0.5 * math.sin(phase)
        vent_pulse = 0.5 + 0.5 * math.sin(phase + math.pi * 0.5)
        iso.set_input(bsdf_cyan, ("Emission Strength",), 1.3 + 1.4 * plasma_pulse)
        iso.set_input(bsdf_core, ("Emission Strength",), 1.8 + 1.8 * plasma_pulse)
        iso.set_input(bsdf_vent, ("Emission Strength",), 1.2 + 1.6 * vent_pulse)

        for fi, fbsdf in enumerate(fin_bsdfs):
            wave = 0.5 + 0.5 * math.sin(phase - fi * (2.0 * math.pi / 3.0))
            iso.set_input(fbsdf, ("Emission Strength",), 0.7 + 1.9 * wave)

        frame_num = idx + 1
        scene.frame_set(frame_num)
        outer_pivot.keyframe_insert(data_path="rotation_euler", frame=frame_num)
        inner_pivot.keyframe_insert(data_path="rotation_euler", frame=frame_num)

        out_path = FRAMES_DIR / f"frame_{idx:02d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
        print(f"Rendered {out_path.name}", flush=True)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    rig = build_fusion_reactor()

    BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    render_animation(rig)
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    print(f"Saved blend -> {BLEND_OUT}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
