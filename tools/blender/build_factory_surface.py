#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Surface Factory (factory_surface).

Matched faithfully to assets/ui/guide_structures/surface_factory.png:
  - Taller stepped slate-grey & steel-blue battered manufacturing hall with prominent
    chamfered royal-blue cornice trim & bolted pilasters
  - Long rows of bright warm-white illuminated side windows separated by dark mullions
    + subtle warm Cycles window spill light
  - Dual glowing yellow roof skylights + twin dual-fan HVAC louver banks + rooftop catwalk
  - Tall rear paired copper-domed silos with vertical ladder, band rings & transfer pipes
  - Left paired white/green spherical chemical tanks on bolted orange tripods + pipe manifolds
  - Arched SE cargo bay with glowing double hangar doors & ground-clipped flush colony tube arms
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "factory_surface")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "factory_surface.blend")))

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
    iso.set_input(bsdf, ("Emission Color",), (0.84, 0.88, 0.92, 1.0))
    iso.set_input(bsdf, ("Emission Strength",), 0.35)
    mix.inputs["Fac"].default_value = 0.20
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat, mix


def add_battered_hall(
    name: str,
    hx: float,
    hy: float,
    height: float,
    taper: float,
    location: tuple[float, float, float],
    mat: bpy.types.Material,
) -> bpy.types.Object:
    bm = bmesh.new()
    b = [bm.verts.new((-hx, -hy, 0.0)), bm.verts.new((hx, -hy, 0.0)), bm.verts.new((hx, hy, 0.0)), bm.verts.new((-hx, hy, 0.0))]
    tx, ty = hx * taper, hy * taper
    t = [bm.verts.new((-tx, -ty, height)), bm.verts.new((tx, -ty, height)), bm.verts.new((tx, ty, height)), bm.verts.new((-tx, ty, height))]
    bm.faces.new((b[3], b[2], b[1], b[0]))
    bm.faces.new((t[0], t[1], t[2], t[3]))
    for i in range(4):
        ni = (i + 1) % 4
        bm.faces.new((b[i], b[ni], t[ni], t[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = location
    iso.link_obj(obj)
    mod = obj.modifiers.new(name="Bevel", type="BEVEL")
    mod.width = 0.008
    mod.segments = 2
    iso.set_smooth(obj, split_angle_deg=35.0)
    obj.data.materials.append(mat)
    return obj


def build_surface_factory() -> dict:
    m_hull = iso.make_metal_material("mat_sf_hull", (0.30, 0.36, 0.45), metallic=0.48, roughness=0.46, noise_scale=46.0, bump_strength=0.12, color_var=0.15, ao_factor=0.86, dust_factor=0.16)
    m_silver = iso.make_metal_material("mat_sf_silver", (0.52, 0.58, 0.65), metallic=0.58, roughness=0.34, noise_scale=52.0, bump_strength=0.08, color_var=0.10, ao_factor=0.84, dust_factor=0.06)
    m_dark = iso.make_metal_material("mat_sf_dark", (0.055, 0.065, 0.082), metallic=0.50, roughness=0.54, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_grate = iso.make_metal_material("mat_sf_grate", (0.085, 0.095, 0.110), metallic=0.60, roughness=0.46, noise_scale=68.0, bump_strength=0.16)
    m_concrete = iso.make_metal_material("mat_sf_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_blue_trim = iso.make_metal_material("mat_sf_blue", (0.08, 0.29, 0.66), metallic=0.34, roughness=0.36, noise_scale=46.0, bump_strength=0.06, color_var=0.10)
    m_orange = iso.make_metal_material("mat_sf_orange", (0.74, 0.30, 0.03), metallic=0.38, roughness=0.38, noise_scale=44.0, bump_strength=0.08, color_var=0.12)
    m_green = iso.make_metal_material("mat_sf_green", (0.06, 0.36, 0.09), metallic=0.34, roughness=0.42, noise_scale=44.0, bump_strength=0.08, color_var=0.10)
    m_cream = iso.make_metal_material("mat_sf_cream", (0.64, 0.66, 0.62), metallic=0.36, roughness=0.36, noise_scale=48.0, bump_strength=0.06, color_var=0.10)
    m_tube_steel = iso.make_metal_material("mat_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("mat_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_win_warm = bh.make_emissive("mat_sf_win_warm", (1.0, 0.90, 0.52), strength=2.6)
    m_bay_glow, bay_glow_bsdf = iso.make_emissive_material("mat_sf_bay_glow", (1.0, 0.86, 0.42), strength=2.6)
    m_sky_yellow = bh.make_emissive("mat_sf_skylight", (1.0, 0.72, 0.08), strength=2.0)
    m_sky_pulse, sky_pulse_bsdf = iso.make_emissive_material("mat_sf_skylight_p", (1.0, 0.78, 0.14), strength=2.0)
    m_win_tube = bh.make_emissive("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.35)
    m_dot_cyan, dot_cyan_bsdf = iso.make_emissive_material("mat_dot_cyan", (0.10, 0.62, 1.0), strength=1.5)

    # 1. Ground-clipped flush colony tube arms matched to build_tubes_hd.py
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"SFArm_{d_name}", d_name, start_r=0.235, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win_tube,
            m_apron=m_concrete, m_dot=(m_dot_cyan if d_name == "S" else None),
            add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.10,
        )

    # 2. Taller stepped manufacturing hall with concrete base plinth & prominent blue cornice
    hx, hy, hall_h = 0.275, 0.195, 0.228
    cx, cy = 0.025, -0.025
    iso.add_cube("HallFoot", scale=(hx * 2.08, hy * 2.08, 0.016), location=(cx, cy, 0.008), mat=m_concrete, bevel=0.002)
    add_battered_hall("MainHall", hx, hy, hall_h, taper=0.90, location=(cx, cy, 0.0), mat=m_hull)
    iso.add_cube("RoofBlueTrim", scale=(hx * 1.88, hy * 1.88, 0.022), location=(cx, cy, hall_h + 0.004), mat=m_blue_trim, bevel=0.005)
    iso.add_cube("RoofDeck", scale=(hx * 1.72, hy * 1.72, 0.018), location=(cx, cy, hall_h + 0.014), mat=m_hull, bevel=0.003)

    # 3. Warm-white factory windows with dark mullions & pilasters on SW & SE facades
    sw_tilt = math.radians(-5.0)
    for i in range(6):
        u = -0.205 + i * 0.082
        iso.add_cube(f"SwWinFrame_{i}", scale=(0.062, 0.022, 0.128), location=(cx + u, cy - hy * 0.968, 0.136), rotation=(sw_tilt, 0.0, 0.0), mat=m_dark, bevel=0.001)
        iso.add_cube(f"SwWinGlow_{i}", scale=(0.046, 0.018, 0.072), location=(cx + u, cy - hy * 0.990, 0.128), rotation=(sw_tilt, 0.0, 0.0), mat=m_win_warm, bevel=0.0005)
        iso.add_cube(f"SwWinMull_{i}", scale=(0.006, 0.022, 0.076), location=(cx + u, cy - hy * 0.992, 0.128), rotation=(sw_tilt, 0.0, 0.0), mat=m_dark, bevel=0.0)
    for i in range(7):
        u = -0.246 + i * 0.082
        iso.add_cube(f"SwPilaster_{i}", scale=(0.018, 0.028, 0.210), location=(cx + u, cy - hy * 0.970, 0.105), rotation=(sw_tilt, 0.0, 0.0), mat=m_dark, bevel=0.001)

    se_tilt = math.radians(-6.0)
    for i in range(5):
        v = -0.130 + i * 0.065
        iso.add_cube(f"SeWinFrame_{i}", scale=(0.022, 0.050, 0.124), location=(cx + hx * 0.968, cy + v, 0.138), rotation=(0.0, se_tilt, 0.0), mat=m_dark, bevel=0.001)
        iso.add_cube(f"SeWinGlow_{i}", scale=(0.018, 0.038, 0.068), location=(cx + hx * 0.990, cy + v, 0.130), rotation=(0.0, se_tilt, 0.0), mat=m_win_warm, bevel=0.0005)
        iso.add_cube(f"SeWinMull_{i}", scale=(0.022, 0.006, 0.072), location=(cx + hx * 0.992, cy + v, 0.130), rotation=(0.0, se_tilt, 0.0), mat=m_dark, bevel=0.0)
    for i in range(6):
        v = -0.162 + i * 0.065
        iso.add_cube(f"SePilaster_{i}", scale=(0.028, 0.016, 0.210), location=(cx + hx * 0.970, cy + v, 0.105), rotation=(0.0, se_tilt, 0.0), mat=m_dark, bevel=0.001)

    # 4. Rooftop yellow skylights, twin dual-fan HVAC louver banks & central safety catwalk
    for idx, sy in enumerate((-0.072, 0.072)):
        sx = cx + 0.088
        iso.add_cube(f"SkylightFrame_{idx}", scale=(0.140, 0.092, 0.034), location=(sx, cy + sy, hall_h + 0.032), mat=m_dark, bevel=0.003)
        iso.add_cube(f"SkylightGlass_{idx}", scale=(0.114, 0.068, 0.010), location=(sx, cy + sy, hall_h + 0.048), mat=m_sky_yellow if idx == 0 else m_sky_pulse, bevel=0.001)
        iso.add_cube(f"SkylightMull_{idx}", scale=(0.008, 0.072, 0.014), location=(sx, cy + sy, hall_h + 0.050), mat=m_dark, bevel=0.001)
        hx_u = cx - 0.105
        iso.add_cube(f"HvacBase_{idx}", scale=(0.134, 0.086, 0.036), location=(hx_u, cy + sy, hall_h + 0.034), mat=m_dark, bevel=0.003)
        iso.add_cube(f"HvacCowl_{idx}", scale=(0.124, 0.076, 0.018), location=(hx_u, cy + sy, hall_h + 0.057), mat=m_silver, bevel=0.002)
        for fan_dx in (-0.028, 0.028):
            iso.add_torus(f"HvacFanRim_{idx}_{fan_dx:.2f}", major_radius=0.020, minor_radius=0.005, location=(hx_u + fan_dx, cy + sy, hall_h + 0.067), major_segments=16, minor_segments=8, mat=m_dark)
    bh.add_catwalk("RoofCatwalk", (cx - 0.008, cy, hall_h + 0.026), length=0.25, width=0.030, rail_sides=("S",), m_grate=m_grate, m_dark=m_dark, m_rail=m_silver, rotation_z=math.pi * 0.5)

    # 5. Tall rear paired copper-domed silos with vertical ladder, band rings & transfer bridge
    for s_idx, (sx, sy, sh) in enumerate(((-0.085, 0.255, 0.355), (0.085, 0.255, 0.330))):
        r_silo = 0.082
        bh.add_bolted_flange(f"SiloBase_{s_idx}", r_silo + 0.012, 0.020, (sx, sy, 0.010), m_dark, m_silver, bolts=8)
        bh.add_cyl(f"SiloBody_{s_idx}", r_silo, sh, (sx, sy, sh * 0.5), m_silver, vertices=28)
        for rib_i in range(10):
            ang = math.radians(rib_i * 36.0)
            iso.add_cube(f"SiloRib_{s_idx}_{rib_i}", scale=(0.008, 0.008, sh - 0.01), location=(sx + math.cos(ang) * (r_silo + 0.002), sy + math.sin(ang) * (r_silo + 0.002), sh * 0.5), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.0)
        for hz in (0.11, 0.23):
            iso.add_torus(f"SiloHoop_{s_idx}_{hz:.2f}", major_radius=r_silo + 0.004, minor_radius=0.0055, location=(sx, sy, hz), major_segments=28, minor_segments=8, mat=m_dark)
        cap = bh.add_sphere(f"SiloCap_{s_idx}", r_silo * 1.02, (sx, sy, sh - 0.004), m_orange, scale=(1.0, 1.0, 0.45), segments=24, rings=12)
        bh.add_cyl(f"SiloVent_{s_idx}", 0.016, 0.018, (sx, sy, sh + 0.036), m_dark, vertices=12)
    bh.add_ladder("SiloLadder", (0.168, 0.220, 0.018), (0.168, 0.220, 0.315), (0.0, 1.0, 0.0), width=0.024, rungs=10, mat=m_dark, rail_r=0.0028, rung_r=0.0020)
    bh.add_rigid_pipe_segment("SiloBridge", (-0.085, 0.255, 0.295), (0.085, 0.255, 0.295), 0.010, m_dark, vertices=8)

    # 6. Left paired white/green spherical chemical tanks on bolted orange tripods
    for t_idx, (tx, ty) in enumerate(((-0.355, 0.060), (-0.355, -0.115))):
        tr, tz = 0.078, 0.108
        bh.add_sphere(f"ChemTank_{t_idx}", tr, (tx, ty, tz), m_cream, segments=26, rings=16)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=tr * 1.02, location=(tx, ty, tz))
        gcap = bpy.context.active_object
        gcap.name = f"ChemCap_{t_idx}"
        iso.set_smooth(gcap, split_angle_deg=0.0)
        gcap.data.materials.append(m_green)
        bm_g = bmesh.new()
        bm_g.from_mesh(gcap.data)
        to_del = [v for v in bm_g.verts if (gcap.matrix_world @ v.co).z < tz + 0.032]
        bmesh.ops.delete(bm_g, geom=to_del, context="VERTS")
        bm_g.to_mesh(gcap.data)
        bm_g.free()
        iso.add_torus(f"ChemCradle_{t_idx}", major_radius=tr * 0.72, minor_radius=0.010, location=(tx, ty, 0.044), major_segments=20, minor_segments=8, mat=m_orange)
        for li in range(4):
            lang = math.radians(li * 90.0 + 45.0)
            lx_b, ly_b = tx + math.cos(lang) * 0.072, ty + math.sin(lang) * 0.072
            bh.add_rigid_pipe_segment(f"ChemLeg_{t_idx}_{li}", (lx_b, ly_b, 0.008), (tx + math.cos(lang) * 0.052, ty + math.sin(lang) * 0.052, 0.058), 0.009, m_orange, vertices=6)
            iso.add_cube(f"ChemFoot_{t_idx}_{li}", scale=(0.022, 0.022, 0.008), location=(lx_b, ly_b, 0.004), mat=m_concrete, bevel=0.001)
        iso.add_tube_curve(f"ChemPipe_{t_idx}", [(tx, ty, tz + tr + 0.006), (tx, ty, tz + tr + 0.042), (cx - hx * 0.82, ty, hall_h - 0.004)], bevel_depth=0.009, mat=m_silver, resolution=5)
        bh.add_bolted_flange(f"ChemRoofFlange_{t_idx}", 0.018, 0.010, (cx - hx * 0.82, ty, hall_h + 0.004), m_dark, m_silver, bolts=6)

    # 7. Arched SE cargo loading bay with warm double hangar doors & subtle spill light
    by = 0.125
    bay = bh.add_cyl("CargoBayArch", 0.078, 0.140, (cx + hx + 0.048, by, 0.012), m_silver, rotation=(0.0, math.pi / 2.0, 0.0), vertices=24)
    iso._clip_mesh_above_ground(bay, 0.0)
    door_x = cx + hx + 0.120
    iso.add_cube("CargoDoorFrame", scale=(0.016, 0.114, 0.078), location=(door_x, by, 0.040), mat=m_dark, bevel=0.002)
    for dy in (-0.026, 0.026):
        iso.add_cube(f"CargoDoorLeaf_{dy:.2f}", scale=(0.016, 0.044, 0.064), location=(door_x + 0.006, by + dy, 0.036), mat=m_bay_glow, bevel=0.001)
    lt_d = bpy.data.lights.new("CargoBayGlow", type="POINT")
    lt_d.energy = 0.28
    lt_d.color = (1.0, 0.82, 0.28)
    lt_d.shadow_soft_size = 0.06
    lt_o = bpy.data.objects.new("CargoBayGlow", lt_d)
    lt_o.location = (door_x + 0.045, by, 0.058)
    iso.link_obj(lt_o)

    # 8. Subtle pale steam wisps venting smoothly from both silo exhaust vents (kept well inside T=0)
    puffs = []
    for s_idx, (sx, sy, sh) in enumerate(((-0.085, 0.255, 0.355), (0.085, 0.255, 0.330))):
        for pi in range(2):
            pm, pmix = make_steam_material(f"mat_sf_steam_{s_idx}_{pi}")
            pf = bh.add_sphere(f"SiloSteam_{s_idx}_{pi}", 0.020, (sx, sy, sh + 0.055), pm, segments=10, rings=8)
            pf.visible_shadow = False
            puffs.append((pf, pmix, (sx, sy, sh + 0.045), (s_idx * 0.25 + pi * 0.5) % 1.0))

    return {
        "bay_glow_bsdf": bay_glow_bsdf,
        "bay_light": lt_d,
        "sky_pulse_bsdf": sky_pulse_bsdf,
        "dot_cyan_bsdf": dot_cyan_bsdf,
        "puffs": puffs,
    }


def main() -> int:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    anim = build_surface_factory()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        w = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        w_weld = 0.5 + 0.5 * math.sin(4.0 * math.pi * t + 0.5)
        iso.set_input(anim["bay_glow_bsdf"], ("Emission Strength",), 1.85 + 1.3 * w)
        anim["bay_light"].energy = 0.18 + 0.20 * w
        iso.set_input(anim["sky_pulse_bsdf"], ("Emission Strength",), 1.65 + 1.2 * w_weld)
        iso.set_input(anim["dot_cyan_bsdf"], ("Emission Strength",), 0.9 + 1.4 * (1.0 - w))
        for pf, pmix, (ox, oy, oz), phase in anim["puffs"]:
            ph = (t + phase) % 1.0
            sc = 0.60 + 0.90 * ph
            fade = math.sin(math.pi * ph)
            pf.location = (ox + 0.018 * ph, oy + 0.010 * ph, oz + 0.088 * ph)
            pf.scale = (sc, sc, sc * 0.72)
            pmix.inputs["Fac"].default_value = 0.26 * fade
        out_path = FRAMES_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {FRAMES_DIR}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
