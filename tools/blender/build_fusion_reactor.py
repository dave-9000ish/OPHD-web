#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 build for OutpostHD Fusion Reactor (12f loop).

Matched faithfully to assets/ui/guide_structures/fusion_reactor.png:
  - Sleek low-profile dark-charcoal & brushed-silver concentric containment dome (no tall chimney)
  - 4 curved steel cooling conduit arches with bolted base flanges straddling the dome
  - Central sunken glowing cyan magnetic torus ring + rotating inner plasma pulse ring under
    a shadowless Fresnel glass cap + real pulsing cyan Cycles POINT light
  - Lower dark armored core ring with recessed molten orange-red heat-exchanger louvers (G <= 0.06)
    behind vertical armor mullions + subtle warm lower spill light
  - Twin heavy coiled bronze/copper power bus pipes on left & right feeding twin bolted capacitor
    banks with glowing cyan fin arrays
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
DEFAULT_FRAMES_DIR = REPO_ROOT / ".build" / "blender_frames" / "fusion_reactor"
DEFAULT_BLEND_OUT = SCRIPT_DIR / "fusion_reactor.blend"

FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(DEFAULT_FRAMES_DIR)))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(DEFAULT_BLEND_OUT)))

NUM_FRAMES = 12
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_fusion_reactor() -> dict:
    # Hero-tier distinct physical materials
    m_dark = iso.make_metal_material(
        "mat_hull_dark", (0.055, 0.064, 0.078), metallic=0.52, roughness=0.52,
        noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18,
    )
    m_steel = iso.make_metal_material(
        "mat_steel_mid", (0.28, 0.34, 0.42), metallic=0.56, roughness=0.44,
        noise_scale=44.0, bump_strength=0.11, color_var=0.14, ao_factor=0.84, dust_factor=0.12,
    )
    m_ring = iso.make_metal_material(
        "mat_steel_ring", (0.60, 0.66, 0.72), metallic=0.60, roughness=0.32,
        noise_scale=52.0, bump_strength=0.08, color_var=0.10, ao_factor=0.82, dust_factor=0.05,
    )
    m_copper = iso.make_metal_material(
        "mat_copper_pipe", (0.58, 0.28, 0.055), metallic=0.62, roughness=0.36,
        noise_scale=44.0, bump_strength=0.10, color_var=0.14, ao_factor=0.82, dust_factor=0.10,
    )
    m_concrete = iso.make_metal_material(
        "mat_concrete", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.84,
        noise_scale=52.0, bump_strength=0.18, color_var=0.16, ao_factor=0.82, dust_factor=0.26,
    )
    m_tube_steel = iso.make_metal_material(
        "mat_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28
    )
    m_tube_dark = iso.make_metal_material(
        "mat_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30
    )
    m_glass = iso.make_glass_material("mat_fusion_glass", tint_rgb=(0.76, 0.92, 1.0), refl_lo=0.06, refl_hi=0.32, roughness=0.04)

    m_cyan, bsdf_cyan = iso.make_emissive_material("mat_plasma_cyan", (0.08, 0.62, 1.0), strength=2.2)
    m_core, bsdf_core = iso.make_emissive_material("mat_plasma_core", (0.36, 0.92, 1.0), strength=3.0)
    # Rich molten orange-red louvers (G <= 0.06 so they stay fiery orange-red, never yellow)
    m_vent, bsdf_vent = iso.make_emissive_material("mat_vent_orange", (1.0, 0.055, 0.008), strength=1.85)
    m_win, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.35)
    m_dot_cyan = bh.make_emissive("mat_dot_cyan", (0.10, 0.62, 1.0), strength=1.5)

    fin_bsdfs: list[bpy.types.Node] = []
    fin_mats: list[bpy.types.Material] = []
    for i in range(3):
        fm, fbsdf = iso.make_emissive_material(f"mat_radiator_fin_{i}", (0.10, 0.66, 1.0), strength=1.9)
        fin_mats.append(fm)
        fin_bsdfs.append(fbsdf)

    # 1. Ground-clipped flush colony tube arms matched to build_tubes_hd.py
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"FusionArm_{d_name}", d_name, start_r=0.225, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, m_dot=(m_dot_cyan if d_name == "S" else None),
            add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    # 2. Sleek low-profile armored containment dome (matches guide_structures/fusion_reactor.png!)
    bh.add_cyl("BaseFoot", 0.325, 0.014, (0.0, 0.0, 0.007), m_concrete, vertices=40)
    bh.add_cyl("BasePlinth", 0.305, 0.036, (0.0, 0.0, 0.022), m_dark, vertices=40)

    # Recessed lower thermal exhaust louvers behind vertical dark armor mullions
    for i in range(12):
        ang = math.radians(i * 30.0 + 15.0)
        ca, sa = math.cos(ang), math.sin(ang)
        if i % 3 != 1:
            iso.add_cube(
                f"ThermalVent_{i}",
                scale=(0.028, 0.058, 0.024),
                location=(ca * 0.282, sa * 0.282, 0.052),
                rotation=(0.0, 0.0, ang),
                mat=m_vent,
                bevel=0.002,
            )
            iso.add_cube(
                f"VentMull_{i}",
                scale=(0.032, 0.008, 0.028),
                location=(ca * 0.290, sa * 0.290, 0.052),
                rotation=(0.0, 0.0, ang),
                mat=m_dark,
                bevel=0.001,
            )
    # Subtle warm lower spill light illuminating the base ring & copper pipe roots
    vent_lt_d = bpy.data.lights.new("VentRedSpill", type="POINT")
    vent_lt_d.color = (1.0, 0.14, 0.02)
    vent_lt_d.energy = 0.08
    vent_lt_d.shadow_soft_size = 0.08
    vent_lt = bpy.data.objects.new("VentRedSpill", vent_lt_d)
    vent_lt.location = (0.14, -0.26, 0.052)
    iso.link_obj(vent_lt)

    # Sloped dark dome skirt + copper collar + sleek brushed-silver concentric band
    bh.add_cone("DomeSkirt", 0.296, 0.228, 0.068, (0.0, 0.0, 0.082), m_dark, vertices=44)
    iso.add_torus("CopperCollar", major_radius=0.282, minor_radius=0.011, location=(0.0, 0.0, 0.072), major_segments=44, minor_segments=10, mat=m_copper)
    bh.add_cone("DomeMidSteel", 0.228, 0.168, 0.038, (0.0, 0.0, 0.132), m_ring, vertices=44)
    bh.add_cone("DomeShoulder", 0.172, 0.128, 0.022, (0.0, 0.0, 0.158), m_dark, vertices=44)
    iso.add_torus("ShoulderSeam", major_radius=0.170, minor_radius=0.006, location=(0.0, 0.0, 0.149), major_segments=40, minor_segments=8, mat=m_dark)

    # Rivet bolts ringing the brushed-silver band
    for bi in range(16):
        ba = 2.0 * math.pi * bi / 16.0
        bh.add_cyl(
            f"DomeBolt_{bi}", 0.0048, 0.010,
            (math.cos(ba) * 0.214, math.sin(ba) * 0.214, 0.126),
            m_dark, vertices=6,
        )

    # 3. Four sleek curved steel cooling conduit arches with bolted base flanges (45/135/225/315 deg)
    for i, ang_deg in enumerate((45, 135, 225, 315)):
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [
            (ca * 0.305, sa * 0.305, 0.014),
            (ca * 0.312, sa * 0.312, 0.105),
            (ca * 0.232, sa * 0.232, 0.162),
            (ca * 0.138, sa * 0.138, 0.166),
        ]
        iso.add_tube_curve(f"CoolingArch_{i}", pts, bevel_depth=0.020, mat=m_steel, resolution=6)
        bh.add_bolted_flange(
            f"ArchFoot_{i}", radius=0.032, height=0.018,
            location=(ca * 0.305, sa * 0.305, 0.014),
            mat_flange=m_dark, mat_bolt=m_ring, bolts=6,
        )
        # Small glowing amber-red collar clamp halfway up arch
        iso.add_cyl(
            f"ArchGlow_{i}", 0.024, 0.012,
            (ca * 0.310, sa * 0.310, 0.088), m_copper, vertices=14,
        ) if hasattr(iso, "add_cyl") else bh.add_cyl(
            f"ArchClamp_{i}", 0.024, 0.012,
            (ca * 0.310, sa * 0.310, 0.088), m_copper, vertices=14,
        )

    # 4. Twin ground-mounted capacitor banks (left & right corners) + heavy coiled copper power bus pipes
    for side_tag, bx, by, sgn in (("L", -0.345, -0.345, -1.0), ("R", 0.345, 0.345, 1.0)):
        iso.add_cube(f"CapPad_{side_tag}", scale=(0.185, 0.235, 0.012), location=(bx, by, 0.006), mat=m_concrete, bevel=0.002)
        iso.add_cube(f"CapBase_{side_tag}", scale=(0.164, 0.214, 0.060), location=(bx, by, 0.036), mat=m_dark, bevel=0.004)
        # Bolted corner brackets
        for cx_o in (-0.072, 0.072):
            for cy_o in (-0.096, 0.096):
                bh.add_cyl(f"CapBolt_{side_tag}_{cx_o:+.2f}_{cy_o:+.2f}", 0.005, 0.010, (bx + cx_o, by + cy_o, 0.070), m_ring, vertices=6)
        for f_idx, x_off in enumerate((-0.048, 0.0, 0.048)):
            iso.add_cube(
                f"CapFin_{side_tag}_{f_idx}",
                scale=(0.022, 0.178, 0.030),
                location=(bx + x_off, by, 0.070),
                mat=fin_mats[f_idx],
                bevel=0.002,
            )
        for r_idx, x_off in enumerate((-0.072, -0.024, 0.024, 0.072)):
            iso.add_cube(
                f"CapRib_{side_tag}_{r_idx}",
                scale=(0.016, 0.198, 0.040),
                location=(bx + x_off, by, 0.072),
                mat=m_dark,
                bevel=0.002,
            )
        # Twin heavy coiled copper bus pipes with flange rings
        for c_idx, c_off in enumerate((-0.044, 0.044)):
            sx = sgn * 0.235 - c_off
            sy = sgn * 0.235 + c_off
            mx = sgn * 0.292 - c_off * 1.08
            my = sgn * 0.292 + c_off * 1.08
            ex = bx - sgn * 0.055 - c_off * 0.85
            ey = by - sgn * 0.055 + c_off * 0.85
            iso.add_tube_curve(
                f"CopperBus_{side_tag}_{c_idx}",
                [(sx, sy, 0.068), (mx, my, 0.030), (ex, ey, 0.054)],
                bevel_depth=0.0155,
                mat=m_copper,
                resolution=6,
            )
            bh.add_cyl(f"BusCollar_{side_tag}_{c_idx}", 0.021, 0.012, (mx, my, 0.038), m_dark, vertices=12)

    # 5. Low sunken magnetic containment crown + shadowless Fresnel glass cap + rotating plasma ring
    outer_pivot = bpy.data.objects.new("OuterTurretPivot", None)
    outer_pivot.location = (0.0, 0.0, 0.168)
    iso.link_obj(outer_pivot)

    crown_ring = bh.add_cyl("CrownRing", 0.132, 0.032, (0.0, 0.0, 0.014), m_dark, vertices=36)
    crown_ring.parent = outer_pivot
    crown_lip = iso.add_torus("CrownLip", major_radius=0.116, minor_radius=0.013, location=(0.0, 0.0, 0.032), major_segments=36, minor_segments=10, mat=m_ring)
    crown_lip.parent = outer_pivot
    for i in range(6):
        ang = math.radians(i * 60.0)
        ca, sa = math.cos(ang), math.sin(ang)
        coil = iso.add_cube(f"CoilBlock_{i}", scale=(0.026, 0.036, 0.030), location=(ca * 0.126, sa * 0.126, 0.016), rotation=(0.0, 0.0, ang), mat=m_steel, bevel=0.003)
        coil.parent = outer_pivot
        glow = iso.add_cube(f"CoilGlow_{i}", scale=(0.016, 0.044, 0.018), location=(ca * 0.128, sa * 0.128, 0.014), rotation=(0.0, 0.0, ang + math.radians(30.0)), mat=m_cyan, bevel=0.002)
        glow.parent = outer_pivot

    inner_pivot = bpy.data.objects.new("InnerPlasmaPivot", None)
    inner_pivot.location = (0.0, 0.0, 0.188)
    iso.link_obj(inner_pivot)

    p_torus = iso.add_torus("PlasmaTorus", major_radius=0.080, minor_radius=0.013, location=(0.0, 0.0, 0.008), major_segments=32, minor_segments=10, mat=m_cyan)
    p_torus.parent = inner_pivot
    c_ring = iso.add_torus("CoreRing", major_radius=0.048, minor_radius=0.008, location=(0.0, 0.0, 0.012), major_segments=28, minor_segments=8, mat=m_core)
    c_ring.parent = inner_pivot
    for i in range(3):
        ang = math.radians(i * 120.0)
        vane = iso.add_cube(f"RotorVane_{i}", scale=(0.090, 0.018, 0.016), location=(math.cos(ang) * 0.048, math.sin(ang) * 0.048, 0.014), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.002)
        vane.parent = inner_pivot

    # Low domed shadowless Fresnel glass containment cap over the glowing torus
    glass_cap = bh.add_sphere("PlasmaGlassCap", 0.106, (0.0, 0.0, 0.194), m_glass, scale=(1.0, 1.0, 0.28), segments=32, rings=10)
    glass_cap.visible_shadow = False

    # Real pulsing cyan Cycles point light illuminating the brushed-silver crown & arches
    core_lt_d = bpy.data.lights.new("PlasmaCoreLight", type="POINT")
    core_lt_d.color = (0.14, 0.72, 1.0)
    core_lt_d.energy = 0.55
    core_lt_d.shadow_soft_size = 0.045
    core_lt = bpy.data.objects.new("PlasmaCoreLight", core_lt_d)
    core_lt.location = (0.0, 0.0, 0.228)
    iso.link_obj(core_lt)

    return {
        "outer_pivot": outer_pivot,
        "inner_pivot": inner_pivot,
        "bsdf_cyan": bsdf_cyan,
        "bsdf_core": bsdf_core,
        "bsdf_vent": bsdf_vent,
        "fin_bsdfs": fin_bsdfs,
        "core_lt_d": core_lt_d,
        "vent_lt_d": vent_lt_d,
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
    core_lt_d = rig["core_lt_d"]
    vent_lt_d = rig["vent_lt_d"]

    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    scene.frame_start = 1
    scene.frame_end = NUM_FRAMES

    for idx in range(n_render):
        t = idx / NUM_FRAMES
        phase = 2.0 * math.pi * t
        outer_pivot.rotation_euler = (0.0, 0.0, math.radians(60.0 * t))
        inner_pivot.rotation_euler = (0.0, 0.0, math.radians(-120.0 * t))

        plasma_pulse = 0.5 + 0.5 * math.sin(phase)
        vent_pulse = 0.5 + 0.5 * math.sin(phase + math.pi * 0.5)
        iso.set_input(bsdf_cyan, ("Emission Strength",), 1.35 + 1.55 * plasma_pulse)
        iso.set_input(bsdf_core, ("Emission Strength",), 2.0 + 2.0 * plasma_pulse)
        iso.set_input(bsdf_vent, ("Emission Strength",), 1.1 + 1.5 * vent_pulse)
        core_lt_d.energy = 0.30 + 0.55 * plasma_pulse
        vent_lt_d.energy = 0.05 + 0.10 * vent_pulse

        for fi, fbsdf in enumerate(fin_bsdfs):
            wave = 0.5 + 0.5 * math.sin(phase - fi * (2.0 * math.pi / 3.0))
            iso.set_input(fbsdf, ("Emission Strength",), 0.75 + 2.15 * wave)

        out_path = FRAMES_DIR / f"frame_{idx:02d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
        print(f"Rendered {out_path.name}", flush=True)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    rig = build_fusion_reactor()
    render_animation(rig)
    if not SINGLE_FRAME:
        BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
        bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
