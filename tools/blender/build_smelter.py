#!/usr/bin/env python3
"""High-detail 256x256 HD animated Blender 4.0 builder for OutpostHD Smelter (6f loop).

Faithful rebuild matched directly to assets/ui/guide_structures/smelter.png and
data/structures/smelter.png:
  - True deep molten crimson-red furnace cavity (hollow 3D box + internal red point light
    + floor ember slag chunks) and 4 narrow vertical crimson-red louvered SW furnace bays
    with electric cobalt-blue lower cooling intakes.
  - Sloped olive-charcoal armored bunker with roof seam ribs, notched circular crucible
    hatch collar, and dual upper SE armored doors.
  - Twin stepped charcoal smokestacks with flush painted ochre-yellow bands and open bores.
  - Blue-grey spherical tank with dark navy equatorial belt, riveted polar collar ring,
    crimson clamping strap, orange A-frame tripod cradle with cross-brace ring, curved
    ground perimeter pipe, green vertical manifold pipes, and rigid 90-deg flanged transfer duct.
  - Ground-clipped flush colony tube arms matched pixel-for-pixel to build_tubes_hd.py.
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "smelter")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def _add_ladder(
    name: str,
    p_bot: tuple[float, float, float],
    p_top: tuple[float, float, float],
    side_dir: tuple[float, float, float],
    width: float,
    rungs: int,
    mat: bpy.types.Material,
) -> None:
    """Thin vertical maintenance ladder between p_bot and p_top along side_dir."""
    hw = width * 0.5
    sx, sy, sz = side_dir
    for si, sign in enumerate((-1.0, 1.0)):
        b0 = (p_bot[0] + sx * hw * sign, p_bot[1] + sy * hw * sign, p_bot[2] + sz * hw * sign)
        t0 = (p_top[0] + sx * hw * sign, p_top[1] + sy * hw * sign, p_top[2] + sz * hw * sign)
        _add_rigid_pipe_segment(f"{name}_Rail_{si}", b0, t0, 0.0038, mat, vertices=8)
    for ri in range(rungs):
        f = (ri + 0.5) / float(rungs)
        cx = p_bot[0] + (p_top[0] - p_bot[0]) * f
        cy = p_bot[1] + (p_top[1] - p_bot[1]) * f
        cz = p_bot[2] + (p_top[2] - p_bot[2]) * f
        l_p = (cx - sx * hw, cy - sy * hw, cz - sz * hw)
        r_p = (cx + sx * hw, cy + sy * hw, cz + sz * hw)
        _add_rigid_pipe_segment(f"{name}_Rung_{ri}", l_p, r_p, 0.0026, mat, vertices=6)


def _add_polar_ring(
    name: str,
    center: tuple[float, float, float],
    sphere_r: float,
    z_frac: float,
    band_h: float,
    thick: float,
    mat: bpy.types.Material,
    segs: int = 32,
) -> bpy.types.Object:
    """Create a flush latitude band hugging a sphere of radius sphere_r."""
    bm = bmesh.new()
    z0 = z_frac * sphere_r - band_h * 0.5
    z1 = z_frac * sphere_r + band_h * 0.5
    r0 = math.sqrt(max(1e-5, sphere_r * sphere_r - z0 * z0)) + thick
    r1 = math.sqrt(max(1e-5, sphere_r * sphere_r - z1 * z1)) + thick
    r0i = r0 - thick - 0.002
    r1i = r1 - thick - 0.002
    rings = []
    for rad, z in ((r0, z0), (r1, z1), (r1i, z1), (r0i, z0)):
        ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            ring.append(bm.verts.new((math.cos(a) * rad, math.sin(a) * rad, z)))
        rings.append(ring)
    for ri in range(4):
        rn = (ri + 1) % 4
        for s in range(segs):
            sn = (s + 1) % segs
            bm.faces.new((rings[ri][s], rings[ri][sn], rings[rn][sn], rings[rn][s]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = center
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    iso.set_smooth(obj, 42.0)
    return obj


def _add_rigid_pipe_segment(
    name: str,
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    radius: float,
    mat: bpy.types.Material,
    vertices: int = 12,
) -> bpy.types.Object:
    from mathutils import Vector

    v0 = Vector(p0)
    v1 = Vector(p1)
    diff = v1 - v0
    length = diff.length
    mid = (v0 + v1) * 0.5
    rot = diff.normalized().to_track_quat("Z", "Y").to_euler()
    return bh.add_cyl(name, radius, length, (mid.x, mid.y, mid.z), mat, rotation=(rot.x, rot.y, rot.z), vertices=vertices)


def _add_flat_band(
    name: str,
    radius: float,
    height: float,
    location: tuple[float, float, float],
    mat: bpy.types.Material,
    vertices: int = 20,
) -> bpy.types.Object:
    return bh.add_cyl(name, radius, height, location, mat, vertices=vertices)


def _add_hollow_chimney_top(
    name: str,
    outer_r: float,
    inner_r: float,
    height: float,
    location: tuple[float, float, float],
    mat_outer: bpy.types.Material,
    mat_inner: bpy.types.Material,
    segs: int = 20,
) -> None:
    """Chimney crown with recessed dark hollow bore."""
    bm = bmesh.new()
    bot_o, top_o, top_i, bot_i = [], [], [], []
    z_bot = -height * 0.5
    z_top = height * 0.5
    for s in range(segs):
        a = 2.0 * math.pi * s / segs
        ca, sa = math.cos(a), math.sin(a)
        bot_o.append(bm.verts.new((ca * outer_r, sa * outer_r, z_bot)))
        top_o.append(bm.verts.new((ca * outer_r, sa * outer_r, z_top)))
        top_i.append(bm.verts.new((ca * inner_r, sa * inner_r, z_top)))
        bot_i.append(bm.verts.new((ca * inner_r, sa * inner_r, z_top - 0.025)))
    for s in range(segs):
        sn = (s + 1) % segs
        bm.faces.new((bot_o[s], bot_o[sn], top_o[sn], top_o[s]))
        bm.faces.new((top_o[s], top_o[sn], top_i[sn], top_i[s]))
        bm.faces.new((top_i[s], top_i[sn], bot_i[sn], bot_i[s]))
    bm.faces.new(list(reversed(bot_i)))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = location
    iso.link_obj(obj)
    obj.data.materials.append(mat_outer)
    iso.set_smooth(obj, 42.0)
    # Dark interior cap disc
    bh.add_cyl(f"{name}_Bore", inner_r * 0.96, 0.008, (location[0], location[1], location[2] + z_top - 0.014), mat_inner, vertices=segs)


def _add_notched_hatch_collar(
    center: tuple[float, float, float],
    outer_r: float,
    inner_r: float,
    height: float,
    mat_outer: bpy.types.Material,
    mat_dark: bpy.types.Material,
) -> None:
    """Iconic notched/tabbed circular crucible hatch collar on the smelter roof."""
    cx, cy, cz = center
    # Dark recessed circular crucible pit
    bh.add_cyl("RoofHatchPit", inner_r * 1.05, 0.012, (cx, cy, cz - 0.002), mat_dark, vertices=22)
    # Raised segmented metallic collar ring leaving a front-right notch
    bm = bmesh.new()
    segs = 18
    a_start = math.radians(-20.0)
    a_end = math.radians(295.0)
    pts_o_b, pts_o_t, pts_i_t, pts_i_b = [], [], [], []
    for i in range(segs + 1):
        a = a_start + (a_end - a_start) * (i / float(segs))
        ca, sa = math.cos(a), math.sin(a)
        pts_o_b.append(bm.verts.new((ca * outer_r, sa * outer_r, 0.0)))
        pts_o_t.append(bm.verts.new((ca * outer_r, sa * outer_r, height)))
        pts_i_t.append(bm.verts.new((ca * inner_r, sa * inner_r, height)))
        pts_i_b.append(bm.verts.new((ca * inner_r, sa * inner_r, 0.0)))
    for i in range(segs):
        bm.faces.new((pts_o_b[i], pts_o_b[i + 1], pts_o_t[i + 1], pts_o_t[i]))
        bm.faces.new((pts_o_t[i], pts_o_t[i + 1], pts_i_t[i + 1], pts_i_t[i]))
        bm.faces.new((pts_i_t[i], pts_i_t[i + 1], pts_i_b[i + 1], pts_i_b[i]))
        bm.faces.new((pts_i_b[i], pts_i_b[i + 1], pts_o_b[i + 1], pts_o_b[i]))
    bm.faces.new((pts_i_b[0], pts_o_b[0], pts_o_t[0], pts_i_t[0]))
    bm.faces.new((pts_o_b[-1], pts_i_b[-1], pts_i_t[-1], pts_o_t[-1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("RoofHatchCollar_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    collar = bpy.data.objects.new("RoofHatchCollar", mesh)
    collar.location = (cx, cy, cz)
    iso.link_obj(collar)
    collar.data.materials.append(mat_outer)
    iso.set_smooth(collar, 36.0)
    # 3 locking lugs around the collar rim
    for li, deg in enumerate((35.0, 145.0, 245.0)):
        a = math.radians(deg)
        iso.add_cube(
            f"RoofHatchLug_{li}",
            scale=(0.018, 0.018, 0.016),
            location=(cx + math.cos(a) * (outer_r + 0.002), cy + math.sin(a) * (outer_r + 0.002), cz + height * 0.55),
            rotation=(0.0, 0.0, a),
            mat=mat_outer,
            bevel=0.002,
        )


def build_smelter() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    # Calibrated linear RGB palette matched to assets/ui/guide_structures/smelter.png
    # Hero-tier physical material separation: cast armor vs matte soot vs rough concrete vs glossy painted tank
    m_body = iso.make_metal_material("m_body", (0.132, 0.128, 0.096), metallic=0.38, roughness=0.58, noise_scale=44.0, bump_strength=0.11, color_var=0.15, dust_factor=0.18)
    m_body_sw = iso.make_metal_material("m_body_sw", (0.090, 0.088, 0.066), metallic=0.36, roughness=0.60, noise_scale=46.0, bump_strength=0.12, color_var=0.14, dust_factor=0.20)
    m_body_lit = iso.make_metal_material("m_body_lit", (0.182, 0.178, 0.134), metallic=0.40, roughness=0.48, noise_scale=48.0, bump_strength=0.10, color_var=0.14, dust_factor=0.10)
    m_dark = iso.make_metal_material("m_dark", (0.036, 0.038, 0.036), metallic=0.56, roughness=0.52, noise_scale=52.0, bump_strength=0.14, color_var=0.12, dust_factor=0.16)
    m_grate = iso.make_metal_material("m_grate", (0.072, 0.074, 0.068), metallic=0.62, roughness=0.46, noise_scale=68.0, bump_strength=0.16, color_var=0.12, dust_factor=0.14)
    m_soot = iso.make_metal_material("m_soot", (0.016, 0.015, 0.014), metallic=0.05, roughness=0.92, noise_scale=58.0, bump_strength=0.18, color_var=0.12, dust_factor=0.04)
    m_bore = iso.make_metal_material("m_bore", (0.005, 0.005, 0.005), metallic=0.05, roughness=0.95, color_var=0.02, dust_factor=0.0)
    m_steel = iso.make_metal_material("m_steel", (0.19, 0.20, 0.19), metallic=0.55, roughness=0.46, noise_scale=54.0, bump_strength=0.10, color_var=0.10, dust_factor=0.08)
    m_pipe_steel = iso.make_metal_material("m_pipe_steel", (0.50, 0.52, 0.52), metallic=0.62, roughness=0.28, noise_scale=54.0, bump_strength=0.05, color_var=0.08, dust_factor=0.05)

    # Exact match to build_tubes_hd.py so tubes weld pixel-flush into tubes_hd.png
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_tube_win = bh.make_emissive("m_tube_win", (1.0, 0.72, 0.14), strength=1.25)
    m_apron = iso.make_metal_material("m_apron", (0.18, 0.20, 0.15), metallic=0.04, roughness=0.84, noise_scale=46.0, bump_strength=0.18, color_var=0.14, dust_factor=0.26)
    m_dot_cyan = bh.make_emissive("m_dot_cyan", (0.10, 0.62, 1.0), strength=1.5)

    m_tank = iso.make_metal_material("m_tank", (0.36, 0.43, 0.52), metallic=0.28, roughness=0.34, noise_scale=52.0, bump_strength=0.04, color_var=0.09, dust_factor=0.06)
    m_navy = iso.make_metal_material("m_navy", (0.022, 0.036, 0.115), metallic=0.42, roughness=0.38, noise_scale=54.0, bump_strength=0.05, color_var=0.08, dust_factor=0.05)
    m_red_strap = iso.make_metal_material("m_red_strap", (0.72, 0.032, 0.015), metallic=0.24, roughness=0.34, color_var=0.06, dust_factor=0.04)
    m_orange = iso.make_metal_material("m_orange", (0.72, 0.30, 0.025), metallic=0.28, roughness=0.40, color_var=0.08, dust_factor=0.08)
    m_yellow = iso.make_metal_material("m_yellow", (0.84, 0.62, 0.030), metallic=0.20, roughness=0.42, color_var=0.08, dust_factor=0.06)
    m_green = iso.make_metal_material("m_green", (0.10, 0.44, 0.11), metallic=0.26, roughness=0.42, color_var=0.08, dust_factor=0.08)
    m_pipe_ground = iso.make_metal_material("m_pipe_ground", (0.42, 0.44, 0.34), metallic=0.34, roughness=0.48, color_var=0.10, dust_factor=0.16)

    # TRUE DEEP MOLTEN RED (high R:G ratio so it stays crimson-red, NEVER yellow-orange!)
    m_chamber_wall = iso.make_metal_material("m_chamber_wall", (0.20, 0.006, 0.002), metallic=0.12, roughness=0.76, color_var=0.10, dust_factor=0.0)
    ch_bsdf = next((n for n in m_chamber_wall.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if ch_bsdf is not None:
        iso.set_input(ch_bsdf, ("Emission Color", "Emission"), (0.55, 0.006, 0.001, 1.0))
        iso.set_input(ch_bsdf, ("Emission Strength",), 0.28)
    m_red_mats = []
    red_bsdfs = []
    m_blue_mats = []
    blue_bsdfs = []
    for k in range(4):
        rm, rb = iso.make_emissive_material(f"m_red_{k}", (1.0, 0.010, 0.002), strength=1.45)
        bm, bb = iso.make_emissive_material(f"m_blue_{k}", (0.04, 0.32, 1.0), strength=1.35)
        m_red_mats.append(rm)
        red_bsdfs.append(rb)
        m_blue_mats.append(bm)
        blue_bsdfs.append(bb)
    m_mouth_back, mouth_back_bsdf = iso.make_emissive_material("m_mouth_back", (0.88, 0.008, 0.001), strength=1.20)
    m_ember_core, ember_bsdf = iso.make_emissive_material("m_ember_core", (1.0, 0.14, 0.006), strength=2.15)

    # ------------------------------------------------------------------
    # 1. Ground-clipped flush colony tube arms matching build_tubes_hd.py
    # ------------------------------------------------------------------
    bh.add_flush_colony_tube_arm(
        "ArmSW", "S", start_r=0.115, end_r=0.495,
        m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_tube_win,
        m_apron=m_apron, m_dot=m_dot_cyan,
        add_sleeve=True, add_window=True, add_end_cap=True, win_r_offset=0.105,
    )
    bh.add_flush_colony_tube_arm(
        "ArmSE", "E", start_r=0.265, end_r=0.495,
        m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_tube_win,
        m_apron=m_apron,
        add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.095,
    )
    bh.add_flush_colony_tube_arm(
        "ArmNE", "N", start_r=0.185, end_r=0.495,
        m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_tube_win,
        m_apron=m_apron,
        add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.100,
    )
    bh.add_flush_colony_tube_arm(
        "ArmNW", "W", start_r=0.330, end_r=0.495,
        m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_tube_win,
        m_apron=m_apron,
        add_sleeve=False, add_window=False, add_end_cap=True,
    )

    # ------------------------------------------------------------------
    # 2. Main sloped trapezoidal olive-charcoal furnace bunker
    # ------------------------------------------------------------------
    bx, by = 0.06, 0.04
    bot_x, bot_y = 0.46, 0.345
    top_x, top_y = 0.36, 0.235
    b_h = 0.242
    bh.add_trapezoid_bunker("FurnaceBunker", bot_x=bot_x, bot_y=bot_y, top_x=top_x, top_y=top_y, height=b_h, location=(bx, by, 0.0), mat=m_body, bevel=0.010)

    # Roof panel seam ribs + perimeter armor trim & bolts
    iso.add_cube("RoofSeamL", scale=(0.009, 0.220, 0.006), location=(bx - 0.095, by, b_h + 0.001), mat=m_dark, bevel=0.001)
    iso.add_cube("RoofSeamR", scale=(0.009, 0.220, 0.006), location=(bx + 0.045, by, b_h + 0.001), mat=m_dark, bevel=0.001)
    iso.add_cube("RoofSeamMid", scale=(0.34, 0.009, 0.006), location=(bx, by - 0.055, b_h + 0.001), mat=m_dark, bevel=0.001)
    for pi_name, p_sc, p_loc in (
        ("RoofTrimF", (top_x + 0.006, 0.012, 0.010), (bx, by - top_y * 0.5 + 0.004, b_h + 0.002)),
        ("RoofTrimB", (top_x + 0.006, 0.012, 0.010), (bx, by + top_y * 0.5 - 0.004, b_h + 0.002)),
        ("RoofTrimL", (0.012, top_y + 0.006, 0.010), (bx - top_x * 0.5 + 0.004, by, b_h + 0.002)),
        ("RoofTrimR", (0.012, top_y + 0.006, 0.010), (bx + top_x * 0.5 - 0.004, by, b_h + 0.002)),
    ):
        iso.add_cube(pi_name, scale=p_sc, location=p_loc, mat=m_body_lit, bevel=0.002)
    for b_i, b_x in enumerate((-0.14, -0.07, 0.0, 0.07, 0.14)):
        for s_y, sy_tag in ((-top_y * 0.5 + 0.004, "F"), (top_y * 0.5 - 0.004, "B")):
            bh.add_cyl(f"RoofBolt_{sy_tag}_{b_i}", 0.0045, 0.006, (bx + b_x, by + s_y, b_h + 0.007), m_dark, vertices=6)

    # Corner armor gussets strengthening the sloped bunker edges
    for ci, (sx_g, sy_g) in enumerate(((-1.0, -1.0), (1.0, -1.0), (-1.0, 1.0), (1.0, 1.0))):
        gx_b = bx + sx_g * (bot_x * 0.5 - 0.006)
        gy_b = by + sy_g * (bot_y * 0.5 - 0.006)
        gx_t = bx + sx_g * (top_x * 0.5 - 0.006)
        gy_t = by + sy_g * (top_y * 0.5 - 0.006)
        _add_rigid_pipe_segment(f"CornerGusset_{ci}", (gx_b, gy_b, 0.010), (gx_t, gy_t, b_h - 0.004), 0.011, m_dark, vertices=6)

    # Iconic notched circular crucible hatch collar on roof center-rear
    _add_notched_hatch_collar((bx - 0.015, by + 0.015, b_h - 0.002), outer_r=0.058, inner_r=0.040, height=0.018, mat_outer=m_body_lit, mat_dark=m_bore)

    # Rooftop grated service catwalk with thin handrails beside the crucible hatch
    cw_x, cw_y, cw_z = bx - 0.015, by - 0.072, b_h + 0.008
    iso.add_cube("CatwalkDeck", scale=(0.140, 0.036, 0.006), location=(cw_x, cw_y, cw_z), mat=m_grate, bevel=0.001)
    for gi in range(7):
        iso.add_cube(f"CatwalkBar_{gi}", scale=(0.003, 0.034, 0.008), location=(cw_x - 0.060 + gi * 0.020, cw_y, cw_z + 0.001), mat=m_dark, bevel=0.0005)
    for pi_x in (-0.064, -0.021, 0.021, 0.064):
        _add_rigid_pipe_segment(f"CatPost_{pi_x:+.3f}", (cw_x + pi_x, cw_y - 0.016, cw_z), (cw_x + pi_x, cw_y - 0.016, cw_z + 0.028), 0.0026, m_steel, vertices=6)
    _add_rigid_pipe_segment("CatRailTop", (cw_x - 0.064, cw_y - 0.016, cw_z + 0.028), (cw_x + 0.064, cw_y - 0.016, cw_z + 0.028), 0.0028, m_steel, vertices=8)
    _add_rigid_pipe_segment("CatRailMid", (cw_x - 0.064, cw_y - 0.016, cw_z + 0.014), (cw_x + 0.064, cw_y - 0.016, cw_z + 0.014), 0.0020, m_dark, vertices=6)

    # Small vertical maintenance ladder on the NE-right bunker wall near the smokestacks
    _add_ladder(
        "RoofLadder",
        p_bot=(bx + bot_x * 0.5 - 0.006, by + 0.125, 0.018),
        p_top=(bx + top_x * 0.5 + 0.004, by + 0.105, b_h + 0.004),
        side_dir=(0.0, 1.0, 0.0),
        width=0.028,
        rungs=8,
        mat=m_steel,
    )

    # Dual raised chamfered armored hatch doors on upper SE slope (+X) with hinges, handles & warning trim
    slope_ry = math.atan2((bot_x - top_x) * 0.5, b_h)
    for di, dy_off in enumerate((-0.058, 0.058)):
        z_d = 0.188
        x_d = bx + (bot_x * 0.5) - ((bot_x - top_x) * 0.5) * (z_d / b_h) + 0.002
        d_root = iso.add_cube(f"UpperDoorFrame_{di}", scale=(0.018, 0.072, 0.070), location=(x_d, by + dy_off, z_d), rotation=(0.0, -slope_ry, 0.0), mat=m_dark, bevel=0.002)
        d_leaf = iso.add_cube(f"UpperDoor_{di}", scale=(0.016, 0.056, 0.056), location=(0.006, 0.0, 0.0), mat=m_body_lit, bevel=0.003)
        d_leaf.parent = d_root
        d_trim = iso.add_cube(f"UpperDoorTrim_{di}", scale=(0.006, 0.050, 0.007), location=(0.013, 0.0, -0.021), mat=m_yellow, bevel=0.001)
        d_trim.parent = d_root
        d_hdl = iso.add_cube(f"UpperDoorHandle_{di}", scale=(0.008, 0.006, 0.018), location=(0.015, 0.016 if di == 0 else -0.016, 0.0), mat=m_steel, bevel=0.001)
        d_hdl.parent = d_root
        for hi, hz in enumerate((-0.016, 0.016)):
            hinge = bh.add_cyl(f"UpperDoorHinge_{di}_{hi}", 0.0042, 0.012, (0.012, -0.027 if di == 0 else 0.027, hz), m_dark, vertices=8)
            hinge.parent = d_root

    # ------------------------------------------------------------------
    # 3. SW sloped face (-Y): 5 buttress ribs + 4 deep recessed vertical red/blue furnace bays
    # ------------------------------------------------------------------
    slope_rx = math.atan2((bot_y - top_y) * 0.5, b_h)
    wall_y_mid = by - (bot_y * 0.5 - ((bot_y - top_y) * 0.5) * 0.48)
    for ri in range(5):
        rx = bx - 0.190 + ri * 0.095
        iso.add_cube(
            f"SwRib_{ri}",
            scale=(0.032, 0.020, 0.224),
            location=(rx, wall_y_mid - 0.003, 0.112),
            rotation=(-slope_rx, 0.0, 0.0),
            mat=m_body_sw,
            bevel=0.003,
        )

    for k in range(4):
        vx = bx - 0.1425 + k * 0.095
        bay_root = iso.add_cube(
            f"SwBayBack_{k}",
            scale=(0.058, 0.020, 0.206),
            location=(vx, wall_y_mid - 0.004, 0.106),
            rotation=(-slope_rx, 0.0, 0.0),
            mat=m_dark,
            bevel=0.002,
        )
        # Top dark circular flanged exhaust cap with bolts
        cap_fl = bh.add_cyl(f"SwCapFlange_{k}", 0.019, 0.006, (0.0, -0.010, 0.076), m_dark, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=12)
        cap_fl.parent = bay_root
        cap = bh.add_cyl(f"SwCap_{k}", 0.015, 0.016, (0.0, -0.013, 0.076), m_body_lit, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=12)
        cap.parent = bay_root
        cap_hole = bh.add_cyl(f"SwCapHole_{k}", 0.0085, 0.018, (0.0, -0.015, 0.076), m_soot, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=10)
        cap_hole.parent = bay_root
        for bi in range(4):
            ba = math.pi * 0.5 * bi + math.pi * 0.25
            cb = bh.add_cyl(f"SwCapBolt_{k}_{bi}", 0.0022, 0.008, (math.cos(ba) * 0.0165, -0.012, 0.076 + math.sin(ba) * 0.0165), m_steel, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=6)
            cb.parent = bay_root

        # Narrow vertical recessed crimson-red grille: 2 thin glowing crimson bars + horizontal louver fins + center dark mullion
        rm = m_red_mats[k]
        for side in (-1.0, 1.0):
            bar = iso.add_cube(
                f"SwRedBar_{k}_{int(side)}",
                scale=(0.012, 0.012, 0.056),
                location=(side * 0.0085, -0.013, 0.014),
                mat=rm,
                bevel=0.001,
            )
            bar.parent = bay_root
        for li, lz in enumerate((-0.006, 0.008, 0.022, 0.036)):
            lv = iso.add_cube(f"SwLouver_{k}_{li}", scale=(0.032, 0.008, 0.0032), location=(0.0, -0.016, lz), mat=m_dark, bevel=0.0005)
            lv.parent = bay_root
        mull = iso.add_cube(f"SwRedMull_{k}", scale=(0.0045, 0.016, 0.060), location=(0.0, -0.016, 0.014), mat=m_dark, bevel=0.001)
        mull.parent = bay_root

        # Compact recessed electric cobalt-blue intake vent near the base with louver bar
        bm_mat = m_blue_mats[k]
        blue_v = iso.add_cube(
            f"SwBlueVent_{k}",
            scale=(0.030, 0.010, 0.042),
            location=(0.0, -0.012, -0.066),
            mat=bm_mat,
            bevel=0.001,
        )
        blue_v.parent = bay_root
        blue_l = iso.add_cube(f"SwBlueLouver_{k}", scale=(0.034, 0.006, 0.004), location=(0.0, -0.015, -0.066), mat=m_dark, bevel=0.0005)
        blue_l.parent = bay_root

    # Subtle warm red spill light tucked close to the SW buttresses & louvers (keeps tube sleeve neutral)
    sw_light_data = bpy.data.lights.new("SwBayRedSpill", type="POINT")
    sw_light_data.color = (1.0, 0.020, 0.004)
    sw_light_data.energy = 0.06
    sw_light_data.shadow_soft_size = 0.04
    sw_light = bpy.data.objects.new("SwBayRedSpill", sw_light_data)
    sw_light.location = (bx, wall_y_mid - 0.026, 0.135)
    iso.link_obj(sw_light)

    # ------------------------------------------------------------------
    # 4. Real 3D HOLLOW recessed molten-red furnace mouth (SE face, +X)
    # ------------------------------------------------------------------
    mouth_z = 0.088
    mouth_x = bx + (bot_x * 0.5) - ((bot_x - top_x) * 0.5) * (mouth_z / b_h)
    mouth_pivot = bpy.data.objects.new("MouthPivot", None)
    mouth_pivot.location = (mouth_x + 0.002, by, mouth_z)
    mouth_pivot.rotation_euler = (0.0, -slope_ry, 0.0)
    iso.link_obj(mouth_pivot)

    fw, fh = 0.146, 0.126
    bar_t = 0.022
    fl_d = 0.028
    # 4 separate beveled steel flange perimeter bars forming an OPEN frame
    for b_name, sc, loc in (
        ("FlangeTop", (fl_d, fw, bar_t), (fl_d * 0.45, 0.0, fh * 0.5 - bar_t * 0.5)),
        ("FlangeBot", (fl_d, fw, bar_t), (fl_d * 0.45, 0.0, -fh * 0.5 + bar_t * 0.5)),
        ("FlangeL", (fl_d, bar_t, fh - bar_t * 2.0), (fl_d * 0.45, -fw * 0.5 + bar_t * 0.5, 0.0)),
        ("FlangeR", (fl_d, bar_t, fh - bar_t * 2.0), (fl_d * 0.45, fw * 0.5 - bar_t * 0.5, 0.0)),
    ):
        fb = iso.add_cube(b_name, scale=sc, location=loc, mat=m_steel, bevel=0.003)
        fb.parent = mouth_pivot

    # 12 dark hex bolts evenly around the steel flange
    bolt_pts = (
        [(-0.048, fh * 0.5 - 0.011), (-0.016, fh * 0.5 - 0.011), (0.016, fh * 0.5 - 0.011), (0.048, fh * 0.5 - 0.011)]
        + [(-0.048, -fh * 0.5 + 0.011), (-0.016, -fh * 0.5 + 0.011), (0.016, -fh * 0.5 + 0.011), (0.048, -fh * 0.5 + 0.011)]
        + [(-fw * 0.5 + 0.011, -0.020), (-fw * 0.5 + 0.011, 0.020), (fw * 0.5 - 0.011, -0.020), (fw * 0.5 - 0.011, 0.020)]
    )
    for bi, (by_p, bz_p) in enumerate(bolt_pts):
        bolt = bh.add_cyl(f"FlangeBolt_{bi}", 0.0062, 0.014, (fl_d * 0.96, by_p, bz_p), m_dark, rotation=(0.0, math.pi * 0.5, 0.0), vertices=6)
        bolt.parent = mouth_pivot

    # Recessed dark inner flange lip + hollow furnace chamber box walls set INTO the SE face
    in_w, in_h, ch_d = fw - bar_t * 2.0, fh - bar_t * 2.0, 0.068
    for c_name, sc, loc in (
        ("ChBack", (0.012, in_w + 0.01, in_h + 0.01), (-ch_d * 0.45, 0.0, 0.0)),
        ("ChLeft", (ch_d, 0.012, in_h + 0.01), (-0.005, -in_w * 0.5, 0.0)),
        ("ChRight", (ch_d, 0.012, in_h + 0.01), (-0.005, in_w * 0.5, 0.0)),
        ("ChTop", (ch_d, in_w + 0.01, 0.012), (-0.005, 0.0, in_h * 0.5)),
        ("ChFloor", (ch_d, in_w + 0.01, 0.012), (-0.005, 0.0, -in_h * 0.5)),
    ):
        cw = iso.add_cube(c_name, scale=sc, location=loc, mat=m_chamber_wall, bevel=0.001)
        cw.parent = mouth_pivot

    # Soot hood lip above the open furnace mouth + molten pouring sill & grate bars
    hood = iso.add_cube("MouthSootHood", scale=(0.042, fw + 0.010, 0.012), location=(fl_d * 0.62, 0.0, fh * 0.5 + 0.004), mat=m_soot, bevel=0.002)
    hood.parent = mouth_pivot
    sill = iso.add_cube("MouthPourSill", scale=(0.048, fw * 0.88, 0.009), location=(fl_d * 0.68, 0.0, -fh * 0.5 + 0.004), mat=m_dark, bevel=0.002)
    sill.parent = mouth_pivot
    for gi in range(4):
        gy = -0.030 + gi * 0.020
        gr = iso.add_cube(f"MouthGrate_{gi}", scale=(0.008, 0.0045, in_h * 0.28), location=(fl_d * 0.52, gy, -in_h * 0.34), mat=m_dark, bevel=0.0005)
        gr.parent = mouth_pivot

    # Recessed deep ruby interior back wall + dark soot ceiling/sides + hot molten orange-red floor bed
    back_glow = iso.add_cube("MouthBackGlow", scale=(0.012, in_w * 0.92, in_h * 0.84), location=(-0.026, 0.0, -0.004), mat=m_mouth_back, bevel=0.001)
    back_glow.parent = mouth_pivot
    floor_pool = iso.add_cube("MouthEmberPool", scale=(0.046, in_w * 0.90, 0.012), location=(0.002, 0.0, -in_h * 0.41), mat=m_ember_core, bevel=0.002)
    floor_pool.parent = mouth_pivot
    # Denser 9-chunk 2-tier slag bed inside the hollow SE furnace mouth
    ember_specs = (
        (-0.004, -0.030, 0.011, 0.000),
        (0.008, -0.012, 0.013, 0.002),
        (-0.001, 0.010, 0.011, 0.001),
        (0.010, 0.029, 0.012, 0.002),
        (0.015, -0.022, 0.009, 0.000),
        (0.003, 0.002, 0.014, 0.003),
        (-0.006, 0.024, 0.009, 0.011),
        (0.005, -0.020, 0.008, 0.012),
        (0.002, 0.008, 0.010, 0.013),
    )
    for ei, (ex, ey, er, ez_off) in enumerate(ember_specs):
        ch = bh.add_sphere(f"Ember_{ei}", er, (ex, ey, -in_h * 0.30 + ez_off), m_ember_core if ei % 2 == 0 else m_mouth_back, scale=(1.1, 1.0, 0.65), segments=8, rings=6)
        ch.parent = mouth_pivot

    # Internal red Cycles point light illuminating the open mouth & bolted flange lip
    mouth_light_data = bpy.data.lights.new("FurnaceRedLight", type="POINT")
    mouth_light_data.color = (1.0, 0.028, 0.002)
    mouth_light_data.energy = 0.55
    mouth_light_data.shadow_soft_size = 0.024
    mouth_light = bpy.data.objects.new("FurnaceRedLight", mouth_light_data)
    mouth_light.location = (mouth_x + 0.008, by, mouth_z - 0.018)
    iso.link_obj(mouth_light)

    # ------------------------------------------------------------------
    # 5. Twin stepped charcoal smokestacks (flush painted ochre-yellow bands, open hollow bore)
    # ------------------------------------------------------------------
    # Twin stepped charcoal smokestacks: bolted base flanges, cooling ribs, expansion joints
    # + 4 staggered translucent smoke puffs per stack (kept safely inside frame so border_a == 0)
    smoke_items = []
    for idx, sy in enumerate((-0.022, 0.094)):
        sx = bx + 0.095
        # Bolted octagonal base flange
        bh.add_cyl(f"StackBaseFlange_{idx}", 0.050, 0.016, (sx, sy, 0.240), m_steel, vertices=16)
        for bi in range(8):
            ba = 2.0 * math.pi * bi / 8.0
            bh.add_cyl(f"StackBaseBolt_{idx}_{bi}", 0.0034, 0.010, (sx + math.cos(ba) * 0.044, sy + math.sin(ba) * 0.044, 0.250), m_dark, vertices=6)
        bh.add_cyl(f"StackBase_{idx}", 0.040, 0.072, (sx, sy, 0.260), m_dark, vertices=22)
        # 4 vertical cooling ribs on lower stack body
        for ri in range(4):
            ra = math.pi * 0.5 * ri + math.pi * 0.25
            iso.add_cube(f"StackRib_{idx}_{ri}", scale=(0.006, 0.006, 0.048), location=(sx + math.cos(ra) * 0.040, sy + math.sin(ra) * 0.040, 0.268), rotation=(0.0, 0.0, ra), mat=m_steel, bevel=0.001)
        _add_flat_band(f"StackYLow_{idx}", 0.0416, 0.026, (sx, sy, 0.274), m_yellow, vertices=22)
        bh.add_cone(f"StackNeck_{idx}", 0.040, 0.023, 0.050, (sx, sy, 0.320), m_dark, vertices=22)
        # Flanged expansion joint collar
        bh.add_cyl(f"StackExpFlange_{idx}", 0.029, 0.010, (sx, sy, 0.354), m_steel, vertices=20)
        bh.add_cyl(f"StackTop_{idx}", 0.023, 0.118, (sx, sy, 0.402), m_soot if idx == 0 else m_dark, vertices=22)
        _add_flat_band(f"StackYHigh_{idx}", 0.0244, 0.024, (sx, sy, 0.436), m_yellow, vertices=22)
        _add_hollow_chimney_top(f"StackRim_{idx}", outer_r=0.0245, inner_r=0.0155, height=0.028, location=(sx, sy, 0.474), mat_outer=m_soot, mat_inner=m_bore, segs=22)
        for pi in range(4):
            smat, smix = bh.make_smoke_material(f"m_smoke_{idx}_{pi}", (0.14, 0.13, 0.12), alpha=0.0)
            pobj = bh.add_sphere(f"Smoke_{idx}_{pi}", 0.019, (sx, sy, 0.490), smat, segments=10, rings=8)
            smoke_items.append((pobj, smix, sx, sy, idx, pi))

    # ------------------------------------------------------------------
    # 6. High-detail left spherical blue-grey storage tank
    # ------------------------------------------------------------------
    tx, ty, tz, tr = -0.235, -0.145, 0.172, 0.114
    bh.add_sphere("Tank", tr, (tx, ty, tz), m_tank, segments=28, rings=18)
    # Flush dark navy equatorial belt
    _add_polar_ring("TankNavyBelt", (tx, ty, tz), tr, z_frac=-0.06, band_h=0.048, thick=0.004, mat=m_navy, segs=32)
    # Upper polar dark navy collar ring studded with 12 silver-grey rivets/windows
    _add_polar_ring("TankPolarRing", (tx, ty, tz), tr, z_frac=0.66, band_h=0.026, thick=0.004, mat=m_navy, segs=28)
    rr_riv = math.sqrt(max(1e-5, tr * tr - (0.66 * tr) ** 2)) + 0.005
    for ri in range(12):
        a = 2.0 * math.pi * ri / 12.0
        iso.add_cube(
            f"TankRivet_{ri}",
            scale=(0.011, 0.011, 0.011),
            location=(tx + math.cos(a) * rr_riv, ty + math.sin(a) * rr_riv, tz + 0.66 * tr),
            rotation=(0.0, 0.0, a),
            mat=m_steel,
            bevel=0.001,
        )
    # Top polar pipe boss
    bh.add_cyl("TankTopBoss", 0.024, 0.024, (tx, ty, tz + tr + 0.004), m_dark, vertices=14)

    # Crisp flat crimson clamping strap wrapping boldly over front-left meridian + flanking rivet seams
    strap_pts = []
    strap_ang = math.radians(-76.0)
    cs, ss = math.cos(strap_ang), math.sin(strap_ang)
    for si in range(15):
        lat = math.radians(78.0 - si * 10.5)
        sr = (tr + 0.005) * math.cos(lat)
        sz = tz + (tr + 0.005) * math.sin(lat)
        strap_pts.append((tx + cs * sr, ty + ss * sr, sz))
        if si % 2 == 1:
            for s_off in (-0.014, 0.014):
                t_a = strap_ang + s_off / max(0.04, sr)
                iso.add_cube(
                    f"StrapRiv_{si}_{1 if s_off > 0 else 0}",
                    scale=(0.0055, 0.0055, 0.0055),
                    location=(tx + math.cos(t_a) * (sr + 0.0005), ty + math.sin(t_a) * (sr + 0.0005), sz),
                    rotation=(0.0, 0.0, t_a),
                    mat=m_steel,
                    bevel=0.0008,
                )
    iso.add_tube_curve("TankRedStrap", strap_pts, 0.0105, m_red_strap, resolution=5)

    # 4 angled orange-ochre A-frame legs with concrete footing pads, bolted plates, cross-brace ring & diagonals
    leg_pts_top = []
    leg_pts_mid = []
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        p_top = (tx + ca * 0.068, ty + sa * 0.068, tz - 0.062)
        p_bot = (tx + ca * 0.102, ty + sa * 0.102, 0.008)
        p_mid = ((p_top[0] + p_bot[0]) * 0.5, (p_top[1] + p_bot[1]) * 0.5, 0.056)
        leg_pts_top.append(p_top)
        leg_pts_mid.append(p_mid)
        _add_rigid_pipe_segment(f"TLeg_{k}", p_top, p_bot, 0.0115, m_orange, vertices=8)
        iso.add_cube(f"TFootPad_{k}", scale=(0.030, 0.030, 0.012), location=(p_bot[0], p_bot[1], 0.006), rotation=(0.0, 0.0, ang), mat=m_apron, bevel=0.002)
        iso.add_cube(f"TFootPlate_{k}", scale=(0.022, 0.022, 0.005), location=(p_bot[0], p_bot[1], 0.014), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)
    for k in range(4):
        _add_rigid_pipe_segment(f"TBrace_{k}", leg_pts_mid[k], leg_pts_top[(k + 1) % 4], 0.0048, m_orange, vertices=6)
    bh.add_torus("TCradleRing", 0.090, 0.0080, (tx, ty, 0.056), m_orange, major_seg=18, minor_seg=6)

    # Pale grey/olive curved ground perimeter pipe with steel support brackets hugging outer SW/NW base of tank cradle
    perim_pts = [
        (tx - 0.005, ty - 0.135, 0.012),
        (tx - 0.105, ty - 0.112, 0.012),
        (tx - 0.138, ty - 0.02, 0.012),
        (tx - 0.110, ty + 0.082, 0.012),
        (tx - 0.015, ty + 0.122, 0.012),
    ]
    iso.add_tube_curve("TankPerimPipe", perim_pts, 0.013, m_pipe_ground, resolution=6)
    for bi, (px, py, pz) in enumerate(perim_pts[1:-1]):
        iso.add_cube(f"PerimBracket_{bi}", scale=(0.020, 0.020, 0.022), location=(px, py, 0.010), mat=m_dark, bevel=0.002)

    # Front-right dark valve junction box + red valve handwheel + 2 crisp vertical green manifold pipes
    vx, vy = tx + 0.108, ty - 0.044
    iso.add_cube("TankValveBox", scale=(0.042, 0.046, 0.052), location=(vx, vy, 0.136), mat=m_dark, bevel=0.004)
    bh.add_cyl("ValveStem", 0.0038, 0.020, (vx + 0.024, vy, 0.144), m_steel, rotation=(0.0, math.pi * 0.5, 0.0), vertices=8)
    bh.add_torus("ValveWheel", 0.013, 0.0028, (vx + 0.032, vy, 0.144), m_red_strap, rotation=(0.0, math.pi * 0.5, 0.0), major_seg=14, minor_seg=6)
    for gi, goff in enumerate((-0.014, 0.014)):
        bh.add_cyl(f"TankGreenPipe_{gi}", 0.011, 0.125, (vx + 0.006, vy + goff, 0.064), m_green, vertices=10)
        bh.add_cyl(f"TankGreenFlange_{gi}", 0.014, 0.008, (vx + 0.006, vy + goff, 0.106), m_dark, vertices=10)

    # Smooth rigid right-angled overhead transfer pipe from tank top boss -> bolted roof flange collar
    p_a = (tx, ty, tz + tr + 0.010)
    p_b = (tx, ty, 0.356)
    p_c = (bx - 0.065, by - 0.010, 0.356)
    p_d = (bx - 0.065, by - 0.010, b_h - 0.002)
    _add_rigid_pipe_segment("DuctRise", p_a, p_b, 0.0165, m_pipe_steel, vertices=14)
    _add_rigid_pipe_segment("DuctHoriz", p_b, p_c, 0.0165, m_pipe_steel, vertices=14)
    _add_rigid_pipe_segment("DuctDrop", p_c, p_d, 0.0165, m_pipe_steel, vertices=14)
    bh.add_cyl("DuctRoofCollar", 0.028, 0.014, (p_d[0], p_d[1], b_h + 0.004), m_steel, vertices=16)
    for bi in range(6):
        ba = 2.0 * math.pi * bi / 6.0
        bh.add_cyl(f"DuctCollarBolt_{bi}", 0.0030, 0.008, (p_d[0] + math.cos(ba) * 0.023, p_d[1] + math.sin(ba) * 0.023, b_h + 0.012), m_dark, vertices=6)
    bh.add_sphere("DuctElbow1", 0.019, p_b, m_pipe_steel, segments=12, rings=8)
    bh.add_sphere("DuctElbow2", 0.019, p_c, m_pipe_steel, segments=12, rings=8)
    for fi, frac in enumerate((0.33, 0.67)):
        fx = p_b[0] + (p_c[0] - p_b[0]) * frac
        fy = p_b[1] + (p_c[1] - p_b[1]) * frac
        fz = p_b[2]
        _add_rigid_pipe_segment(
            f"DuctFlange_{fi}",
            (fx - (p_c[0] - p_b[0]) * 0.035, fy - (p_c[1] - p_b[1]) * 0.035, fz),
            (fx + (p_c[0] - p_b[0]) * 0.035, fy + (p_c[1] - p_b[1]) * 0.035, fz),
            0.021,
            m_steel,
            vertices=14,
        )

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        # Start wave_a high-mid at frame 0 so frame 0 matches approved Pass 6 richness
        wave_a = 0.5 + 0.5 * math.sin(t * math.pi * 2.0 + 0.6)
        for k in range(4):
            wk = 0.5 + 0.5 * math.sin(t * math.pi * 2.0 - k * (math.pi * 0.5) + 0.6)
            iso.set_input(red_bsdfs[k], ("Emission Strength",), 0.32 + 1.63 * wk)
            iso.set_input(blue_bsdfs[k], ("Emission Strength",), 0.45 + 1.45 * (1.0 - wk))
        iso.set_input(mouth_back_bsdf, ("Emission Strength",), 0.38 + 1.25 * wave_a)
        iso.set_input(ember_bsdf, ("Emission Strength",), 0.85 + 1.65 * wave_a)
        mouth_light_data.energy = 0.15 + 0.65 * wave_a
        for pobj, smix, sx, sy, s_idx, pi in smoke_items:
            ph = (t + pi / 4.0 + s_idx * 0.13) % 1.0
            drift_x = sx + ph * 0.020 + 0.005 * math.sin(ph * math.pi * 2.0)
            drift_y = sy + ph * 0.012
            pz = 0.486 + ph * 0.105
            sc = 0.70 + ph * 0.90
            pobj.location = (drift_x, drift_y, pz)
            pobj.scale = (sc, sc, sc * 0.70)
            # Smooth fade in & fade out peaking ~0.40 mid-rise
            smix.inputs["Fac"].default_value = 0.40 * math.sin(ph * math.pi)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_smelter()
