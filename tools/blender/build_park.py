#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Park (park).

Matched against assets/ui/guide_structures/park.png and data/structures/park.png:
  - Wide botanical glass rotunda with vertical glazed curtain wall curving smoothly into a flattened dome
  - Crisp dark-gunmetal radial meridian ribs and concentric latitude rings (no chunky grey triangles)
  - Dense emerald/chartreuse botanical trees, mossy islands, turquoise wetland stream, and timber footbridges
  - Sleek concentric silver-and-emerald recessed top oculus ring
  - Clean dark-ribbed base wall and pixel-flush 4-way tube stubs (no neon blue collars)
"""

from __future__ import annotations

import math
import os
import random
import sys
from pathlib import Path

import bmesh
import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "park")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "park.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 48


def make_water_material() -> bpy.types.Material:
    mat = bpy.data.materials.new(name="mat_park_water")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    bump = nt.nodes.new("ShaderNodeBump")

    noise.inputs["Scale"].default_value = 34.0
    noise.inputs["Detail"].default_value = 6.0
    ramp.color_ramp.elements[0].position = 0.25
    ramp.color_ramp.elements[0].color = (0.02, 0.20, 0.34, 1.0)
    ramp.color_ramp.elements[1].position = 0.75
    ramp.color_ramp.elements[1].color = (0.08, 0.44, 0.56, 1.0)

    bump.inputs["Strength"].default_value = 0.08
    bump.inputs["Distance"].default_value = 0.008
    iso.set_input(bsdf, ("Metallic",), 0.08)
    iso.set_input(bsdf, ("Roughness",), 0.14)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.75)

    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def make_foliage_material(name: str, rgb: tuple[float, float, float]) -> bpy.types.Material:
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    noise.inputs["Scale"].default_value = 72.0
    noise.inputs["Detail"].default_value = 6.0
    ramp.color_ramp.elements[0].position = 0.24
    ramp.color_ramp.elements[0].color = tuple(c * 0.65 for c in rgb) + (1.0,)
    ramp.color_ramp.elements[1].position = 0.76
    ramp.color_ramp.elements[1].color = tuple(min(1.0, c * 1.28) for c in rgb) + (1.0,)
    iso.set_input(bsdf, ("Roughness",), 0.72)
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def build_rotunda_canopy(
    m_glass: bpy.types.Material,
    m_rib: bpy.types.Material,
    m_silver: bpy.types.Material,
) -> None:
    """Build a botanical rotunda: vertical glazed drum wall curving into a wide ribbed dome."""
    # Profile rings (radius, z): vertical curtain wall -> smooth shoulder -> flattened roof -> oculus
    profile = [
        (0.435, 0.056),
        (0.435, 0.128),
        (0.405, 0.186),
        (0.328, 0.228),
        (0.225, 0.252),
        (0.140, 0.260),
    ]
    n_seg = 24

    bm = bmesh.new()
    ring_verts: list[list[bmesh.types.BMVert]] = []
    for rad, z in profile:
        row = []
        for s in range(n_seg):
            ang = 2.0 * math.pi * s / n_seg
            row.append(bm.verts.new((math.cos(ang) * rad, math.sin(ang) * rad, z)))
        ring_verts.append(row)

    for r_i in range(len(profile) - 1):
        a = ring_verts[r_i]
        b = ring_verts[r_i + 1]
        for s in range(n_seg):
            sn = (s + 1) % n_seg
            bm.faces.new((a[s], a[sn], b[sn], b[s]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    # Crystal-clear slightly cool-tinted glass shell (shadowless so rich interior foliage pops!)
    glass_mesh = bpy.data.meshes.new("ParkGlassMesh")
    bm.to_mesh(glass_mesh)
    bm.free()
    glass_obj = bpy.data.objects.new("ParkDomeGlass", glass_mesh)
    iso.link_obj(glass_obj)
    iso.set_smooth(glass_obj, split_angle_deg=0.0)
    glass_obj.data.materials.append(m_glass)
    glass_obj.visible_shadow = False

    # Sleek concentric latitude rings at each profile level
    for r_i, (rad, z) in enumerate(profile):
        iso.add_torus(
            f"DomeLatRing_{r_i}",
            major_radius=rad + 0.002,
            minor_radius=0.0095 if r_i in (0, 1, 5) else 0.0065,
            location=(0.0, 0.0, z),
            major_segments=48,
            minor_segments=10,
            mat=m_silver if r_i in (1, 5) else m_rib,
        )

    # 24 sleek radial meridian ribs following the rotunda profile
    for s in range(n_seg):
        ang = 2.0 * math.pi * s / n_seg
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [(ca * (rad + 0.002), sa * (rad + 0.002), z) for rad, z in profile]
        is_major = (s % 3 == 0)
        iso.add_tube_curve(
            f"DomeMeridian_{s}",
            pts,
            bevel_depth=0.0075 if is_major else 0.0045,
            mat=m_rib,
            resolution=4,
        )


def build_park() -> None:
    rng = random.Random(4207)

    m_wall = iso.make_metal_material(
        "mat_park_wall", (0.10, 0.11, 0.13), metallic=0.48, roughness=0.58, noise_scale=46.0, bump_strength=0.14
    )
    m_steel = iso.make_metal_material(
        "mat_park_steel", (0.28, 0.34, 0.40), metallic=0.58, roughness=0.44, noise_scale=44.0, bump_strength=0.10
    )
    m_silver = iso.make_metal_material(
        "mat_park_silver", (0.46, 0.52, 0.58), metallic=0.66, roughness=0.34, noise_scale=52.0, bump_strength=0.06
    )
    m_rib = iso.make_metal_material(
        "mat_park_rib", (0.14, 0.17, 0.21), metallic=0.60, roughness=0.40, noise_scale=54.0, bump_strength=0.08
    )
    m_wood = iso.make_metal_material(
        "mat_park_wood", (0.34, 0.22, 0.11), metallic=0.04, roughness=0.76, noise_scale=58.0, bump_strength=0.14
    )
    m_water = make_water_material()
    # Vibrant deep forest, emerald, and bright sunlit chartreuse canopy layers matching guide_structures/park.png
    m_deep = make_foliage_material("mat_park_deep", (0.04, 0.24, 0.04))
    m_emerald = make_foliage_material("mat_park_emerald", (0.10, 0.40, 0.07))
    m_chartreuse = make_foliage_material("mat_park_chartreuse", (0.26, 0.58, 0.10))
    m_path = iso.make_metal_material(
        "mat_park_path", (0.36, 0.32, 0.24), metallic=0.04, roughness=0.86, noise_scale=64.0, bump_strength=0.14
    )
    m_glass = iso.make_glass_material(
        "mat_park_glass", tint_rgb=(0.82, 0.90, 0.94), refl_lo=0.05, refl_hi=0.34, roughness=0.04
    )
    m_oculus_green = iso.make_metal_material(
        "mat_oculus_green", (0.08, 0.46, 0.16), metallic=0.36, roughness=0.36, noise_scale=48.0, bump_strength=0.06
    )
    m_win, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.6)
    m_gallery, _ = iso.make_emissive_material("mat_gallery_lamp", (0.85, 0.96, 1.0), strength=1.3)

    # 1. Four pixel-flush standard tube stubs with crisp dark armored transition collars
    iso.add_standard_tube_stubs(m_steel, m_wall, m_win, axes=("NW", "NE", "SW", "SE"), start_r=0.36, end_r=0.495)
    for axis_name, ang_deg in (("SE", 0.0), ("NE", 90.0), ("NW", 180.0), ("SW", 270.0)):
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        collar = iso.add_cylinder(
            f"TubeCollar_{axis_name}",
            radius=0.084,
            depth=0.028,
            location=(ca * 0.425, sa * 0.425, 0.012),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=24,
            mat=m_wall,
        )
        iso._clip_mesh_above_ground(collar, 0.0)

    # 2. Dark circular armored retaining wall + lower structural plinth
    iso.add_cylinder("ParkBaseWall", radius=0.440, depth=0.056, location=(0.0, 0.0, 0.028), vertices=48, mat=m_wall)
    # Subtle exterior gallery accent lights around the lower wall perimeter
    for i in range(12):
        ang = math.radians(i * 30.0 + 15.0)
        iso.add_cube(
            f"WallLamp_{i}",
            scale=(0.012, 0.026, 0.012),
            location=(math.cos(ang) * 0.438, math.sin(ang) * 0.438, 0.036),
            rotation=(0.0, 0.0, ang),
            mat=m_gallery,
            bevel=0.001,
        )

    # 3. Rich botanical interior filling the rotunda up close to the glass curtain wall
    iso.add_cylinder("WetlandPond", radius=0.415, depth=0.024, location=(0.0, 0.0, 0.034), vertices=40, mat=m_water)

    # Raised moss & lawn terrain banks
    islands = [
        (0.0, 0.0, 0.145, 0.145, 0.058),
        (-0.23, 0.13, 0.165, 0.130, 0.056),
        (0.22, 0.15, 0.160, 0.130, 0.056),
        (-0.20, -0.21, 0.165, 0.125, 0.056),
        (0.21, -0.19, 0.165, 0.120, 0.056),
        (0.0, 0.29, 0.160, 0.105, 0.056),
        (0.0, -0.29, 0.145, 0.100, 0.056),
    ]
    for idx, (ix, iy, sx, sy, iz) in enumerate(islands):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=1.0, location=(ix, iy, iz))
        isl = bpy.context.active_object
        isl.name = f"Island_{idx}"
        isl.scale = (sx, sy, 0.030)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        iso.set_smooth(isl, split_angle_deg=0.0)
        isl.data.materials.append(m_deep)

    # Circular walkway + arched wooden footbridge over the wetland stream
    iso.add_torus("CentralWalk", major_radius=0.125, minor_radius=0.014, location=(0.0, 0.0, 0.064), major_segments=32, minor_segments=8, mat=m_path)
    for b_idx, (bx, by, rot_deg) in enumerate(((0.02, -0.17, 22.0), (0.18, 0.02, -62.0))):
        brad = math.radians(rot_deg)
        bc, bs = math.cos(brad), math.sin(brad)
        for plank in range(7):
            u = (plank - 3) * 0.018
            arch_z = 0.068 + 0.016 * (1.0 - (u / 0.064) ** 2)
            iso.add_cube(
                f"BridgePlank_{b_idx}_{plank}",
                scale=(0.014, 0.052, 0.008),
                location=(bx + bc * u, by + bs * u, arch_z),
                rotation=(0.0, 0.0, brad),
                mat=m_wood,
                bevel=0.001,
            )

    # Dense multi-tiered forest canopy (deep undergrowth + lush mid-trees + sunlit top crowns)
    for t_idx in range(85):
        ang = rng.uniform(0.0, 2.0 * math.pi)
        r = rng.uniform(0.11, 0.375)
        fx, fy = math.cos(ang) * r, math.sin(ang) * r
        # Keep foliage safely inside the dome profile height at radius r
        max_h = 0.210 if r < 0.26 else (0.185 if r < 0.34 else 0.140)
        size = rng.uniform(0.026, 0.056)
        fz = rng.uniform(0.072, max(0.085, max_h - size * 0.6))
        if fz > 0.135:
            fmat = rng.choice((m_emerald, m_chartreuse))
        elif fz > 0.100:
            fmat = rng.choice((m_deep, m_emerald, m_chartreuse))
        else:
            fmat = rng.choice((m_deep, m_emerald))
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=size, location=(fx, fy, fz))
        tuft = bpy.context.active_object
        tuft.name = f"ParkCanopy_{t_idx}"
        tuft.scale = (rng.uniform(0.85, 1.35), rng.uniform(0.85, 1.35), rng.uniform(0.70, 1.15))
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        tuft.data.materials.append(fmat)

    # 4. Sleek concentric silver-and-emerald recessed top oculus matching guide_structures/park.png
    iso.add_cylinder("HubColumn", radius=0.044, depth=0.220, location=(0.0, 0.0, 0.150), vertices=24, mat=m_wall)
    iso.add_torus("OculusOuterRim", major_radius=0.142, minor_radius=0.014, location=(0.0, 0.0, 0.260), major_segments=36, minor_segments=10, mat=m_silver)
    iso.add_torus("OculusDarkWell", major_radius=0.114, minor_radius=0.014, location=(0.0, 0.0, 0.256), major_segments=36, minor_segments=10, mat=m_wall)
    iso.add_torus("OculusGreenRing", major_radius=0.084, minor_radius=0.012, location=(0.0, 0.0, 0.261), major_segments=36, minor_segments=10, mat=m_oculus_green)
    iso.add_cylinder("OculusCenterGlass", radius=0.072, depth=0.012, location=(0.0, 0.0, 0.258), vertices=28, mat=m_steel)
    iso.add_cylinder("OculusCap", radius=0.036, depth=0.014, location=(0.0, 0.0, 0.268), vertices=24, mat=m_silver)

    # Bright interior botanical sun-fill so foliage reads vivid emerald through the dark ribbed glass
    lt_data = bpy.data.lights.new("ParkDaylightFill", type="POINT")
    lt_data.energy = 0.85
    lt_data.color = (0.94, 1.0, 0.90)
    lt_data.shadow_soft_size = 0.22
    lt_obj = bpy.data.objects.new("ParkDaylightFill", lt_data)
    lt_obj.location = (0.0, 0.0, 0.21)
    iso.link_obj(lt_obj)

    # 5. Botanical rotunda glass + crisp dark meridian/latitude ribs
    build_rotunda_canopy(m_glass, m_rib, m_silver)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_park()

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
