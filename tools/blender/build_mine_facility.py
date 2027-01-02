#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD Mine Facility (6f loop).

Matched faithfully to data/structures/mine_facility.png:
  - Dramatic sunken stepped circular open-pit mine shaft with rough dark terraced rock
    liner rings & warm subterranean amber-orange + electric-blue depth glow rising from bore
  - Concrete perimeter curb, burnt-orange safety fence railing, left-side green-lit ore
    conveyor control shack & chute duct
  - 4 angled steel gantry bridge trusses spanning the pit to suspend the central multi-deck
    headframe pod: shadowless Fresnel glass cabin glowing crisp white-cyan/amber, glowing
    emerald-green rotating beacon ring, 3 tall lightning/telemetry masts & drill stem
  - Animated rising energy rings + breathing subterranean pit glow + shack LEDs (6f loop)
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "mine_facility")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_mine_facility() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_rock_dark = iso.make_metal_material("m_rock_dark", (0.045, 0.048, 0.054), metallic=0.06, roughness=0.90, noise_scale=54.0, bump_strength=0.22, color_var=0.20, dust_factor=0.14)
    m_rock_mid = iso.make_metal_material("m_rock_mid", (0.26, 0.27, 0.29), metallic=0.06, roughness=0.86, noise_scale=52.0, bump_strength=0.20, color_var=0.18, dust_factor=0.12)
    m_steel = iso.make_metal_material("m_steel", (0.20, 0.22, 0.24), metallic=0.54, roughness=0.42, noise_scale=48.0, bump_strength=0.11, color_var=0.12, dust_factor=0.08)
    m_dark = iso.make_metal_material("m_dark", (0.042, 0.044, 0.050), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, dust_factor=0.08)
    m_orange = iso.make_metal_material("m_orange", (0.76, 0.32, 0.024), metallic=0.26, roughness=0.42)
    m_emerald = iso.make_metal_material("m_emerald", (0.06, 0.44, 0.10), metallic=0.28, roughness=0.38)
    m_glass = iso.make_glass_material("m_mf_glass", tint_rgb=(0.94, 0.98, 1.0), refl_lo=0.05, refl_hi=0.26, roughness=0.05)

    m_win, win_bsdf = iso.make_emissive_material("m_win", (1.0, 0.86, 0.18), strength=2.6)
    m_blue_core, blue_core_bsdf = iso.make_emissive_material("m_blue_core", (0.05, 0.24, 0.72), strength=0.95)
    m_pit_amber, pit_amber_bsdf = iso.make_emissive_material("m_pit_amber", (1.0, 0.34, 0.02), strength=1.2)
    m_ring_glow, ring_glow_bsdf = iso.make_emissive_material("m_ring_glow", (0.62, 0.96, 1.0), strength=4.8)
    m_pulse_core, pulse_core_bsdf = iso.make_emissive_material("m_pulse_core", (0.75, 0.98, 1.0), strength=5.2)
    m_wake_glow, wake_glow_bsdf = iso.make_emissive_material("m_wake_glow", (0.24, 0.74, 1.0), strength=2.0)
    m_red_beacon, red_beacon_bsdf = iso.make_emissive_material("m_red_beacon", (1.0, 0.14, 0.06), strength=0.25)
    m_grn_led, grn_led_bsdf = iso.make_emissive_material("m_grn_led", (0.14, 0.96, 0.18), strength=2.4)

    # 1. Stepped circular open-pit mine shaft with rough rock liner & subterranean glow
    bh.add_cyl("PitFloor", 0.335, 0.010, (0.0, 0.0, 0.005), m_rock_dark, vertices=36)
    for ri, (rr, minor_r, cz, rm) in enumerate((
        (0.33, 0.022, 0.034, m_rock_mid),
        (0.27, 0.018, 0.024, m_rock_dark),
        (0.21, 0.015, 0.014, m_rock_mid),
        (0.15, 0.012, 0.006, m_rock_dark),
    )):
        bh.add_torus(f"CraterRing_{ri}", rr, minor_r, (0.0, 0.0, cz), rm, major_seg=36, minor_seg=8)
    bh.add_torus("PitSubGlow", 0.120, 0.009, (0.0, 0.0, 0.012), m_pit_amber, major_seg=28, minor_seg=6)

    # Orange perimeter safety fence railing
    bh.add_torus("FenceTop", 0.352, 0.006, (0.0, 0.0, 0.060), m_orange, major_seg=40, minor_seg=6)
    bh.add_torus("FenceMid", 0.352, 0.004, (0.0, 0.0, 0.042), m_orange, major_seg=40, minor_seg=6)
    for pi in range(24):
        ang = math.radians(pi * 15.0)
        bh.add_cyl(f"FPost_{pi}", 0.0045, 0.046, (math.cos(ang) * 0.352, math.sin(ang) * 0.352, 0.040), m_orange, vertices=6)

    # 2. Central glowing elevator/laser shaft + cage + traveling bottom-to-top extraction pulse
    bh.add_cyl("ShaftCore", 0.046, 0.145, (0.0, 0.0, 0.072), m_blue_core, vertices=18)
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        bh.add_cyl(f"ShaftCage_{k}", 0.007, 0.155, (math.cos(ang) * 0.068, math.sin(ang) * 0.068, 0.078), m_dark, vertices=6)
    energy_ring_0 = bh.add_torus("EnergyRing_0", 0.064, 0.0115, (0.0, 0.0, 0.014), m_ring_glow, major_seg=24, minor_seg=6)
    pulse_core = bh.add_cyl("PulseCore", 0.050, 0.022, (0.0, 0.0, 0.014), m_pulse_core, vertices=18)
    energy_ring_1 = bh.add_torus("EnergyRing_1", 0.060, 0.0075, (0.0, 0.0, 0.014), m_wake_glow, major_seg=24, minor_seg=6)

    pit_lt_d = bpy.data.lights.new("PitShaftLight", type="POINT")
    pit_lt_d.color = (0.28, 0.80, 1.0)
    pit_lt_d.energy = 0.55
    pit_lt_d.shadow_soft_size = 0.05
    pit_lt = bpy.data.objects.new("PitShaftLight", pit_lt_d)
    pit_lt.location = (0.0, 0.0, 0.022)
    iso.link_obj(pit_lt)

    # 3. 4 anchored two-chord gantry trusses + suspended multi-deck headframe pod with Fresnel glass cabin
    for k in range(4):
        ang = math.radians(k * 90.0)
        ca, sa = math.cos(ang), math.sin(ang)
        tx, ty = -sa, ca
        p_in = (ca * 0.105, sa * 0.105, 0.152)
        p_out = (ca * 0.340, sa * 0.340, 0.042)
        for side in (-0.012, 0.012):
            bh.add_rigid_pipe_segment(
                f"GirderTop_{k}_{side:+.3f}",
                (p_in[0] + tx * side, p_in[1] + ty * side, p_in[2]),
                (p_out[0] + tx * side, p_out[1] + ty * side, p_out[2]),
                0.0065, m_steel, vertices=6,
            )
        # Lower diagonal truss strut anchoring under the pod collar out toward mid-rim
        bh.add_rigid_pipe_segment(
            f"GirderDiag_{k}",
            (ca * 0.088, sa * 0.088, 0.118),
            (ca * 0.334, sa * 0.334, 0.042),
            0.0055, m_dark, vertices=6,
        )
        # Cross tie bars & aligned green indicator strip on top of gantry arm
        for ti in (0.30, 0.58, 0.82):
            mx = p_in[0] + (p_out[0] - p_in[0]) * ti
            my = p_in[1] + (p_out[1] - p_in[1]) * ti
            mz = p_in[2] + (p_out[2] - p_in[2]) * ti
            bh.add_rigid_pipe_segment(
                f"GirdTie_{k}_{ti:.2f}",
                (mx - tx * 0.013, my - ty * 0.013, mz),
                (mx + tx * 0.013, my + ty * 0.013, mz),
                0.0038, m_dark, vertices=6,
            )
        slope = math.atan2(p_in[2] - p_out[2], 0.340 - 0.105)
        lt = 0.28
        iso.add_cube(
            f"GirdLed_{k}",
            scale=(0.042, 0.014, 0.008),
            location=(p_in[0] + (p_out[0] - p_in[0]) * lt, p_in[1] + (p_out[1] - p_in[1]) * lt, p_in[2] + (p_out[2] - p_in[2]) * lt + 0.007),
            rotation=(0.0, slope, ang),
            mat=m_grn_led,
            bevel=0.001,
        )
        bh.add_cyl(f"GirderFoot_{k}", 0.022, 0.048, (ca * 0.340, sa * 0.340, 0.028), m_dark, vertices=8)

    bh.add_bolted_flange("PodBase", 0.098, 0.022, (0.0, 0.0, 0.146), m_emerald, m_dark, bolts=8)
    bh.add_glass_window_band(
        "PodGlass", (0.0, 0.0, 0.178), radius=0.112, height=0.044,
        mullions=8, m_glass=m_glass, m_mullion=m_dark, m_interior_glow=m_win,
        light_color=(1.0, 0.86, 0.22), light_energy=0.32, core_ratio=0.86,
    )
    bh.add_cyl("PodRim", 0.124, 0.016, (0.0, 0.0, 0.208), m_emerald, vertices=28)
    bh.add_sphere("PodDome", 0.118, (0.0, 0.0, 0.214), m_steel, scale=(1.0, 1.0, 0.62), segments=32, rings=14)
    for k in range(6):
        bh.add_curved_meridian_rib(
            f"PodRib_{k}", 0.0, 0.0, 0.118, 0.214, 0.62,
            theta=math.radians(k * 60.0), phi_start=0.24, phi_end=1.18,
            width=0.010, thick=0.007, mat=m_dark, steps=6,
        )
    for ax, ay, ah in ((0.0, 0.0, 0.16), (-0.036, 0.022, 0.24), (0.032, 0.028, 0.20)):
        bh.add_cyl(f"Ant_{ax:.2f}", 0.0045, ah, (ax, ay, 0.278 + ah * 0.5), m_dark, vertices=6)
    # Red masthead aviation beacon on tallest mast (blinks on frames 0..1)
    bh.add_sphere("AntBeacon", 0.0085, (-0.036, 0.022, 0.522), m_red_beacon, segments=10, rings=8)

    # Left green-lit ore conveyor control shack + chute duct
    sx, sy = -0.305, -0.305
    iso.add_cube("Shed", scale=(0.088, 0.060, 0.042), location=(sx, sy, 0.021), rotation=(0.0, 0.0, math.pi * 0.25), mat=m_steel, bevel=0.003)
    for li, off in enumerate((-0.022, 0.0, 0.022)):
        iso.add_cube(f"ShedLed_{li}", scale=(0.015, 0.017, 0.013), location=(sx + off * 0.7, sy + off * 0.7, 0.046), rotation=(0.0, 0.0, math.pi * 0.25), mat=m_grn_led, bevel=0.002)
    bh.add_rigid_pipe_segment("ConveyorChute", (sx + 0.028, sy + 0.028, 0.032), (-0.21, -0.21, 0.082), 0.011, m_dark, vertices=6)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    pit_amber_curve = (2.6, 1.85, 1.15, 0.65, 0.65, 0.65)
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        ph = t
        ph_wake = (ph - 0.18) % 1.0
        wave = 0.5 + 0.5 * math.sin(t * math.pi * 2.0)

        z_main = 0.014 + ph * 0.122
        z_wake = 0.014 + ph_wake * 0.122
        energy_ring_0.location = (0.0, 0.0, z_main)
        pulse_core.location = (0.0, 0.0, z_main)
        energy_ring_1.location = (0.0, 0.0, z_wake)

        pit_lt.location = (0.0, 0.0, 0.022 + ph * 0.118)
        pit_lt_d.energy = 0.55

        iso.set_input(blue_core_bsdf, ("Emission Strength",), 0.85 + 0.35 * wave)
        iso.set_input(pit_amber_bsdf, ("Emission Strength",), pit_amber_curve[i % len(pit_amber_curve)])
        iso.set_input(ring_glow_bsdf, ("Emission Strength",), 4.8)
        iso.set_input(pulse_core_bsdf, ("Emission Strength",), 5.2)
        iso.set_input(wake_glow_bsdf, ("Emission Strength",), 2.0)
        iso.set_input(red_beacon_bsdf, ("Emission Strength",), 4.2 if i in (0, 1) else 0.25)
        iso.set_input(grn_led_bsdf, ("Emission Strength",), 1.3 + 1.9 * (1.0 - wave))
        iso.set_input(win_bsdf, ("Emission Strength",), 2.1 + 0.6 * wave)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_mine_facility()
