#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD SEED Factory (seed_factory).

Matched faithfully to assets/ui/guide_structures/seed_factory.png:
  - Uses bh.add_hero_seed_legs() with pixel-flush colony tube arms, concrete pads,
    bolted gussets & sharp longitudinal corrugated ribs
  - Elevated blue-slate armored workshop hall with burnt-orange cornice trim & rivets
  - Mullioned warm-yellow side window banks + subtle warm spill light
  - Hooded SE loading bay with glowing double doors, warning stripe & divider
  - Rooftop ribbed turbine HVAC cowls, glowing skylights, grated safety catwalk & ladder
  - Tall NE stepped steel exhaust silo with bolted base collar, copper-orange bands & open bore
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "seed_factory")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def make_steam_material(name: str) -> tuple[bpy.types.Material, bpy.types.Node]:
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    mix = nt.nodes.new("ShaderNodeMixShader")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    iso.set_input(bsdf, ("Base Color",), (0.86, 0.88, 0.90, 1.0))
    iso.set_input(bsdf, ("Roughness",), 0.92)
    iso.set_input(bsdf, ("Emission Color",), (0.86, 0.88, 0.90, 1.0))
    iso.set_input(bsdf, ("Emission Strength",), 0.35)
    mix.inputs["Fac"].default_value = 0.20
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat, mix


def build_seed_factory() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_hull = iso.make_metal_material("m_hull", (0.25, 0.32, 0.38), metallic=0.46, roughness=0.46, noise_scale=46.0, bump_strength=0.12, color_var=0.15, ao_factor=0.86, dust_factor=0.16)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.052), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.16)
    m_bore = iso.make_metal_material("m_bore", (0.005, 0.005, 0.005), metallic=0.05, roughness=0.95)
    m_rib = iso.make_metal_material("m_rib", (0.48, 0.50, 0.52), metallic=0.58, roughness=0.36, noise_scale=52.0, bump_strength=0.08, color_var=0.10, dust_factor=0.08)
    m_grate = iso.make_metal_material("m_grate", (0.082, 0.090, 0.100), metallic=0.60, roughness=0.46, noise_scale=68.0, bump_strength=0.16)
    m_apron = iso.make_metal_material("m_apron", (0.19, 0.20, 0.16), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_olive = iso.make_metal_material("m_olive", (0.16, 0.145, 0.060), metallic=0.32, roughness=0.56, color_var=0.14, dust_factor=0.18)
    m_orange = iso.make_metal_material("m_orange", (0.64, 0.22, 0.018), metallic=0.28, roughness=0.38, noise_scale=44.0, bump_strength=0.08, color_var=0.10, dust_factor=0.06)
    m_green = iso.make_metal_material("m_green", (0.05, 0.26, 0.065), metallic=0.30, roughness=0.46, dust_factor=0.14)
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_win = bh.make_emissive("m_win", (1.0, 0.80, 0.16), strength=1.95)
    m_bay_glow, bay_glow_bsdf = iso.make_emissive_material("m_bay_glow", (1.0, 0.82, 0.22), strength=2.2)
    m_sky = bh.make_emissive("m_sky", (1.0, 0.72, 0.08), strength=2.0)
    m_sky_pulse, sky_pulse_bsdf = iso.make_emissive_material("m_sky_pulse", (1.0, 0.76, 0.14), strength=2.0)

    # 1. Hero SEED legs with flush ground-clipped colony tubes
    bh.add_hero_seed_legs(m_tube_steel, m_tube_dark, m_rib, m_win, m_trim=m_olive, m_apron=m_apron)

    # 2. Main blue-slate industrial factory hall + burnt-orange cornice + rivets
    iso.add_cube("Hall", scale=(0.43, 0.32, 0.215), location=(0.0, 0.0, 0.305), mat=m_hull, bevel=0.014)
    iso.add_cube("RoofTrim", scale=(0.448, 0.338, 0.024), location=(0.0, 0.0, 0.410), mat=m_orange, bevel=0.004)
    iso.add_cube("RoofCap", scale=(0.415, 0.305, 0.018), location=(0.0, 0.0, 0.422), mat=m_hull, bevel=0.003)

    # Recessed mullioned warm-yellow side window banks
    for k in range(6):
        wx = -0.155 + k * 0.062
        iso.add_cube(f"WinFrSW_{k}", scale=(0.044, 0.014, 0.046), location=(wx, -0.158, 0.346), mat=m_dark, bevel=0.002)
        iso.add_cube(f"WinSW_{k}", scale=(0.032, 0.014, 0.034), location=(wx, -0.161, 0.346), mat=m_win, bevel=0.001)
    for k in range(4):
        wy = -0.105 + k * 0.070
        iso.add_cube(f"WinFrSE_{k}", scale=(0.014, 0.046, 0.046), location=(0.213, wy, 0.346), mat=m_dark, bevel=0.002)
        iso.add_cube(f"WinSE_{k}", scale=(0.014, 0.034, 0.034), location=(0.216, wy, 0.346), mat=m_win, bevel=0.001)

    # Front-right hooded airlock loading bay + glowing double doors + subtle warm spill
    iso.add_cube("BayDoor", scale=(0.125, 0.145, 0.118), location=(0.242, -0.02, 0.258), mat=m_hull, bevel=0.022)
    iso.add_cube("BayRim", scale=(0.028, 0.118, 0.102), location=(0.292, -0.02, 0.256), mat=m_dark, bevel=0.004)
    iso.add_cube("BayGlow", scale=(0.018, 0.098, 0.084), location=(0.299, -0.02, 0.254), mat=m_bay_glow, bevel=0.002)
    iso.add_cube("BayDivider", scale=(0.022, 0.012, 0.092), location=(0.303, -0.02, 0.254), mat=m_dark, bevel=0.001)
    bay_lt_d = bpy.data.lights.new("SFBaySpill", type="POINT")
    bay_lt_d.color = (1.0, 0.78, 0.22)
    bay_lt_d.energy = 0.22
    bay_lt_d.shadow_soft_size = 0.05
    bay_lt = bpy.data.objects.new("SFBaySpill", bay_lt_d)
    bay_lt.location = (0.34, -0.02, 0.25)
    iso.link_obj(bay_lt)

    # Rooftop ribbed turbine cowls, amber skylights & central grated catwalk
    for idx, y_off in enumerate((-0.058, 0.058)):
        iso.add_cube(f"Hvac_{idx}", scale=(0.125, 0.076, 0.060), location=(-0.102, y_off, 0.450), mat=m_dark, bevel=0.020)
        for ri in (-0.036, 0.0, 0.036):
            iso.add_cube(f"HvacRib_{idx}_{ri}", scale=(0.014, 0.082, 0.064), location=(-0.102 + ri, y_off, 0.452), mat=m_rib, bevel=0.002)
        iso.add_cube(f"SkyFrame_{idx}", scale=(0.106, 0.080, 0.028), location=(0.095, y_off, 0.436), mat=m_dark, bevel=0.004)
        iso.add_cube(f"SkyGlass_{idx}", scale=(0.080, 0.056, 0.014), location=(0.095, y_off, 0.448), mat=m_sky if idx == 0 else m_sky_pulse, bevel=0.002)
        iso.add_cube(f"SkyMull_{idx}", scale=(0.006, 0.060, 0.016), location=(0.095, y_off, 0.449), mat=m_dark, bevel=0.001)
    bh.add_catwalk("SFCatwalk", (-0.004, 0.0, 0.434), length=0.22, width=0.028, rail_sides=("S",), m_grate=m_grate, m_dark=m_dark, m_rail=m_rib, rotation_z=math.pi * 0.5)

    # Tall stepped NE exhaust silo with bolted collar, orange bands, open bore & ladder
    bh.add_bolted_flange("SiloFoot", 0.080, 0.018, (0.04, 0.205, 0.285), m_dark, m_rib, bolts=8)
    bh.add_cyl("Silo", 0.072, 0.285, (0.04, 0.205, 0.415), m_rib, vertices=24)
    bh.add_torus("SiloBand", 0.074, 0.006, (0.04, 0.205, 0.495), m_dark, major_seg=24, minor_seg=6)
    bh.add_cyl("SiloCap", 0.076, 0.032, (0.04, 0.205, 0.562), m_orange, vertices=24)
    bh.add_cyl("SiloBore", 0.044, 0.018, (0.04, 0.205, 0.576), m_bore, vertices=20)
    bh.add_cyl("SiloPipe", 0.012, 0.175, (-0.042, 0.205, 0.470), m_dark, vertices=10)
    bh.add_ladder("SiloLadder", (0.114, 0.180, 0.295), (0.114, 0.180, 0.548), (0.0, 1.0, 0.0), width=0.022, rungs=8, mat=m_dark, rail_r=0.0026, rung_r=0.0018)

    # Side green-roofed hopper tank & flanged pipe
    bh.add_cyl("SideTank", 0.050, 0.118, (-0.238, -0.055, 0.295), m_rib, vertices=18)
    bh.add_cone("SideTankCap", 0.052, 0.014, 0.044, (-0.238, -0.055, 0.374), m_green, vertices=18)
    iso.add_tube_curve("SidePipe", [(-0.18, -0.155, 0.22), (-0.18, -0.18, 0.32), (-0.14, -0.16, 0.38)], 0.010, m_rib, resolution=5)

    # Subtle translucent steam wisps rising from SiloCap (kept well inside T=0)
    puffs = []
    for pi in range(3):
        pm, pmix = make_steam_material(f"mat_seed_f_steam_{pi}")
        pf = bh.add_sphere(f"SiloWisp_{pi}", 0.022, (0.04, 0.205, 0.590), pm, segments=10, rings=8)
        pf.visible_shadow = False
        puffs.append((pf, pmix, pi / 3.0))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        iso.set_input(bay_glow_bsdf, ("Emission Strength",), 1.4 + 1.5 * wave)
        bay_lt_d.energy = 0.12 + 0.22 * wave
        iso.set_input(sky_pulse_bsdf, ("Emission Strength",), 1.5 + 1.15 * (1.0 - wave))
        for pf, pmix, phase in puffs:
            ph = (t + phase) % 1.0
            sc = 0.65 + 0.85 * ph
            fade = math.sin(math.pi * ph)
            pf.location = (0.04 + 0.016 * ph, 0.205 + 0.010 * ph, 0.580 + 0.068 * ph)
            pf.scale = (sc, sc, sc * 0.70)
            pmix.inputs["Fac"].default_value = 0.25 * fade
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_seed_factory()
