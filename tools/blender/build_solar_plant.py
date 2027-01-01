#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Solar Plant (solar_plant).

Matched against assets/ui/guide_structures/solar_plant.png and data/structures/solar_plant.png:
  - Dark charcoal tiled deck framed by crimson perimeter bus rails and dark protruding pipe couplers
  - Obsidian collector drum under the dish with recessed crimson-red thermal exhaust vents
  - Wide metallic silver-blue parabolic concentrator dish with radial seams and 4 slim olive cross-ribs
  - Intense glowing icy-cyan focal ring and slender silver-white receiver spire with small amber tip
  - 4 razor-thin taut silver guy struts + compact dark SW control terminal with glowing blue display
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

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "solar_plant")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "solar_plant.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def make_deck_pad_material() -> bpy.types.Material:
    """Dark charcoal-slate gridded foundation pad (subtle contrast matching guide_structures/solar_plant.png)."""
    mat = bpy.data.materials.new(name="mat_solar_pad")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    chk = nt.nodes.new("ShaderNodeTexChecker")
    chk.inputs["Scale"].default_value = 8.0
    chk.inputs["Color1"].default_value = (0.055, 0.065, 0.085, 1.0)
    chk.inputs["Color2"].default_value = (0.125, 0.145, 0.175, 1.0)
    iso.set_input(bsdf, ("Metallic",), 0.42)
    iso.set_input(bsdf, ("Roughness",), 0.52)
    nt.links.new(tc.outputs["Object"], chk.inputs["Vector"])
    nt.links.new(chk.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def build_parabolic_dish(
    m_dish: bpy.types.Material,
    m_rib: bpy.types.Material,
    m_seam: bpy.types.Material,
    base_z: float = 0.090,
) -> None:
    """Create a wide silver-blue parabolic concentrator dish with radial panel ribs."""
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
        row = []
        for s in range(n_seg):
            ang = 2.0 * math.pi * s / n_seg
            row.append(bm.verts.new((math.cos(ang) * r, math.sin(ang) * r, z)))
        rings.append(row)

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

    # 8 radial mirror panel seams + 4 olive structural sector ribs
    for i in range(8):
        ang = math.radians(i * 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        is_major = (i % 2 == 1)
        pts = [
            (ca * 0.095, sa * 0.095, base_z + 0.012),
            (ca * 0.220, sa * 0.220, base_z + 0.046),
            (ca * 0.342, sa * 0.342, base_z + depth + 0.002),
        ]
        iso.add_tube_curve(
            f"DishRib_{i}",
            pts,
            bevel_depth=0.0085 if is_major else 0.0035,
            mat=m_rib if is_major else m_seam,
            resolution=4,
        )


def build_solar_plant() -> None:
    m_pad = make_deck_pad_material()
    m_dark = iso.make_metal_material(
        "mat_plant_dark", (0.06, 0.07, 0.09), metallic=0.52, roughness=0.52, noise_scale=46.0, bump_strength=0.14
    )
    m_dish = iso.make_metal_material(
        "mat_dish_mirror", (0.40, 0.52, 0.66), metallic=0.66, roughness=0.24, noise_scale=64.0, bump_strength=0.04
    )
    m_seam = iso.make_metal_material(
        "mat_dish_seam", (0.16, 0.21, 0.28), metallic=0.55, roughness=0.38, noise_scale=52.0, bump_strength=0.06
    )
    m_rib = iso.make_metal_material(
        "mat_dish_olive", (0.30, 0.34, 0.26), metallic=0.44, roughness=0.44, noise_scale=48.0, bump_strength=0.08
    )
    m_red = iso.make_metal_material(
        "mat_conduit_red", (0.58, 0.05, 0.05), metallic=0.34, roughness=0.44, noise_scale=38.0, bump_strength=0.08
    )
    m_spire = iso.make_metal_material(
        "mat_spire_white", (0.76, 0.82, 0.88), metallic=0.62, roughness=0.26, noise_scale=60.0, bump_strength=0.04
    )
    m_ring_glow, _ = iso.make_emissive_material("mat_focal_ring", (0.38, 0.84, 1.0), strength=2.8)
    m_thermal, _ = iso.make_emissive_material("mat_thermal_red", (1.0, 0.08, 0.02), strength=2.4)
    m_amber, _ = iso.make_emissive_material("mat_collector_amber", (1.0, 0.42, 0.05), strength=2.5)
    m_led, _ = iso.make_emissive_material("mat_box_blue", (0.10, 0.60, 1.0), strength=2.2)

    # 1. Dark tiled foundation platform with beveled rim
    iso.add_cube("FoundationPad", scale=(0.86, 0.86, 0.020), location=(0.0, 0.0, 0.010), mat=m_pad, bevel=0.003)
    iso.add_cube("PadRim", scale=(0.90, 0.90, 0.010), location=(0.0, 0.0, 0.005), mat=m_dark, bevel=0.002)

    # 2. Crimson perimeter power bus + dark structural pipe couplers on edges
    r_bus = 0.402
    for side_idx, (a, b) in enumerate((
        ((-r_bus, -r_bus, 0.024), (r_bus, -r_bus, 0.024)),
        ((r_bus, -r_bus, 0.024), (r_bus, r_bus, 0.024)),
        ((r_bus, r_bus, 0.024), (-r_bus, r_bus, 0.024)),
        ((-r_bus, r_bus, 0.024), (-r_bus, -r_bus, 0.024)),
    )):
        iso.add_tube_curve(f"RedBus_{side_idx}", [a, b], bevel_depth=0.012, mat=m_red, resolution=5)

    for idx, (px, py, rot_z) in enumerate((
        (-0.455, -0.18, 0.0),
        (0.455, -0.18, 0.0),
        (-0.455, 0.18, 0.0),
        (0.455, 0.18, 0.0),
        (-0.18, -0.455, math.pi / 2.0),
        (0.18, -0.455, math.pi / 2.0),
    )):
        iso.add_cylinder(
            f"BusCoupler_{idx}",
            radius=0.018,
            depth=0.056,
            location=(px, py, 0.020),
            rotation=(0.0, math.pi / 2.0, rot_z),
            vertices=14,
            mat=m_dark,
        )

    # SW control/combiner unit with blue display panels
    iso.add_cube("CombinerBox", scale=(0.092, 0.072, 0.064), location=(-0.12, -0.365, 0.042), mat=m_dark, bevel=0.003)
    iso.add_cube("CombinerTop", scale=(0.060, 0.042, 0.007), location=(-0.12, -0.365, 0.076), mat=m_led, bevel=0.001)

    # 3. Obsidian collector drum under the dish with recessed crimson-red thermal exhaust slots
    iso.add_cylinder("CollectorDrum", radius=0.228, depth=0.084, location=(0.0, 0.0, 0.056), vertices=36, mat=m_dark)
    iso.add_torus("DrumLip", major_radius=0.232, minor_radius=0.010, location=(0.0, 0.0, 0.092), major_segments=36, minor_segments=10, mat=m_dark)
    for i in range(14):
        ang = math.radians(i * (360.0 / 14.0))
        iso.add_cube(
            f"ThermalSlot_{i}",
            scale=(0.030, 0.014, 0.013),
            location=(math.cos(ang) * 0.228, math.sin(ang) * 0.228, 0.062),
            rotation=(0.0, 0.0, ang + math.pi / 2.0),
            mat=m_thermal,
            bevel=0.001,
        )

    # 4. Wide silver-blue parabolic concentrator dish + crisp glowing cyan focal ring
    build_parabolic_dish(m_dish, m_rib, m_seam, base_z=0.090)
    iso.add_torus("DishRim", major_radius=0.348, minor_radius=0.010, location=(0.0, 0.0, 0.202), major_segments=48, minor_segments=10, mat=m_dark)
    iso.add_torus("FocalRing", major_radius=0.098, minor_radius=0.013, location=(0.0, 0.0, 0.110), major_segments=36, minor_segments=10, mat=m_ring_glow)
    iso.add_torus("FocalRingInner", major_radius=0.052, minor_radius=0.008, location=(0.0, 0.0, 0.104), major_segments=28, minor_segments=8, mat=m_dark)

    # 5. Slender white-silver focal spire + small crisp amber collector tip (matches guide_structures/solar_plant.png!)
    iso.add_cylinder("FocalBase", radius=0.030, depth=0.032, location=(0.0, 0.0, 0.114), vertices=18, mat=m_dark)
    iso.add_cylinder("FocalMast", radius=0.014, depth=0.258, location=(0.0, 0.0, 0.236), vertices=18, mat=m_spire)
    iso.add_cylinder("FocalCollar", radius=0.024, depth=0.018, location=(0.0, 0.0, 0.340), vertices=18, mat=m_ring_glow)
    # Sleek small tapered amber beacon tip + thin antenna needle
    iso.add_cylinder("FocalTip", radius=0.017, depth=0.024, location=(0.0, 0.0, 0.362), vertices=18, mat=m_amber)
    iso.add_cylinder("FocalNeedle", radius=0.004, depth=0.034, location=(0.0, 0.0, 0.390), vertices=10, mat=m_spire)

    # 4 razor-thin taut silver guy struts from dish rim to receiver collar
    for i in range(4):
        ang = math.radians(i * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_tube_curve(
            f"GuyStrut_{i}",
            [
                (ca * 0.336, sa * 0.336, 0.200),
                (ca * 0.018, sa * 0.018, 0.342),
            ],
            bevel_depth=0.004,
            mat=m_spire,
            resolution=4,
        )


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_solar_plant()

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
