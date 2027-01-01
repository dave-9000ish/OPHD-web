#!/usr/bin/env python3
"""Calibrated 128x55 isometric Blender 4.0 build for the OutpostHD Agridome.

Builds the geodesic glass agriculture dome inspired by sprite_examples/agriculture_dome.png
inside the exact 1x1 world-tile rig (tools/blender/iso_studio.py):
  - Geodesic glass shell (shadowless thin glass) + wireframe dark gunmetal truss
  - 3-tier interior spiral hydroponic terrace packed with 3-tone leafy foliage tufts
  - Central slatted UV grow-light core tower with gentle upward travelling wave
  - Rotating internal twin irrigation/grow-lamp gantry
  - 4 pixel-flush tube stubs with glowing blue airlock collars
  - Weathered olive-green perimeter nutrient tanks and piping

Run headless via GemCAD `blender_studio_render` or directly:
  blender --background --python tools/blender/build_agridome.py
"""

from __future__ import annotations

import math
import os
import random
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso

REPO_ROOT = SCRIPT_DIR.parent.parent
DEFAULT_FRAMES_DIR = REPO_ROOT / ".build" / "blender_frames" / "agridome"
DEFAULT_BLEND_OUT = SCRIPT_DIR / "agridome.blend"

FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(DEFAULT_FRAMES_DIR)))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(DEFAULT_BLEND_OUT)))

NUM_FRAMES = 12
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44

DOME_CENTER_Z = 0.215
DOME_RADIUS = 0.405
DOME_CUT_Z = 0.038


def dome_inner_radius(z: float, margin: float = 0.025) -> float:
    dz = z - DOME_CENTER_Z
    val = max(0.005, (DOME_RADIUS - margin) ** 2 - dz * dz)
    return math.sqrt(val)


def make_arch_glass_material(name: str = "mat_dome_glass") -> bpy.types.Material:
    """Thin architectural glass mixing transparent tint with subtle facing Fresnel reflection."""
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    mix = nt.nodes.new("ShaderNodeMixShader")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    glossy = nt.nodes.new("ShaderNodeBsdfGlossy")
    lw = nt.nodes.new("ShaderNodeLayerWeight")
    ramp = nt.nodes.new("ShaderNodeValToRGB")

    transp.inputs["Color"].default_value = (0.86, 0.92, 0.94, 1.0)
    glossy.inputs["Color"].default_value = (0.96, 0.99, 1.0, 1.0)
    glossy.inputs["Roughness"].default_value = 0.06
    lw.inputs["Blend"].default_value = 0.20

    ramp.color_ramp.elements[0].position = 0.0
    ramp.color_ramp.elements[0].color = (0.06, 0.06, 0.06, 1.0)
    ramp.color_ramp.elements[1].position = 1.0
    ramp.color_ramp.elements[1].color = (0.42, 0.42, 0.42, 1.0)

    nt.links.new(lw.outputs["Facing"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mix.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(glossy.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat


def _clip_above_z(obj: bpy.types.Object, z_min: float = 0.0) -> None:
    for v in obj.data.vertices:
        wc = obj.matrix_world @ v.co
        if wc.z < z_min:
            wc.z = z_min
            v.co = obj.matrix_world.inverted() @ wc


def build_spiral_terrace(
    mat_concrete: bpy.types.Material,
    mat_soil: bpy.types.Material,
    leaf_mats: list[bpy.types.Material],
) -> None:
    """Create the 3-tier helical hydroponic concrete ramp, recessed soil bed, and foliage tufts."""
    steps = 112
    turns = 2.65
    z_start = 0.062
    z_end = 0.468
    theta_start = math.radians(-115.0)
    slab_h = 0.018
    lip_h = 0.010
    lip_w = 0.011

    bm_conc = bmesh.new()
    bm_soil = bmesh.new()

    ring_conc = []
    ring_soil = []
    for i in range(steps + 1):
        t = i / steps
        ang = theta_start + t * turns * 2.0 * math.pi
        z = z_start + t * (z_end - z_start)
        r_out = dome_inner_radius(z, margin=0.032)
        trough_w = min(0.125, max(0.055, r_out - 0.105))
        r_in = max(0.095, r_out - trough_w)
        ca, sa = math.cos(ang), math.sin(ang)

        # Concrete cross-section: outer lip + bottom slab + inner rim (counter-clockwise)
        pts_c = [
            (r_in, z - slab_h),
            (r_out, z - slab_h),
            (r_out, z + lip_h),
            (r_out - lip_w, z + lip_h),
            (r_out - lip_w, z),
            (r_in + 0.008, z),
            (r_in + 0.008, z + 0.010),
            (r_in, z + 0.010),
        ]
        verts_c = [bm_conc.verts.new((ca * r, sa * r, pz)) for (r, pz) in pts_c]
        ring_conc.append(verts_c)

        # Recessed soil bed ribbon inside the concrete trough
        v_s0 = bm_soil.verts.new((ca * (r_in + 0.010), sa * (r_in + 0.010), z + 0.004))
        v_s1 = bm_soil.verts.new((ca * (r_out - lip_w - 0.002), sa * (r_out - lip_w - 0.002), z + 0.004))
        ring_soil.append((v_s0, v_s1))

    n_prof = len(ring_conc[0])
    for i in range(steps):
        a = ring_conc[i]
        b = ring_conc[i + 1]
        for k in range(n_prof):
            k2 = (k + 1) % n_prof
            bm_conc.faces.new((a[k], a[k2], b[k2], b[k]))
        s0, s1 = ring_soil[i]
        t0, t1 = ring_soil[i + 1]
        bm_soil.faces.new((s0, s1, t1, t0))

    bmesh.ops.recalc_face_normals(bm_conc, faces=bm_conc.faces[:])
    bmesh.ops.recalc_face_normals(bm_soil, faces=bm_soil.faces[:])

    mesh_c = bpy.data.meshes.new("SpiralConcreteMesh")
    bm_conc.to_mesh(mesh_c)
    bm_conc.free()
    obj_c = bpy.data.objects.new("SpiralConcrete", mesh_c)
    iso.link_obj(obj_c)
    obj_c.data.materials.append(mat_concrete)
    iso.set_smooth(obj_c, split_angle_deg=38.0)

    mesh_s = bpy.data.meshes.new("SpiralSoilMesh")
    bm_soil.to_mesh(mesh_s)
    bm_soil.free()
    obj_s = bpy.data.objects.new("SpiralSoil", mesh_s)
    iso.link_obj(obj_s)
    obj_s.data.materials.append(mat_soil)

    # Dense seeded leafy tufts merged into 3 meshes by material for fast Cycles rendering
    rng = random.Random(42)
    leaf_bms = [bmesh.new() for _ in leaf_mats]
    num_tufts = 680
    for _ in range(num_tufts):
        t = rng.uniform(0.01, 0.99)
        ang = theta_start + t * turns * 2.0 * math.pi + rng.uniform(-0.04, 0.04)
        z = z_start + t * (z_end - z_start)
        r_out = dome_inner_radius(z, margin=0.036)
        trough_w = min(0.125, max(0.055, r_out - 0.105))
        r_in = max(0.095, r_out - trough_w)
        r_lo = r_in + 0.014
        r_hi = max(r_lo + 0.005, r_out - lip_w - 0.010)
        r = rng.uniform(r_lo, r_hi)
        rad = rng.uniform(0.020, 0.036)
        squash_z = rng.uniform(0.68, 1.02)
        tz = z + rad * squash_z * 0.56 + rng.uniform(0.0, 0.010)

        # Keep every tuft strictly inside the geodesic dome shell
        max_r_here = dome_inner_radius(tz, margin=0.022)
        if r + rad > max_r_here:
            r = max(r_lo, max_r_here - rad - 0.004)
        if r + rad > max_r_here:
            continue

        cx, cy = math.cos(ang) * r, math.sin(ang) * r
        bm = leaf_bms[rng.randrange(len(leaf_bms))]
        xf = Matrix.Translation((cx, cy, tz)) @ Matrix.Diagonal((rad, rad, rad * squash_z, 1.0))
        bmesh.ops.create_icosphere(bm, subdivisions=1, radius=1.0, matrix=xf)

    for idx, (bm, mat) in enumerate(zip(leaf_bms, leaf_mats)):
        mesh = bpy.data.meshes.new(f"FoliageMesh_{idx}")
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(f"FoliageCluster_{idx}", mesh)
        iso.link_obj(obj)
        obj.data.materials.append(mat)


def build_geodesic_dome(mat_glass: bpy.types.Material, mat_truss: bpy.types.Material) -> None:
    """Create a clean bisected icosphere dome split into shadowless glass + cast-shadow truss."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=3, radius=DOME_RADIUS)
    bmesh.ops.translate(bm, verts=bm.verts[:], vec=(0.0, 0.0, DOME_CENTER_Z))
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    bmesh.ops.bisect_plane(
        bm,
        geom=geom,
        plane_co=(0.0, 0.0, DOME_CUT_Z),
        plane_no=(0.0, 0.0, 1.0),
        clear_inner=True,
    )
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0005)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

    glass_mesh = bpy.data.meshes.new("DomeGlassMesh")
    bm.to_mesh(glass_mesh)
    bm.free()

    glass_obj = bpy.data.objects.new("DomeGlass", glass_mesh)
    iso.link_obj(glass_obj)
    glass_obj.data.materials.append(mat_glass)
    for poly in glass_obj.data.polygons:
        poly.use_smooth = True
    # Shadowless glass lets direct sunlight light up the interior spiral crops
    glass_obj.visible_shadow = False

    truss_mesh = glass_mesh.copy()
    truss_mesh.name = "DomeTrussMesh"
    truss_obj = bpy.data.objects.new("DomeTruss", truss_mesh)
    iso.link_obj(truss_obj)
    truss_obj.data.materials.clear()
    truss_obj.data.materials.append(mat_truss)
    truss_obj.location = (0.0, 0.0, DOME_CENTER_Z)
    for v in truss_obj.data.vertices:
        v.co.z -= DOME_CENTER_Z
    truss_obj.scale = (1.005, 1.005, 1.005)
    wf = truss_obj.modifiers.new(name="Wireframe", type="WIREFRAME")
    wf.thickness = 0.0062
    wf.use_even_offset = True
    wf.use_boundary = True


def add_perimeter_tanks(
    mat_tank: bpy.types.Material,
    mat_dark: bpy.types.Material,
    mat_steel: bpy.types.Material,
) -> None:
    """Add compact weathered olive-green nutrient tanks and intake pipes within r <= 0.435."""
    # Helper to build a vertical cylinder tank with top/bottom dark rim bands and cap
    def make_tank(name: str, x: float, y: float, r: float, h: float) -> None:
        iso.add_cylinder(
            name, radius=r, depth=h, location=(x, y, h * 0.5), vertices=20, mat=mat_tank
        )
        for band_z in (0.010, h * 0.5, h - 0.008):
            iso.add_cylinder(
                f"{name}_Band_{band_z:.3f}",
                radius=r * 1.07,
                depth=0.008,
                location=(x, y, band_z),
                vertices=20,
                mat=mat_dark,
            )
        iso.add_cylinder(
            f"{name}_Cap",
            radius=r * 0.65,
            depth=0.014,
            location=(x, y, h + 0.005),
            vertices=16,
            mat=mat_steel,
        )

    # Front South (-45 deg, between SW & SE stubs): twin compact vertical tanks + plinth pipe
    s_ang = math.radians(-45.0)
    ca_s, sa_s = math.cos(s_ang), math.sin(s_ang)
    for idx, off in enumerate((-0.028, 0.028)):
        tx = ca_s * 0.402 - sa_s * off
        ty = sa_s * 0.402 + ca_s * off
        make_tank(f"TankSouth_{idx}", tx, ty, r=0.022, h=0.072)
        iso.add_tube_curve(
            f"PipeSouth_{idx}",
            [(tx, ty, 0.082), (ca_s * 0.378 - sa_s * off, sa_s * 0.378 + ca_s * off, 0.095), (ca_s * 0.352 - sa_s * off, sa_s * 0.352 + ca_s * off, 0.040)],
            bevel_depth=0.006,
            mat=mat_steel,
            resolution=4,
        )
    # Short horizontal connecting manifold pipe toward SE stub
    iso.add_tube_curve(
        "PipeSouthManifold",
        [(ca_s * 0.398 + sa_s * 0.055, sa_s * 0.398 - ca_s * 0.055, 0.022), (0.372, -0.175, 0.022), (0.372, -0.095, 0.022)],
        bevel_depth=0.007,
        mat=mat_steel,
        resolution=4,
    )

    # West (225 deg, screen-left) & East (45 deg, screen-right): single medium tanks
    for label, deg in (("West", 225.0), ("East", 45.0)):
        ang = math.radians(deg)
        ca, sa = math.cos(ang), math.sin(ang)
        tx, ty = ca * 0.402, sa * 0.402
        make_tank(f"Tank{label}", tx, ty, r=0.032, h=0.095)
        iso.add_tube_curve(
            f"Pipe{label}",
            [(tx, ty, 0.106), (ca * 0.372, sa * 0.372, 0.122), (ca * 0.342, sa * 0.342, 0.044)],
            bevel_depth=0.007,
            mat=mat_steel,
            resolution=4,
        )


def build_agridome() -> dict:
    """Build the complete Agridome scene and return handles for animated elements."""
    m_truss = iso.make_metal_material(
        "mat_dome_truss", (0.075, 0.085, 0.098), metallic=0.50, roughness=0.50, noise_scale=46.0, bump_strength=0.14
    )
    m_steel = iso.make_metal_material(
        "mat_steel_mid", (0.26, 0.32, 0.39), metallic=0.50, roughness=0.52, noise_scale=40.0, bump_strength=0.14
    )
    m_dark = iso.make_metal_material(
        "mat_hull_dark", (0.065, 0.076, 0.094), metallic=0.42, roughness=0.58, noise_scale=46.0, bump_strength=0.16
    )
    m_tank = iso.make_metal_material(
        "mat_tank_olive", (0.17, 0.24, 0.19), metallic=0.35, roughness=0.62, noise_scale=44.0, bump_strength=0.16
    )
    m_concrete = iso.make_metal_material(
        "mat_concrete_terrace", (0.58, 0.61, 0.58), metallic=0.05, roughness=0.78, noise_scale=52.0, bump_strength=0.10, color_var=0.10
    )
    m_soil = iso.make_metal_material(
        "mat_soil_bed", (0.16, 0.09, 0.05), metallic=0.0, roughness=0.90, noise_scale=60.0, bump_strength=0.22, color_var=0.20
    )
    m_leaf_dark = iso.make_metal_material(
        "mat_leaf_dark", (0.09, 0.28, 0.04), metallic=0.0, roughness=0.82, noise_scale=65.0, bump_strength=0.24, color_var=0.24, ao_factor=0.55
    )
    m_leaf_mid = iso.make_metal_material(
        "mat_leaf_mid", (0.18, 0.44, 0.06), metallic=0.0, roughness=0.82, noise_scale=65.0, bump_strength=0.24, color_var=0.24, ao_factor=0.55
    )
    m_leaf_bright = iso.make_metal_material(
        "mat_leaf_bright", (0.30, 0.56, 0.09), metallic=0.0, roughness=0.82, noise_scale=65.0, bump_strength=0.24, color_var=0.24, ao_factor=0.55
    )
    m_glass = make_arch_glass_material()

    m_win, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.6)
    m_collar, bsdf_collar = iso.make_emissive_material("mat_airlock_blue", (0.08, 0.52, 1.0), strength=1.8)
    m_arm_glow, bsdf_arm_glow = iso.make_emissive_material("mat_arm_glow", (0.80, 0.92, 1.0), strength=2.2)

    core_mats: list[bpy.types.Material] = []
    core_bsdfs: list[bpy.types.Node] = []
    for i in range(4):
        cm, cbsdf = iso.make_emissive_material(f"mat_uv_core_{i}", (0.76, 0.88, 1.0), strength=1.6)
        core_mats.append(cm)
        core_bsdfs.append(cbsdf)

    # 1. Base plinth ring + warm interior sub-floor
    iso.add_cylinder("BasePlinth", radius=0.370, depth=0.044, location=(0.0, 0.0, 0.022), vertices=32, mat=m_truss)
    iso.add_cylinder("InteriorFloor", radius=0.352, depth=0.012, location=(0.0, 0.0, 0.032), vertices=32, mat=m_soil)
    for i in range(16):
        ang = math.radians(i * 22.5)
        iso.add_cube(
            f"PlinthRib_{i}",
            scale=(0.018, 0.026, 0.048),
            location=(math.cos(ang) * 0.368, math.sin(ang) * 0.368, 0.024),
            rotation=(0.0, 0.0, ang),
            mat=m_dark,
            bevel=0.002,
        )

    # 2. Four pixel-flush tube stubs + glowing blue airlock collar rings
    iso.add_standard_tube_stubs(
        m_steel, m_dark, m_win, axes=("NW", "NE", "SW", "SE"), start_r=0.30, end_r=0.495
    )
    for axis_name, ang_deg in (("SE", 0.0), ("NE", 90.0), ("NW", 180.0), ("SW", 270.0)):
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        collar = iso.add_cylinder(
            f"AirlockCollar_{axis_name}",
            radius=0.083,
            depth=0.022,
            location=(ca * 0.365, sa * 0.365, iso.TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=24,
            mat=m_collar,
        )
        _clip_above_z(collar, 0.0)
        trim = iso.add_cylinder(
            f"AirlockTrim_{axis_name}",
            radius=0.088,
            depth=0.009,
            location=(ca * 0.376, sa * 0.376, iso.TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=24,
            mat=m_dark,
        )
        _clip_above_z(trim, 0.0)

    # 3. External perimeter olive-green nutrient tanks & pipes
    add_perimeter_tanks(m_tank, m_dark, m_steel)

    # 4. 3-tier interior spiral hydroponic terrace + leafy tufts
    build_spiral_terrace(m_concrete, m_soil, [m_leaf_dark, m_leaf_mid, m_leaf_bright])

    # 5. Central slatted UV grow-light core tower (z = 0.03..0.562)
    seg_h = 0.128
    for i in range(4):
        z_mid = 0.038 + seg_h * (i + 0.5)
        iso.add_cylinder(
            f"CoreUV_{i}", radius=0.043, depth=seg_h - 0.004, location=(0.0, 0.0, z_mid), vertices=24, mat=core_mats[i]
        )
    for i in range(5):
        z_ring = 0.038 + seg_h * i
        iso.add_cylinder(
            f"CoreCollar_{i}", radius=0.058, depth=0.014, location=(0.0, 0.0, z_ring), vertices=24, mat=m_dark
        )
    for i in range(6):
        ang = math.radians(i * 60.0)
        iso.add_cube(
            f"CoreSlat_{i}",
            scale=(0.011, 0.012, 0.525),
            location=(math.cos(ang) * 0.054, math.sin(ang) * 0.054, 0.295),
            rotation=(0.0, 0.0, ang),
            mat=m_steel,
            bevel=0.001,
        )
    iso.add_cylinder("CoreTopCap", radius=0.062, depth=0.016, location=(0.0, 0.0, 0.560), vertices=24, mat=m_dark)

    # Subtle breathing core point light inside the dome casting soft white glow onto crops
    core_lt_data = bpy.data.lights.new("CoreGlowLight", type="POINT")
    core_lt_data.energy = 0.18
    core_lt_data.color = (0.88, 0.95, 1.0)
    core_lt_data.shadow_soft_size = 0.08
    core_lt_obj = bpy.data.objects.new("CoreGlowLight", core_lt_data)
    core_lt_obj.location = (0.0, 0.0, 0.30)
    iso.link_obj(core_lt_obj)

    # 6. Clean internal twin irrigation / grow-lamp gantry (keeps dome glass uncluttered)
    gantry_pivot = bpy.data.objects.new("GantryPivot", None)
    gantry_pivot.location = (0.0, 0.0, 0.0)
    iso.link_obj(gantry_pivot)

    for idx, (ang_deg, z_arm, arm_len) in enumerate(((0.0, 0.33, 0.26), (180.0, 0.19, 0.29))):
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        boom = iso.add_cube(
            f"GantryBoom_{idx}",
            scale=(arm_len, 0.014, 0.012),
            location=(ca * (0.055 + arm_len * 0.5), sa * (0.055 + arm_len * 0.5), z_arm),
            rotation=(0.0, 0.0, ang),
            mat=m_dark,
            bevel=0.0015,
        )
        boom.parent = gantry_pivot
        lamp = iso.add_cube(
            f"GantryLamp_{idx}",
            scale=(arm_len - 0.025, 0.010, 0.006),
            location=(ca * (0.055 + arm_len * 0.5), sa * (0.055 + arm_len * 0.5), z_arm - 0.009),
            rotation=(0.0, 0.0, ang),
            mat=m_arm_glow,
            bevel=0.001,
        )
        lamp.parent = gantry_pivot

    # 7. Geodesic glass dome & wireframe gunmetal truss (built last for clean viewport order)
    build_geodesic_dome(m_glass, m_truss)

    return {
        "gantry_pivot": gantry_pivot,
        "core_bsdfs": core_bsdfs,
        "core_light": core_lt_data,
        "bsdf_collar": bsdf_collar,
        "bsdf_arm_glow": bsdf_arm_glow,
    }


def render_animation(rig: dict) -> None:
    scene = bpy.context.scene
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    gantry_pivot = rig["gantry_pivot"]
    core_bsdfs = rig["core_bsdfs"]
    core_light = rig["core_light"]
    bsdf_collar = rig["bsdf_collar"]
    bsdf_arm_glow = rig["bsdf_arm_glow"]

    scene.frame_start = 1
    scene.frame_end = NUM_FRAMES

    for idx in range(NUM_FRAMES):
        t = idx / NUM_FRAMES
        phase = 2.0 * math.pi * t
        # Continuous 180 deg half-turn sweep of symmetric twin gantry (seamless over 12 frames)
        gantry_pivot.rotation_euler = (0.0, 0.0, math.radians(180.0 * t))

        # Unified subtle breathing pulse across the crisp white central core column
        pulse = 0.5 + 0.5 * math.sin(phase)
        for cbsdf in core_bsdfs:
            iso.set_input(cbsdf, ("Emission Strength",), 0.85 + 1.55 * pulse)
        core_light.energy = 0.05 + 0.25 * pulse

        iso.set_input(bsdf_collar, ("Emission Strength",), 1.5 + 0.6 * pulse)
        iso.set_input(bsdf_arm_glow, ("Emission Strength",), 2.0 + 0.5 * pulse)

        frame_num = idx + 1
        scene.frame_set(frame_num)
        gantry_pivot.keyframe_insert(data_path="rotation_euler", frame=frame_num)

        out_path = FRAMES_DIR / f"frame_{idx:02d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
        print(f"Rendered {out_path.name}", flush=True)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    rig = build_agridome()

    BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    render_animation(rig)
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    print(f"Saved blend -> {BLEND_OUT}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
