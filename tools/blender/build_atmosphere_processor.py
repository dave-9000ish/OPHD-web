#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Atmosphere Processor.

Matched faithfully to assets/ui/guide_structures/atmosphere_processor.png:
  - 4 ground-clipped flush colony tube arms (E/N/W/S) + bolted concrete octagonal base
  - Tall cylindrical scrubber core enclosed in REAL shadowless Fresnel architectural glass
    showing glowing stacked horizontal cyan ionization coils + internal cyan Cycles POINT light,
    framed by 4 bold dark vertical armor buttress ribs with bolt plates
  - Domed circular top exhaust shroud with glowing cyan X-turbine iris behind radial grille
  - Twin flanking vertical condenser tanks with cyan bands, copper/brass pipe elbows, bolted
    collars, vertical maintenance ladder, and tiny telemetry mast with warm-white orb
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "atmosphere_processor")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def make_vapor_material(name: str, rgb: tuple[float, float, float]) -> tuple[bpy.types.Material, bpy.types.Node]:
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    mix = nt.nodes.new("ShaderNodeMixShader")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    iso.set_input(bsdf, ("Base Color",), (*rgb, 1.0))
    iso.set_input(bsdf, ("Roughness",), 0.9)
    iso.set_input(bsdf, ("Emission Color",), (*rgb, 1.0))
    iso.set_input(bsdf, ("Emission Strength",), 0.65)
    mix.inputs["Fac"].default_value = 0.20
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat, mix


def build_atmosphere_processor() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_steel = iso.make_metal_material("m_steel", (0.34, 0.39, 0.45), metallic=0.52, roughness=0.38, noise_scale=48.0, bump_strength=0.10, color_var=0.12, ao_factor=0.86, dust_factor=0.08)
    m_dark = iso.make_metal_material("m_dark", (0.048, 0.052, 0.060), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.16)
    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_olive = iso.make_metal_material("m_olive", (0.20, 0.22, 0.14), metallic=0.28, roughness=0.52, color_var=0.14, dust_factor=0.14)
    m_amber = iso.make_metal_material("m_amber", (0.86, 0.50, 0.032), metallic=0.24, roughness=0.38, color_var=0.08, dust_factor=0.05)
    m_brass = iso.make_metal_material("m_brass", (0.68, 0.42, 0.055), metallic=0.74, roughness=0.28, color_var=0.10, dust_factor=0.04)
    m_glass = iso.make_glass_material("m_ap_glass", tint_rgb=(0.76, 0.94, 1.0), refl_lo=0.05, refl_hi=0.28, roughness=0.04)

    m_win = bh.make_emissive("m_win", (1.0, 0.80, 0.20), strength=1.35)
    m_cyan, cyan_bsdf = iso.make_emissive_material("m_cyan", (0.10, 0.88, 1.0), strength=2.85)
    m_ion_ring, ion_ring_bsdf = iso.make_emissive_material("m_ion_ring", (0.48, 0.96, 1.0), strength=3.4)
    m_orb, orb_bsdf = iso.make_emissive_material("m_orb", (1.0, 0.92, 0.65), strength=2.8)

    # 1. Ground-clipped flush colony tube arms
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"APArm_{d_name}", d_name, start_r=0.215, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )

    # 2. Concrete base + octagonal armored platform + amber bumpers + front louver + olive control box
    bh.add_cyl("BaseFoot", 0.276, 0.014, (0.0, 0.0, 0.007), m_concrete, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_cyl("BaseOct", 0.256, 0.084, (0.0, 0.0, 0.046), m_dark, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_bolted_flange("BaseTop", 0.236, 0.032, (0.0, 0.0, 0.102), m_steel, m_dark, bolts=12, rotation=(0.0, 0.0, math.pi / 8.0))
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        iso.add_cube(f"AmberBumper_{k}", scale=(0.040, 0.072, 0.024), location=(math.cos(ang) * 0.205, math.sin(ang) * 0.205, 0.114), rotation=(0.0, 0.0, ang), mat=m_amber, bevel=0.003)

    ang_f = math.radians(-45.0)
    fx, fy = math.cos(ang_f) * 0.232, math.sin(ang_f) * 0.232
    grill = iso.add_cube("FrontGrill", scale=(0.018, 0.082, 0.052), location=(fx, fy, 0.048), rotation=(0.0, 0.0, ang_f), mat=m_dark, bevel=0.002)
    for li in range(4):
        lv = iso.add_cube(f"FrontLouver_{li}", scale=(0.012, 0.068, 0.007), location=(0.009, 0.0, -0.016 + li * 0.011), mat=m_olive, bevel=0.001)
        lv.parent = grill
    iso.add_cube("CtrlBox", scale=(0.048, 0.056, 0.054), location=(0.068, -0.145, 0.136), rotation=(0.0, 0.0, -0.3), mat=m_olive, bevel=0.004)
    bh.add_cyl("TAntStem", 0.0045, 0.085, (0.068, -0.145, 0.202), m_dark, vertices=6)
    iso.add_cube("TAntBar", scale=(0.006, 0.058, 0.006), location=(0.068, -0.145, 0.244), rotation=(0.0, 0.0, -0.3), mat=m_dark, bevel=0.001)

    # 3. Hero scrubber core: REAL shadowless Fresnel glass enclosing glowing stacked cyan ion coils
    bh.add_cyl("IonColumn", 0.068, 0.340, (0.0, 0.0, 0.292), m_dark, vertices=22)
    for rz in (0.185, 0.250, 0.315, 0.380):
        bh.add_torus(f"CyanCoil_{rz:.3f}", 0.098, 0.014, (0.0, 0.0, rz), m_cyan, major_seg=28, minor_seg=8)
        bh.add_torus(f"Collar_{rz:.3f}", 0.128, 0.009, (0.0, 0.0, rz - 0.022), m_dark, major_seg=28, minor_seg=6)
    ion_rings = []
    for ri in range(3):
        ir = bh.add_torus(f"IonPulseRing_{ri}", 0.106, 0.0085, (0.0, 0.0, 0.17 + ri * 0.08), m_ion_ring, major_seg=28, minor_seg=6)
        ion_rings.append(ir)
    glass_core = bh.add_cyl("ScrubberGlass", 0.120, 0.340, (0.0, 0.0, 0.290), m_glass, vertices=32)
    glass_core.visible_shadow = False
    ion_lt_d = bpy.data.lights.new("IonCoreLight", type="POINT")
    ion_lt_d.color = (0.12, 0.84, 1.0)
    ion_lt_d.energy = 0.45
    ion_lt_d.shadow_soft_size = 0.06
    ion_lt = bpy.data.objects.new("IonCoreLight", ion_lt_d)
    ion_lt.location = (0.0, 0.0, 0.295)
    iso.link_obj(ion_lt)

    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"TowerFin_{k}", scale=(0.068, 0.024, 0.345), location=(ca * 0.132, sa * 0.132, 0.288), rotation=(0.0, 0.0, ang), mat=m_steel, bevel=0.003)
        for bz in (0.18, 0.28, 0.38):
            bh.add_cyl(f"FinBolt_{k}_{bz:.2f}", 0.0042, 0.030, (ca * 0.155, sa * 0.155, bz), m_dark, rotation=(math.pi * 0.5, 0.0, ang), vertices=6)

    # Top exhaust shroud + glowing cyan X-turbine iris + radial grille
    bh.add_torus("TopShroud", 0.130, 0.026, (0.0, 0.0, 0.486), m_dark, major_seg=32, minor_seg=10)
    bh.add_bolted_flange("TopRim", 0.120, 0.018, (0.0, 0.0, 0.506), m_steel, m_dark, bolts=12)
    bh.add_cyl("TopIris", 0.104, 0.010, (0.0, 0.0, 0.512), m_cyan, vertices=28)
    for xa in (0.0, math.pi * 0.5):
        iso.add_cube(f"TopX_{xa:.1f}", scale=(0.212, 0.018, 0.018), location=(0.0, 0.0, 0.516), rotation=(0.0, 0.0, xa + math.pi * 0.25), mat=m_dark, bevel=0.002)

    # 4. Twin flanking condenser tanks + bolted collars + copper pipes + vertical ladder + mast
    for side_name, tx, ty, has_mast in (("L", -0.175, -0.135, True), ("R", 0.155, 0.145, False)):
        bh.add_bolted_flange(f"TankFoot_{side_name}", 0.074, 0.016, (tx, ty, 0.108), m_dark, m_steel, bolts=8)
        bh.add_cyl(f"SideTank_{side_name}", 0.068, 0.210, (tx, ty, 0.210), m_steel, vertices=24)
        bh.add_sphere(f"SideCap_{side_name}", 0.068, (tx, ty, 0.315), m_dark, scale=(1.0, 1.0, 0.48), segments=22, rings=10)
        bh.add_cyl(f"SideBand_{side_name}", 0.072, 0.024, (tx, ty, 0.228), m_cyan, vertices=22)
        bh.add_torus(f"SideTrim_{side_name}", 0.071, 0.007, (tx, ty, 0.145), m_dark, major_seg=22, minor_seg=6)
        iso.add_tube_curve(f"BrassPipe_{side_name}", [(tx, ty, 0.342), (tx * 0.72, ty * 0.72, 0.415), (tx * 0.52, ty * 0.52, 0.395)], 0.0125, m_brass, resolution=6)
        bh.add_bolted_flange(f"PipeFl_{side_name}", 0.018, 0.012, (tx, ty, 0.342), m_dark, m_steel, bolts=6)
        if has_mast:
            bh.add_cyl("LeftMast", 0.006, 0.128, (tx - 0.032, ty + 0.018, 0.390), m_dark, vertices=8)
            bh.add_sphere("LeftOrb", 0.018, (tx - 0.032, ty + 0.018, 0.460), m_orb, segments=10, rings=8)
    bh.add_ladder("APLadder", (0.218, 0.165, 0.115), (0.218, 0.165, 0.318), (0.0, 1.0, 0.0), width=0.022, rungs=7, mat=m_dark, rail_r=0.0026, rung_r=0.0018)

    # Subtle translucent pale-cyan vapor wisps rising cleanly from TopIris (kept well inside T=0)
    wisps = []
    for wi in range(3):
        wm, wmix = make_vapor_material(f"mat_ap_vapor_{wi}", (0.68, 0.94, 1.0))
        wf = bh.add_sphere(f"TopWisp_{wi}", 0.024, (0.0, 0.0, 0.530), wm, segments=12, rings=8)
        wf.visible_shadow = False
        wisps.append((wf, wmix, wi / 3.0))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        for ri, ir in enumerate(ion_rings):
            ph = (t + ri / 3.0) % 1.0
            ir.location = (0.0, 0.0, 0.155 + ph * 0.265)
        iso.set_input(cyan_bsdf, ("Emission Strength",), 2.15 + 1.1 * wave)
        iso.set_input(ion_ring_bsdf, ("Emission Strength",), 2.6 + 1.6 * wave)
        iso.set_input(orb_bsdf, ("Emission Strength",), 1.6 + 1.2 * wave)
        ion_lt_d.energy = 0.30 + 0.22 * wave
        for wi, (wf, wmix, phase) in enumerate(wisps):
            ph = (t + phase) % 1.0
            sc = 0.65 + 0.85 * ph
            fade = math.sin(math.pi * ph)
            ang = math.radians(wi * 120.0 + ph * 60.0)
            wf.location = (math.cos(ang) * 0.026 * ph, math.sin(ang) * 0.026 * ph, 0.520 + 0.072 * ph)
            wf.scale = (sc, sc, sc * 0.68)
            wmix.inputs["Fac"].default_value = 0.24 * fade
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_atmosphere_processor()
