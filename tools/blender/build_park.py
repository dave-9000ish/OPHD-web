#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Park (park).

Matched faithfully to assets/ui/guide_structures/park.png:
  - Switched to pixel-flush corrugated UNDERGROUND bellows tube arms (add_flush_ug_tube_arm)
  - Slightly taller cantilevered dark-frame glass conservatory ring with glowing white-cream
    perimeter promenade windows & vertical mullions beneath the sweeping ribbed glass dome
  - Deep multi-tone 3D seeded forest canopy, turquoise wetland stream, mossy islands, timber
    footbridges, central stone fountain/planter, and warm internal sunlight POINT fill
  - Shadowless Fresnel architectural glass + crisp radial steel geodesic meridian & latitude ribs
  - Concentric silver-and-emerald recessed top oculus ring with bolted trim collar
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
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "park")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "park.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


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

    noise.inputs["Scale"].default_value = 38.0
    noise.inputs["Detail"].default_value = 6.0
    ramp.color_ramp.elements[0].position = 0.24
    ramp.color_ramp.elements[0].color = (0.02, 0.22, 0.36, 1.0)
    ramp.color_ramp.elements[1].position = 0.76
    ramp.color_ramp.elements[1].color = (0.10, 0.50, 0.62, 1.0)

    bump.inputs["Strength"].default_value = 0.09
    bump.inputs["Distance"].default_value = 0.008
    iso.set_input(bsdf, ("Metallic",), 0.06)
    iso.set_input(bsdf, ("Roughness",), 0.12)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.78)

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
    noise.inputs["Scale"].default_value = 78.0
    noise.inputs["Detail"].default_value = 7.0
    ramp.color_ramp.elements[0].position = 0.22
    ramp.color_ramp.elements[0].color = tuple(c * 0.60 for c in rgb) + (1.0,)
    ramp.color_ramp.elements[1].position = 0.78
    ramp.color_ramp.elements[1].color = tuple(min(1.0, c * 1.32) for c in rgb) + (1.0,)
    iso.set_input(bsdf, ("Roughness",), 0.76)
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
    """Slightly taller botanical conservatory: glazed curtain drum curving into flattened ribbed dome."""
    profile = [
        (0.432, 0.068),
        (0.432, 0.148),
        (0.398, 0.208),
        (0.320, 0.246),
        (0.220, 0.268),
        (0.140, 0.276),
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

    glass_mesh = bpy.data.meshes.new("ParkGlassMesh")
    bm.to_mesh(glass_mesh)
    bm.free()
    glass_obj = bpy.data.objects.new("ParkDomeGlass", glass_mesh)
    iso.link_obj(glass_obj)
    iso.set_smooth(glass_obj, split_angle_deg=0.0)
    glass_obj.data.materials.append(m_glass)
    glass_obj.visible_shadow = False

    for r_i, (rad, z) in enumerate(profile):
        iso.add_torus(
            f"DomeLatRing_{r_i}",
            major_radius=rad + 0.002,
            minor_radius=0.010 if r_i in (0, 1, 5) else 0.0062,
            location=(0.0, 0.0, z),
            major_segments=48,
            minor_segments=10,
            mat=m_silver if r_i in (1, 5) else m_rib,
        )

    for s in range(n_seg):
        ang = 2.0 * math.pi * s / n_seg
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [(ca * (rad + 0.002), sa * (rad + 0.002), z) for rad, z in profile]
        is_major = (s % 3 == 0)
        iso.add_tube_curve(f"DomeMeridian_{s}", pts, bevel_depth=0.0078 if is_major else 0.0044, mat=m_rib, resolution=4)


def build_park() -> dict:
    rng = random.Random(4207)

    m_wall = iso.make_metal_material(
        "mat_park_wall", (0.085, 0.098, 0.118), metallic=0.52, roughness=0.54,
        noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18,
    )
    m_ug_silver = iso.make_metal_material(
        "mat_ug_silver", (0.44, 0.48, 0.54), metallic=0.58, roughness=0.40,
        noise_scale=52.0, bump_strength=0.10, color_var=0.12, dust_factor=0.14,
    )
    m_silver = iso.make_metal_material(
        "mat_park_silver", (0.50, 0.56, 0.62), metallic=0.64, roughness=0.34,
        noise_scale=52.0, bump_strength=0.08, color_var=0.10, ao_factor=0.84, dust_factor=0.06,
    )
    m_rib = iso.make_metal_material(
        "mat_park_rib", (0.11, 0.14, 0.18), metallic=0.62, roughness=0.38,
        noise_scale=54.0, bump_strength=0.08, color_var=0.12, ao_factor=0.86, dust_factor=0.08,
    )
    m_wood = iso.make_metal_material(
        "mat_park_wood", (0.34, 0.21, 0.10), metallic=0.04, roughness=0.80, noise_scale=58.0, bump_strength=0.16, color_var=0.18,
    )
    m_stone = iso.make_metal_material(
        "mat_park_stone", (0.38, 0.34, 0.26), metallic=0.04, roughness=0.88, noise_scale=64.0, bump_strength=0.18, color_var=0.18,
    )
    m_water = make_water_material()
    m_deep = make_foliage_material("mat_park_deep", (0.04, 0.24, 0.04))
    m_emerald = make_foliage_material("mat_park_emerald", (0.10, 0.42, 0.07))
    m_chartreuse = make_foliage_material("mat_park_chartreuse", (0.28, 0.62, 0.10))
    m_glass = iso.make_glass_material("mat_park_glass", tint_rgb=(0.86, 0.94, 0.96), refl_lo=0.04, refl_hi=0.26, roughness=0.04)
    m_oculus_green = iso.make_metal_material("mat_oculus_green", (0.08, 0.50, 0.18), metallic=0.36, roughness=0.34, noise_scale=48.0, bump_strength=0.06)
    m_gallery, gallery_bsdf = iso.make_emissive_material("mat_gallery_lamp", (1.0, 0.95, 0.80), strength=2.4)
    m_ripple, ripple_bsdf = iso.make_emissive_material("mat_park_ripple", (0.68, 0.94, 1.0), strength=1.8)

    # 1. Corrugated underground bellows tube arms matching build_tubes_hd.py
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_ug_tube_arm(
            f"ParkUG_{d_name}", d_name, start_r=0.345, end_r=0.495,
            m_ug_dark=m_wall, m_ug_silver=m_ug_silver, add_end_cap=True,
        )

    # 2. Dark circular retaining wall + glowing cream-white perimeter promenade windows with mullions
    bh.add_cyl("ParkBaseWall", 0.436, 0.068, (0.0, 0.0, 0.034), m_wall, vertices=48)
    for i in range(20):
        ang = 2.0 * math.pi * i / 20.0
        # Skip window slots right above the 4 tube arm collars
        deg = (math.degrees(ang) % 90.0)
        if deg < 14.0 or deg > 76.0:
            continue
        iso.add_cube(
            f"PromenadeWin_{i}",
            scale=(0.012, 0.064, 0.022),
            location=(math.cos(ang) * 0.434, math.sin(ang) * 0.434, 0.050),
            rotation=(0.0, 0.0, ang),
            mat=m_gallery,
            bevel=0.001,
        )
        iso.add_cube(
            f"PromenadeMull_{i}",
            scale=(0.016, 0.010, 0.028),
            location=(math.cos(ang) * 0.436, math.sin(ang) * 0.436, 0.050),
            rotation=(0.0, 0.0, ang),
            mat=m_rib,
            bevel=0.001,
        )

    # 3. Lush multi-tiered botanical interior: wetland stream, mossy banks, stone fountain, bridges & trees
    bh.add_cyl("WetlandPond", 0.415, 0.024, (0.0, 0.0, 0.044), m_water, vertices=40)
    islands = [
        (0.0, 0.0, 0.145, 0.145, 0.068),
        (-0.23, 0.13, 0.165, 0.130, 0.066),
        (0.22, 0.15, 0.160, 0.130, 0.066),
        (-0.20, -0.21, 0.165, 0.125, 0.066),
        (0.21, -0.19, 0.165, 0.120, 0.066),
        (0.0, 0.29, 0.160, 0.105, 0.066),
        (0.0, -0.29, 0.145, 0.100, 0.066),
    ]
    for idx, (ix, iy, sx, sy, iz) in enumerate(islands):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=1.0, location=(ix, iy, iz))
        isl = bpy.context.active_object
        isl.name = f"Island_{idx}"
        isl.scale = (sx, sy, 0.032)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        iso.set_smooth(isl, split_angle_deg=0.0)
        isl.data.materials.append(m_deep)

    iso.add_torus("CentralWalk", major_radius=0.126, minor_radius=0.015, location=(0.0, 0.0, 0.076), major_segments=32, minor_segments=8, mat=m_stone)
    # Central stone fountain planter encircling hub column + animated ripple rings & spray specks
    iso.add_torus("FountainBasin", major_radius=0.078, minor_radius=0.014, location=(0.0, 0.0, 0.088), major_segments=24, minor_segments=8, mat=m_stone)
    bh.add_cyl("FountainWater", 0.072, 0.010, (0.0, 0.0, 0.090), m_water, vertices=24)
    ripples = [
        bh.add_torus(f"FountainRipple_{ri}", 0.048, 0.0028, (0.0, 0.0, 0.097), m_ripple, major_seg=24, minor_seg=6)
        for ri in range(2)
    ]
    spray_dots = [
        bh.add_sphere(f"FountainSpray_{si}", 0.007, (0.0, 0.0, 0.112), m_ripple, segments=8, rings=6)
        for si in range(3)
    ]

    for b_idx, (bx, by, rot_deg) in enumerate(((0.02, -0.17, 22.0), (0.18, 0.02, -62.0))):
        brad = math.radians(rot_deg)
        bc, bs = math.cos(brad), math.sin(brad)
        for plank in range(7):
            u = (plank - 3) * 0.018
            arch_z = 0.080 + 0.016 * (1.0 - (u / 0.064) ** 2)
            iso.add_cube(f"BridgePlank_{b_idx}_{plank}", scale=(0.014, 0.052, 0.008), location=(bx + bc * u, by + bs * u, arch_z), rotation=(0.0, 0.0, brad), mat=m_wood, bevel=0.001)

    for t_idx in range(110):
        ang = rng.uniform(0.0, 2.0 * math.pi)
        r = rng.uniform(0.11, 0.382)
        fx, fy = math.cos(ang) * r, math.sin(ang) * r
        max_h = 0.228 if r < 0.26 else (0.198 if r < 0.34 else 0.155)
        size = rng.uniform(0.024, 0.054)
        fz = rng.uniform(0.082, max(0.095, max_h - size * 0.55))
        fmat = rng.choice((m_emerald, m_chartreuse)) if fz > 0.150 else (rng.choice((m_deep, m_emerald, m_chartreuse)) if fz > 0.112 else rng.choice((m_deep, m_emerald)))
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=size, location=(fx, fy, fz))
        tuft = bpy.context.active_object
        tuft.name = f"ParkCanopy_{t_idx}"
        tuft.scale = (rng.uniform(0.85, 1.35), rng.uniform(0.85, 1.35), rng.uniform(0.70, 1.15))
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        tuft.data.materials.append(fmat)

    # 4. Concentric silver-and-emerald recessed top oculus ring with bolts
    bh.add_cyl("HubColumn", 0.044, 0.224, (0.0, 0.0, 0.160), m_wall, vertices=24)
    iso.add_torus("OculusOuterRim", major_radius=0.142, minor_radius=0.014, location=(0.0, 0.0, 0.276), major_segments=36, minor_segments=10, mat=m_silver)
    iso.add_torus("OculusDarkWell", major_radius=0.114, minor_radius=0.014, location=(0.0, 0.0, 0.272), major_segments=36, minor_segments=10, mat=m_wall)
    iso.add_torus("OculusGreenRing", major_radius=0.084, minor_radius=0.012, location=(0.0, 0.0, 0.277), major_segments=36, minor_segments=10, mat=m_oculus_green)
    bh.add_cyl("OculusCenterGlass", 0.072, 0.012, (0.0, 0.0, 0.274), m_ug_silver, vertices=28)
    bh.add_bolted_flange("OculusCap", 0.038, 0.014, (0.0, 0.0, 0.284), m_silver, m_rib, bolts=6)

    # Warm sunlight interior fill so canopy shines crisply through Fresnel glass
    lt_data = bpy.data.lights.new("ParkDaylightFill", type="POINT")
    lt_data.energy = 1.25
    lt_data.color = (1.0, 0.96, 0.84)
    lt_data.shadow_soft_size = 0.22
    lt_obj = bpy.data.objects.new("ParkDaylightFill", lt_data)
    lt_obj.location = (0.0, 0.0, 0.225)
    iso.link_obj(lt_obj)

    build_rotunda_canopy(m_glass, m_rib, m_silver)

    return {
        "gallery_bsdf": gallery_bsdf,
        "ripple_bsdf": ripple_bsdf,
        "park_light": lt_data,
        "ripples": ripples,
        "spray_dots": spray_dots,
    }


def main() -> int:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    anim = build_park()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wave = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        anim["park_light"].energy = 1.10 + 0.30 * wave
        iso.set_input(anim["gallery_bsdf"], ("Emission Strength",), 2.1 + 0.65 * wave)
        iso.set_input(anim["ripple_bsdf"], ("Emission Strength",), 1.3 + 1.0 * wave)
        for ri, rp in enumerate(anim["ripples"]):
            ph = (t + ri * 0.5) % 1.0
            sc = 0.85 + 0.58 * ph
            rp.scale = (sc, sc, 1.0)
        for si, sd in enumerate(anim["spray_dots"]):
            ph = (t + si / 3.0) % 1.0
            ang = math.radians(si * 120.0 + ph * 90.0)
            r = 0.044 + 0.018 * ph
            sd.location = (math.cos(ang) * r, math.sin(ang) * r, 0.098 + 0.024 * math.sin(math.pi * ph))
        out_path = FRAMES_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {FRAMES_DIR}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
