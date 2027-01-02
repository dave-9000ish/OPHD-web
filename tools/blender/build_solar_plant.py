#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Solar Plant (solar_plant).

Matched faithfully to assets/ui/guide_structures/solar_plant.png:
  - Dark armored checkered square deck pad bordered by a bolted crimson power busbar
  - Detailed corner inverter/control box with glowing blue telemetry screen, louvers & side junctions
  - Circular recessed dark turbine plinth ringed with glowing molten-red radial vent slots behind
    vertical armor ribs + subtle warm red Cycles under-glow
  - Large beveled concave parabolic collector dish with radial mirror seams & glowing cyan focal ring
  - Tall crisp white-and-blue central receiver mast with 4 guy-wire struts & glowing amber collector tip
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bmesh
import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "solar_plant")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "solar_plant.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def make_deck_pad_material() -> bpy.types.Material:
    mat = bpy.data.materials.new(name="mat_solar_pad")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    chk = nt.nodes.new("ShaderNodeTexChecker")
    bump = nt.nodes.new("ShaderNodeBump")
    chk.inputs["Scale"].default_value = 8.0
    chk.inputs["Color1"].default_value = (0.048, 0.056, 0.072, 1.0)
    chk.inputs["Color2"].default_value = (0.145, 0.165, 0.195, 1.0)
    bump.inputs["Strength"].default_value = 0.12
    bump.inputs["Distance"].default_value = 0.008
    iso.set_input(bsdf, ("Metallic",), 0.36)
    iso.set_input(bsdf, ("Roughness",), 0.56)
    nt.links.new(tc.outputs["Object"], chk.inputs["Vector"])
    nt.links.new(chk.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(chk.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def build_parabolic_dish(
    m_dish: bpy.types.Material,
    m_rib: bpy.types.Material,
    m_seam: bpy.types.Material,
    base_z: float = 0.092,
) -> None:
    bm = bmesh.new()
    n_seg = 48
    n_rings = 10
    r_max = 0.348
    depth = 0.112
    rings = []
    for ri in range(n_rings):
        t = ri / (n_rings - 1)
        r = 0.032 + (r_max - 0.032) * t
        z = base_z + depth * (t * t)
        rings.append([bm.verts.new((math.cos(2.0 * math.pi * s / n_seg) * r, math.sin(2.0 * math.pi * s / n_seg) * r, z)) for s in range(n_seg)])
    for ri in range(n_rings - 1):
        for s in range(n_seg):
            sn = (s + 1) % n_seg
            bm.faces.new((rings[ri][s], rings[ri][sn], rings[ri + 1][sn], rings[ri + 1][s]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("ParabolicDishMesh")
    bm.to_mesh(mesh)
    bm.free()
    dish = bpy.data.objects.new("ParabolicDish", mesh)
    iso.link_obj(dish)
    iso.set_smooth(dish, split_angle_deg=35.0)
    dish.data.materials.append(m_dish)
    solid = dish.modifiers.new(name="Solidify", type="SOLIDIFY")
    solid.thickness = 0.012
    solid.offset = -1.0

    for i in range(8):
        ang = math.radians(i * 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        is_major = (i % 2 == 1)
        pts = [
            (ca * 0.095, sa * 0.095, base_z + 0.012),
            (ca * 0.220, sa * 0.220, base_z + 0.046),
            (ca * 0.342, sa * 0.342, base_z + depth + 0.002),
        ]
        iso.add_tube_curve(f"DishRib_{i}", pts, bevel_depth=0.009 if is_major else 0.0036, mat=m_rib if is_major else m_seam, resolution=4)


def build_solar_plant() -> dict:
    m_pad = make_deck_pad_material()
    m_concrete = iso.make_metal_material("mat_plant_conc", (0.19, 0.20, 0.16), metallic=0.04, roughness=0.86, noise_scale=52.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_dark = iso.make_metal_material("mat_plant_dark", (0.055, 0.065, 0.082), metallic=0.52, roughness=0.52, noise_scale=46.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_dish = iso.make_metal_material("mat_dish_mirror", (0.48, 0.59, 0.72), metallic=0.64, roughness=0.22, noise_scale=64.0, bump_strength=0.04, color_var=0.08)
    m_seam = iso.make_metal_material("mat_dish_seam", (0.14, 0.19, 0.26), metallic=0.55, roughness=0.38, noise_scale=52.0, bump_strength=0.06)
    m_rib = iso.make_metal_material("mat_dish_olive", (0.30, 0.34, 0.25), metallic=0.44, roughness=0.44, noise_scale=48.0, bump_strength=0.10, color_var=0.14)
    m_red = iso.make_metal_material("mat_conduit_red", (0.64, 0.032, 0.024), metallic=0.28, roughness=0.40, noise_scale=42.0, bump_strength=0.08, color_var=0.10)
    m_spire = iso.make_metal_material("mat_spire_white", (0.78, 0.84, 0.90), metallic=0.42, roughness=0.28, noise_scale=56.0, bump_strength=0.04)
    m_blue_band = iso.make_metal_material("mat_spire_blue", (0.05, 0.24, 0.62), metallic=0.36, roughness=0.34, noise_scale=48.0, bump_strength=0.04)
    m_ring_glow, ring_glow_bsdf = iso.make_emissive_material("mat_focal_ring", (0.36, 0.86, 1.0), strength=3.0)
    m_thermal, thermal_bsdf = iso.make_emissive_material("mat_thermal_red", (1.0, 0.018, 0.004), strength=2.2)
    m_amber, amber_bsdf = iso.make_emissive_material("mat_collector_amber", (1.0, 0.42, 0.04), strength=2.6)
    m_led, led_bsdf = iso.make_emissive_material("mat_box_blue", (0.10, 0.62, 1.0), strength=2.2)

    # 1. Armored checkered square pad on concrete apron + bolted crimson perimeter busbar
    iso.add_cube("PadFoot", scale=(0.915, 0.915, 0.010), location=(0.0, 0.0, 0.005), mat=m_concrete, bevel=0.002)
    iso.add_cube("FoundationPad", scale=(0.86, 0.86, 0.020), location=(0.0, 0.0, 0.012), mat=m_pad, bevel=0.003)

    r_bus = 0.402
    for side_idx, (a, b) in enumerate((
        ((-r_bus, -r_bus, 0.026), (r_bus, -r_bus, 0.026)),
        ((r_bus, -r_bus, 0.026), (r_bus, r_bus, 0.026)),
        ((r_bus, r_bus, 0.026), (-r_bus, r_bus, 0.026)),
        ((-r_bus, r_bus, 0.026), (-r_bus, -r_bus, 0.026)),
    )):
        iso.add_tube_curve(f"RedBus_{side_idx}", [a, b], bevel_depth=0.0125, mat=m_red, resolution=5)
    # Bolted corner clamps on the red busbar
    for cx_s in (-r_bus, r_bus):
        for cy_s in (-r_bus, r_bus):
            bh.add_bolted_flange(f"BusCorner_{cx_s:+.2f}_{cy_s:+.2f}", 0.024, 0.018, (cx_s, cy_s, 0.024), m_dark, m_spire, bolts=4)

    for idx, (px, py, rot_z) in enumerate((
        (-0.455, -0.18, 0.0), (0.455, -0.18, 0.0), (-0.455, 0.18, 0.0),
        (0.455, 0.18, 0.0), (-0.18, -0.455, math.pi / 2.0), (0.18, -0.455, math.pi / 2.0),
    )):
        bh.add_cyl(f"BusCoupler_{idx}", 0.018, 0.056, (px, py, 0.020), m_dark, rotation=(0.0, math.pi / 2.0, rot_z), vertices=14)

    # Detailed SW inverter/control box with glowing blue screen, side louvers & pipe taps
    bx, by = -0.125, -0.365
    iso.add_cube("CombinerBox", scale=(0.098, 0.076, 0.068), location=(bx, by, 0.044), mat=m_dark, bevel=0.004)
    iso.add_cube("CombinerBezel", scale=(0.068, 0.050, 0.008), location=(bx, by, 0.079), mat=m_rib, bevel=0.001)
    iso.add_cube("CombinerScreen", scale=(0.056, 0.038, 0.007), location=(bx, by, 0.082), mat=m_led, bevel=0.001)
    for li in range(3):
        iso.add_cube(f"CombLouver_{li}", scale=(0.058, 0.008, 0.006), location=(bx, by - 0.040, 0.028 + li * 0.014), mat=m_spire, bevel=0.001)
    bh.add_rigid_pipe_segment("CombTap", (bx + 0.048, by, 0.028), (bx + 0.090, by, 0.028), 0.009, m_red, vertices=8)

    # 3. Circular dark turbine plinth + recessed molten-red vent slots + vertical armor ribs + red underglow
    bh.add_cyl("CollectorDrum", 0.228, 0.084, (0.0, 0.0, 0.058), m_dark, vertices=36)
    iso.add_torus("DrumLip", major_radius=0.232, minor_radius=0.011, location=(0.0, 0.0, 0.094), major_segments=36, minor_segments=10, mat=m_dark)
    for i in range(14):
        ang = math.radians(i * (360.0 / 14.0))
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"ThermalSlot_{i}", scale=(0.014, 0.032, 0.014), location=(ca * 0.228, sa * 0.228, 0.062), rotation=(0.0, 0.0, ang), mat=m_thermal, bevel=0.001)
        iso.add_cube(f"DrumRib_{i}", scale=(0.018, 0.010, 0.066), location=(ca * 0.234, sa * 0.234, 0.058), rotation=(0.0, 0.0, ang), mat=m_rib, bevel=0.001)
    th_d = bpy.data.lights.new("ThermalRedSpill", type="POINT")
    th_d.color = (1.0, 0.04, 0.008)
    th_d.energy = 0.12
    th_d.shadow_soft_size = 0.06
    th_l = bpy.data.objects.new("ThermalRedSpill", th_d)
    th_l.location = (0.14, -0.26, 0.055)
    iso.link_obj(th_l)

    # 4. Large concave parabolic collector dish + glowing cyan focal ring + bolted center hub
    build_parabolic_dish(m_dish, m_rib, m_seam, base_z=0.092)
    iso.add_torus("DishRim", major_radius=0.348, minor_radius=0.011, location=(0.0, 0.0, 0.204), major_segments=48, minor_segments=10, mat=m_dark)
    iso.add_torus("FocalRing", major_radius=0.098, minor_radius=0.013, location=(0.0, 0.0, 0.112), major_segments=36, minor_segments=10, mat=m_ring_glow)
    iso.add_torus("FocalRingInner", major_radius=0.054, minor_radius=0.009, location=(0.0, 0.0, 0.106), major_segments=28, minor_segments=8, mat=m_dark)
    shimmer_ring = bh.add_torus("FocalShimmer", 0.115, 0.006, (0.0, 0.0, 0.130), m_ring_glow, major_seg=32, minor_seg=6)
    fc_d = bpy.data.lights.new("FocalCyanLight", type="POINT")
    fc_d.color = (0.28, 0.80, 1.0)
    fc_d.energy = 0.42
    fc_d.shadow_soft_size = 0.06
    fc_l = bpy.data.objects.new("FocalCyanLight", fc_d)
    fc_l.location = (0.0, 0.0, 0.155)
    iso.link_obj(fc_l)

    # 5. Tall crisp white-and-blue central receiver mast with 4 guy-wire struts & amber tip
    bh.add_bolted_flange("FocalBase", 0.036, 0.026, (0.0, 0.0, 0.114), m_dark, m_spire, bolts=6)
    bh.add_cyl("FocalMast", 0.015, 0.256, (0.0, 0.0, 0.238), m_spire, vertices=18)
    for bz in (0.185, 0.255, 0.312):
        bh.add_cyl(f"MastBlueBand_{bz:.3f}", 0.0175, 0.020, (0.0, 0.0, bz), m_blue_band, vertices=18)
    bh.add_cyl("FocalCollar", 0.026, 0.018, (0.0, 0.0, 0.342), m_ring_glow, vertices=18)
    bh.add_cyl("FocalTip", 0.018, 0.026, (0.0, 0.0, 0.364), m_amber, vertices=18)
    bh.add_cyl("FocalNeedle", 0.004, 0.034, (0.0, 0.0, 0.392), m_spire, vertices=10)

    for i in range(4):
        ang = math.radians(i * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        bh.add_rigid_pipe_segment(
            f"GuyStrut_{i}",
            (ca * 0.336, sa * 0.336, 0.202),
            (ca * 0.018, sa * 0.018, 0.342),
            0.0042, m_spire, vertices=6,
        )

    return {
        "ring_glow_bsdf": ring_glow_bsdf,
        "thermal_bsdf": thermal_bsdf,
        "amber_bsdf": amber_bsdf,
        "led_bsdf": led_bsdf,
        "thermal_light": th_d,
        "focal_light": fc_d,
        "shimmer_ring": shimmer_ring,
    }


def main() -> int:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    anim = build_solar_plant()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wave2 = 0.5 + 0.5 * math.sin(4.0 * math.pi * t + 0.8)
        iso.set_input(anim["ring_glow_bsdf"], ("Emission Strength",), 1.8 + 1.6 * wave)
        iso.set_input(anim["thermal_bsdf"], ("Emission Strength",), 1.55 + 1.0 * (1.0 - wave))
        iso.set_input(anim["amber_bsdf"], ("Emission Strength",), 1.85 + 1.15 * wave)
        iso.set_input(anim["led_bsdf"], ("Emission Strength",), 1.4 + 1.3 * wave2)
        anim["focal_light"].energy = 0.30 + 0.24 * wave
        anim["thermal_light"].energy = 0.09 + 0.06 * (1.0 - wave)
        sr_scale = 0.90 + 1.45 * t
        anim["shimmer_ring"].scale = (sr_scale, sr_scale, 1.0)
        anim["shimmer_ring"].location = (0.0, 0.0, 0.122 + 0.045 * t)
        out_path = FRAMES_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {FRAMES_DIR}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
