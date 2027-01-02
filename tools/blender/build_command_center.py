#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD Command Center (16f loop).

Agridome-tier detail upgrade matched directly to assets/ui/guide_structures/command_center.png:
  - Custom bmesh armored dome shell with 8 curved meridian ribs, 3 latitude seam rings,
    raised seam bolt bosses, and octagonal apex service hatch with locking lugs.
  - 4 ground-clipped flush colony tube arms (E/N/W/S) with matte concrete aprons and deep
    electric-blue arched airlock collars casting REAL Cycles blue light onto the dome & drums.
  - Detailed industrial cargo drums on steel pallets (chime rims, rolling hoops, bung caps).
  - True X-braced red-and-white lattice apex mast with 4 bold white microwave relay drums,
    mounting brackets, feed horns, caged pulsing red beacon, and real red spill light.
  - Ribbed olive-grey control tower connected by a grated access bridge, vertical safety
    ladder, copper HVAC riser, framed louver HVAC cube, REAL thin architectural glass
    observation deck enclosing a warmly lit interior ops room, and rotating concave white
    parabolic radar dish with cyan feed tip.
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "command_center")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 16
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def _dome_point(cx: float, cy: float, r: float, z0: float, z_scale: float, theta: float, phi: float) -> tuple[float, float, float]:
    cp, sp = math.cos(phi), math.sin(phi)
    return (cx + math.cos(theta) * r * cp, cy + math.sin(theta) * r * cp, z0 + r * sp * z_scale)


def _add_curved_meridian_rib(
    name: str,
    cx: float,
    cy: float,
    r: float,
    z0: float,
    z_scale: float,
    theta: float,
    phi_start: float,
    phi_end: float,
    width: float,
    thick: float,
    mat: bpy.types.Material,
    steps: int = 12,
) -> bpy.types.Object:
    """Create a solid curved armor rib hugging the exact ellipsoid dome contour."""
    bm = bmesh.new()
    tx, ty = -math.sin(theta), math.cos(theta)
    hw = width * 0.5
    rings = []
    for i in range(steps + 1):
        u = i / float(steps)
        phi = phi_start + (phi_end - phi_start) * u
        px, py, pz = _dome_point(cx, cy, r - 0.002, z0, z_scale, theta, phi)
        ox, oy, oz = _dome_point(cx, cy, r + thick, z0, z_scale, theta, phi)
        rings.append([
            bm.verts.new((px - tx * hw, py - ty * hw, pz)),
            bm.verts.new((px + tx * hw, py + ty * hw, pz)),
            bm.verts.new((ox + tx * hw, oy + ty * hw, oz)),
            bm.verts.new((ox - tx * hw, oy - ty * hw, oz)),
        ])
    for i in range(steps):
        a, b = rings[i], rings[i + 1]
        for k in range(4):
            kn = (k + 1) % 4
            bm.faces.new((a[k], a[kn], b[kn], b[k]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    iso.set_smooth(obj, 36.0)
    return obj


def _add_industrial_drum(
    name: str,
    x: float,
    y: float,
    r: float,
    h: float,
    m_body: bpy.types.Material,
    m_band: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_steel: bpy.types.Material,
) -> None:
    bh.add_cyl(f"{name}_Body", r, h, (x, y, h * 0.5 + 0.006), m_body, vertices=18)
    for bz in (0.008, h + 0.004):
        bh.add_torus(f"{name}_Chime_{bz:.3f}", r * 1.03, 0.003, (x, y, bz), m_dark, major_seg=18, minor_seg=6)
    for hz in (h * 0.34, h * 0.68):
        bh.add_torus(f"{name}_Hoop_{hz:.3f}", r * 1.04, 0.0028, (x, y, hz + 0.006), m_dark, major_seg=18, minor_seg=6)
    bh.add_cyl(f"{name}_Band", r * 1.025, h * 0.19, (x, y, h * 0.52 + 0.006), m_band, vertices=18)
    bh.add_cyl(f"{name}_Bung", r * 0.22, 0.008, (x + r * 0.38, y, h + 0.009), m_steel, vertices=8)


def build_command_center() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    # Distinct physical material recipes (Agridome-tier contrast & weathering)
    m_dome = iso.make_metal_material(
        "m_dome", (0.44, 0.50, 0.58), metallic=0.26, roughness=0.46,
        noise_scale=38.0, bump_strength=0.08, color_var=0.14, ao_factor=0.90, dust_factor=0.08,
    )
    m_dark = iso.make_metal_material(
        "m_dark", (0.042, 0.048, 0.056), metallic=0.52, roughness=0.54,
        noise_scale=46.0, bump_strength=0.14, color_var=0.14, ao_factor=0.85, dust_factor=0.14,
    )
    m_concrete = iso.make_metal_material(
        "m_concrete", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.82,
        noise_scale=52.0, bump_strength=0.16, color_var=0.16, ao_factor=0.80, dust_factor=0.26,
    )
    m_olive = iso.make_metal_material(
        "m_olive", (0.22, 0.23, 0.16), metallic=0.20, roughness=0.60,
        noise_scale=44.0, bump_strength=0.14, color_var=0.16, ao_factor=0.85, dust_factor=0.16,
    )
    m_tube_steel = iso.make_metal_material(
        "m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48,
        noise_scale=46.0, bump_strength=0.14, dust_factor=0.28,
    )
    m_tube_dark = iso.make_metal_material(
        "m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58,
        noise_scale=48.0, bump_strength=0.16, dust_factor=0.30,
    )
    m_white = iso.make_metal_material(
        "m_white", (0.72, 0.72, 0.74), metallic=0.10, roughness=0.42,
        noise_scale=48.0, bump_strength=0.06, color_var=0.08, dust_factor=0.03,
    )
    m_silver = iso.make_metal_material(
        "m_silver", (0.46, 0.48, 0.50), metallic=0.52, roughness=0.36,
        noise_scale=50.0, bump_strength=0.08, color_var=0.10, dust_factor=0.06,
    )
    m_copper = iso.make_metal_material(
        "m_copper", (0.58, 0.26, 0.05), metallic=0.62, roughness=0.38,
        noise_scale=48.0, bump_strength=0.08, color_var=0.12, dust_factor=0.05,
    )
    m_red = iso.make_metal_material(
        "m_red", (0.72, 0.028, 0.014), metallic=0.12, roughness=0.46,
        noise_scale=46.0, bump_strength=0.08, color_var=0.10, dust_factor=0.04,
    )
    m_teal = iso.make_metal_material(
        "m_teal", (0.045, 0.25, 0.29), metallic=0.28, roughness=0.52,
        noise_scale=42.0, bump_strength=0.16, color_var=0.20, dust_factor=0.12,
    )
    m_rust = iso.make_metal_material(
        "m_rust", (0.28, 0.072, 0.028), metallic=0.24, roughness=0.58,
        noise_scale=44.0, bump_strength=0.18, color_var=0.20, dust_factor=0.16,
    )
    m_yellow = iso.make_metal_material(
        "m_yellow", (0.78, 0.58, 0.035), metallic=0.18, roughness=0.48,
        noise_scale=44.0, bump_strength=0.10, color_var=0.12, dust_factor=0.08,
    )
    m_glass = iso.make_glass_material("m_tower_glass", tint_rgb=(0.98, 0.94, 0.76), refl_lo=0.04, refl_hi=0.22, roughness=0.06)

    m_win = bh.make_emissive("m_win", (1.0, 0.76, 0.16), strength=1.40)
    m_ops_glow = bh.make_emissive("m_ops_glow", (1.0, 0.84, 0.22), strength=3.60)
    m_blue_collar, blue_collar_bsdf = iso.make_emissive_material("m_blue_collar", (0.05, 0.38, 1.0), strength=2.10)
    m_cyan_tip = bh.make_emissive("m_cyan_tip", (0.10, 0.76, 1.0), strength=2.40)
    m_beacon, beacon_bsdf = iso.make_emissive_material("m_beacon", (1.0, 0.015, 0.006), strength=1.80)

    cx, cy = -0.05, -0.03
    dome_r = 0.236
    dome_z0 = 0.038
    dome_zscale = 0.72

    # 1. 4 ground-clipped flush colony tube arms + bolted hoods + glowing blue airlock spill lights
    blue_lights = []
    for d_name, dx, dy, ang in (("E", 1, 0, 0.0), ("N", 0, 1, math.pi * 0.5), ("W", -1, 0, math.pi), ("S", 0, -1, math.pi * 1.5)):
        bh.add_flush_colony_tube_arm(
            f"CCArm_{d_name}", d_name, start_r=0.205, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, m_dot=(m_cyan_tip if d_name == "S" else None),
            add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )
        arc = bh.add_cyl(
            f"BlueCollar_{d_name}", iso.TUBE_RADIUS + 0.020, 0.042,
            (cx + dx * 0.228, cy + dy * 0.228, iso.TUBE_CENTER_Z + 0.018),
            m_blue_collar, rotation=(0.0, math.pi * 0.5, ang), vertices=24,
        )
        iso._clip_mesh_above_ground(arc, 0.0)
        hood = bh.add_cyl(
            f"CollarHood_{d_name}", iso.TUBE_RADIUS + 0.027, 0.026,
            (cx + dx * 0.244, cy + dy * 0.244, iso.TUBE_CENTER_Z + 0.020),
            m_dark, rotation=(0.0, math.pi * 0.5, ang), vertices=24,
        )
        iso._clip_mesh_above_ground(hood, 0.0)
        # Small bolts around each airlock hood
        px, py = -dy, dx
        for b_ang in (0.45, 1.10, 1.57, 2.04, 2.69):
            br = iso.TUBE_RADIUS + 0.026
            bh.add_cyl(
                f"HoodBolt_{d_name}_{b_ang:.2f}", 0.0045, 0.010,
                (cx + dx * 0.256 + px * math.cos(b_ang) * br, cy + dy * 0.256 + py * math.cos(b_ang) * br, max(0.012, iso.TUBE_CENTER_Z + 0.020 + math.sin(b_ang) * br)),
                m_silver, rotation=(0.0, math.pi * 0.5, ang), vertices=6,
            )
        # Real Cycles blue point light spilling onto dome panels & cargo drums
        bl_d = bpy.data.lights.new(f"AirlockLight_{d_name}", type="POINT")
        bl_d.color = (0.08, 0.44, 1.0)
        bl_d.energy = 0.22
        bl_d.shadow_soft_size = 0.032
        bl_o = bpy.data.objects.new(f"AirlockLight_{d_name}", bl_d)
        bl_o.location = (cx + dx * 0.252, cy + dy * 0.252, 0.095)
        iso.link_obj(bl_o)
        blue_lights.append(bl_d)

    # 2. Central armored slate-blue dome + curved bmesh meridian ribs + 3 latitude seam rings + bolt bosses
    bh.add_cyl("DomePlinth", dome_r + 0.012, 0.044, (cx, cy, 0.022), m_concrete, vertices=36)
    bh.add_cyl("DomePlinthTrim", dome_r + 0.006, 0.018, (cx, cy, 0.042), m_dark, vertices=36)
    bh.add_sphere("DomeShell", dome_r, (cx, cy, dome_z0), m_dome, scale=(1.0, 1.0, dome_zscale), segments=40, rings=20)

    # 8 solid curved meridian armor ribs hugging exact ellipsoid contour
    for k in range(8):
        theta = math.radians(k * 45.0 + 22.5)
        _add_curved_meridian_rib(
            f"DomeRib_{k}", cx, cy, dome_r, dome_z0, dome_zscale,
            theta=theta, phi_start=0.04, phi_end=1.18,
            width=0.028, thick=0.012, mat=m_dark, steps=10,
        )
        # Raised seam bolt bosses at latitude intersections
        for phi in (0.36, 0.72, 1.04):
            bx, by, bz = _dome_point(cx, cy, dome_r + 0.012, dome_z0, dome_zscale, theta, phi)
            bh.add_sphere(f"DomeBolt_{k}_{phi:.2f}", 0.0065, (bx, by, bz), m_silver, segments=6, rings=5)

    # 3 latitude structural seam bands
    for phi, minor in ((0.36, 0.010), (0.72, 0.011), (1.04, 0.010)):
        rr = dome_r * math.cos(phi)
        zz = dome_z0 + dome_r * math.sin(phi) * dome_zscale
        bh.add_torus(f"DomeLat_{phi:.2f}", rr + 0.003, minor, (cx, cy, zz), m_dark, major_seg=36, minor_seg=8)

    # Recessed octagonal apex service hatch collar with locking lugs
    bh.add_cyl("DomeApexBase", 0.088, 0.024, (cx, cy, 0.204), m_dark, vertices=16)
    bh.add_cyl("DomeApexCap", 0.072, 0.020, (cx, cy, 0.214), m_dome, vertices=16)
    for k in range(8):
        ang = math.radians(k * 45.0)
        iso.add_cube(
            f"ApexLug_{k}", scale=(0.014, 0.012, 0.012),
            location=(cx + math.cos(ang) * 0.076, cy + math.sin(ang) * 0.076, 0.216),
            rotation=(0.0, 0.0, ang), mat=m_silver, bevel=0.001,
        )

    # 3. Detailed industrial cargo drums on steel pallets nestled between tube arms
    for pid, px_p, py_p in (("F", cx + 0.175, cy - 0.145), ("W", cx - 0.170, cy - 0.168), ("N", cx + 0.145, cy + 0.185)):
        iso.add_cube(f"Pallet_{pid}", scale=(0.088 if pid == "F" else 0.068, 0.076 if pid == "F" else 0.068, 0.008), location=(px_p, py_p, 0.004), rotation=(0.0, 0.0, 0.45), mat=m_dark, bevel=0.001)
    _add_industrial_drum("DrumF1", cx + 0.152, cy - 0.160, 0.026, 0.068, m_teal, m_yellow, m_dark, m_silver)
    _add_industrial_drum("DrumF2", cx + 0.202, cy - 0.125, 0.025, 0.064, m_rust, m_yellow, m_dark, m_silver)
    _add_industrial_drum("DrumW1", cx - 0.170, cy - 0.168, 0.026, 0.068, m_teal, m_silver, m_dark, m_silver)
    _add_industrial_drum("DrumN1", cx + 0.145, cy + 0.185, 0.026, 0.066, m_rust, m_yellow, m_dark, m_silver)

    # 4. True X-braced red-and-white lattice apex mast + 4 white relay drums + caged pulsing red beacon
    mast_base_z = 0.222
    mast_h = 0.280
    r_bot, r_top = 0.044, 0.019
    corners_bot, corners_top = [], []
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        pb = (cx + ca * r_bot, cy + sa * r_bot, mast_base_z)
        pt = (cx + ca * r_top, cy + sa * r_top, mast_base_z + mast_h)
        corners_bot.append(pb)
        corners_top.append(pt)
        bh.add_rigid_pipe_segment(f"MastLeg_{k}", pb, pt, 0.0075, m_red if k % 2 == 0 else m_white, vertices=6)

    # 4 tiers of alternating horizontal rings + diagonal X-bracing on all 4 faces
    tiers = 4
    for ti in range(tiers):
        u0 = ti / float(tiers)
        u1 = (ti + 1) / float(tiers)
        t_mat = m_white if ti % 2 == 0 else m_red
        for k in range(4):
            kn = (k + 1) % 4
            a0 = tuple(corners_bot[k][c] + (corners_top[k][c] - corners_bot[k][c]) * u0 for c in range(3))
            b0 = tuple(corners_bot[kn][c] + (corners_top[kn][c] - corners_bot[kn][c]) * u0 for c in range(3))
            a1 = tuple(corners_bot[k][c] + (corners_top[k][c] - corners_bot[k][c]) * u1 for c in range(3))
            b1 = tuple(corners_bot[kn][c] + (corners_top[kn][c] - corners_bot[kn][c]) * u1 for c in range(3))
            if ti > 0:
                bh.add_rigid_pipe_segment(f"MastH_{ti}_{k}", a0, b0, 0.0042, t_mat, vertices=6)
            bh.add_rigid_pipe_segment(f"MastX1_{ti}_{k}", a0, b1, 0.0032, t_mat, vertices=6)
            bh.add_rigid_pipe_segment(f"MastX2_{ti}_{k}", b0, a1, 0.0032, t_mat, vertices=6)

    # 4 bold white cylindrical microwave relay drums with mounting brackets & dark face trim
    for di in range(4):
        ang = math.radians(di * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        dz = mast_base_z + mast_h - (0.068 if di < 2 else 0.024)
        bh.add_rigid_pipe_segment(f"DrumBrkt_{di}", (cx, cy, dz), (cx + ca * 0.036, cy + sa * 0.036, dz), 0.006, m_dark, vertices=6)
        bh.add_cyl(f"RelayDrum_{di}", 0.030, 0.038, (cx + ca * 0.048, cy + sa * 0.048, dz), m_white, rotation=(0.0, math.pi * 0.5, ang), vertices=18)
        bh.add_torus(f"RelayRim_{di}", 0.030, 0.003, (cx + ca * 0.066, cy + sa * 0.066, dz), m_dark, rotation=(0.0, math.pi * 0.5, ang), major_seg=18, minor_seg=6)

    # Pulsing deep crimson aviation beacon dome + real red spill light illuminating upper white drums
    bh.add_cyl("BeaconPed", 0.020, 0.014, (cx, cy, mast_base_z + mast_h + 0.004), m_dark, vertices=12)
    bh.add_sphere("MastBeacon", 0.017, (cx, cy, mast_base_z + mast_h + 0.019), m_beacon, segments=12, rings=8)
    bl_data = bpy.data.lights.new("CCBeaconLight", type="POINT")
    bl_data.color = (1.0, 0.02, 0.006)
    bl_data.energy = 0.22
    bl_data.shadow_soft_size = 0.022
    bl = bpy.data.objects.new("CCBeaconLight", bl_data)
    bl.location = (cx, cy, mast_base_z + mast_h + 0.026)
    iso.link_obj(bl)

    # 5. Hero control tower + grated bridge + safety ladder + HVAC cube + REAL GLASS ops room + rotating dish
    tx, ty = 0.255, 0.215
    br_x, br_y = (cx + tx) * 0.5 + 0.02, (cy + ty) * 0.5 + 0.02
    iso.add_cube("TowerBridge", scale=(0.15, 0.066, 0.072), location=(br_x, br_y, 0.036), rotation=(0.0, 0.0, 0.72), mat=m_olive, bevel=0.004)
    iso.add_cube("BridgeWalk", scale=(0.145, 0.052, 0.008), location=(br_x, br_y, 0.075), rotation=(0.0, 0.0, 0.72), mat=m_dark, bevel=0.001)
    # Bridge handrail posts
    for side in (-1.0, 1.0):
        bh.add_rigid_pipe_segment(
            f"BridgeRail_{int(side)}",
            (br_x - 0.05 + side * 0.02, br_y - 0.05 - side * 0.02, 0.098),
            (br_x + 0.05 + side * 0.02, br_y + 0.05 - side * 0.02, 0.098),
            0.003, m_silver, vertices=6,
        )

    bh.add_cyl("TowerPlinth", 0.074, 0.020, (tx, ty, 0.010), m_concrete, vertices=22)
    bh.add_cyl("TowerShaft", 0.062, 0.236, (tx, ty, 0.128), m_olive, vertices=24)
    for rz in (0.08, 0.15, 0.215):
        bh.add_torus(f"TowerRing_{rz:.2f}", 0.064, 0.005, (tx, ty, rz), m_dark, major_seg=22, minor_seg=6)
    for k in range(6):
        ang = math.radians(k * 60.0)
        iso.add_cube(f"TowerRib_{k}", scale=(0.012, 0.010, 0.220), location=(tx + math.cos(ang) * 0.062, ty + math.sin(ang) * 0.062, 0.128), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)

    # Vertical safety ladder climbing the front-left side of tower shaft
    l_ang = math.radians(-125.0)
    lca, lsa = math.cos(l_ang), math.sin(l_ang)
    lpx, lpy = -lsa, lca
    for side in (-1.0, 1.0):
        bh.add_cyl(f"LadRail_{int(side)}", 0.003, 0.195, (tx + lca * 0.068 + lpx * side * 0.012, ty + lsa * 0.068 + lpy * side * 0.012, 0.128), m_silver, vertices=6)
    for ri in range(8):
        rz = 0.042 + ri * 0.024
        bh.add_rigid_pipe_segment(
            f"LadRung_{ri}",
            (tx + lca * 0.068 - lpx * 0.012, ty + lsa * 0.068 - lpy * 0.012, rz),
            (tx + lca * 0.068 + lpx * 0.012, ty + lsa * 0.068 + lpy * 0.012, rz),
            0.0025, m_silver, vertices=6,
        )

    # Framed silver HVAC cube + recessed louver slats + copper duct riser up tower shaft
    hx, hy = tx + 0.068, ty - 0.048
    iso.add_cube("HvacPad", scale=(0.072, 0.066, 0.008), location=(hx, hy, 0.004), mat=m_concrete, bevel=0.001)
    iso.add_cube("HvacBox", scale=(0.062, 0.056, 0.056), location=(hx, hy, 0.036), mat=m_silver, bevel=0.004)
    for li in range(4):
        iso.add_cube(f"HvacSlat_{li}", scale=(0.008, 0.040, 0.005), location=(hx + 0.030, hy, 0.022 + li * 0.010), mat=m_dark, bevel=0.001)
    bh.add_cyl("HvacFan", 0.019, 0.010, (hx, hy, 0.066), m_dark, vertices=14)
    iso.add_tube_curve("HvacPipe", [(hx - 0.018, hy + 0.016, 0.066), (tx + 0.052, ty - 0.032, 0.088), (tx + 0.052, ty - 0.032, 0.228)], 0.007, m_copper, resolution=5)

    # Panoramic observation deck: REAL thin architectural glass enclosing warmly lit interior ops room!
    bh.add_cyl("TowerDeckBase", 0.092, 0.020, (tx, ty, 0.242), m_dark, vertices=24)
    bh.add_cyl("OpsFloor", 0.074, 0.010, (tx, ty, 0.252), m_dark, vertices=22)
    # Interior glowing ops console ring & central radar table visible through glass
    bh.add_cyl("OpsConsole", 0.066, 0.030, (tx, ty, 0.270), m_ops_glow, vertices=22)
    bh.add_cyl("OpsCore", 0.030, 0.038, (tx, ty, 0.272), m_dark, vertices=16)
    ops_lt_d = bpy.data.lights.new("OpsRoomLight", type="POINT")
    ops_lt_d.color = (1.0, 0.84, 0.30)
    ops_lt_d.energy = 0.34
    ops_lt_d.shadow_soft_size = 0.03
    ops_lt = bpy.data.objects.new("OpsRoomLight", ops_lt_d)
    ops_lt.location = (tx, ty, 0.282)
    iso.link_obj(ops_lt)

    # Shadowless thin glass shell + 10 vertical gunmetal mullions
    glass_band = bh.add_cyl("TowerGlassBand", 0.084, 0.044, (tx, ty, 0.272), m_glass, vertices=28)
    glass_band.visible_shadow = False
    for k in range(10):
        ang = math.radians(k * 36.0)
        iso.add_cube(f"TowerMull_{k}", scale=(0.0085, 0.0085, 0.048), location=(tx + math.cos(ang) * 0.084, ty + math.sin(ang) * 0.084, 0.272), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.001)
    bh.add_cone("TowerCap", 0.099, 0.050, 0.038, (tx, ty, 0.312), m_dark, vertices=26)
    bh.add_torus("TowerCapRim", 0.098, 0.006, (tx, ty, 0.295), m_silver, major_seg=26, minor_seg=6)

    # Rotating concave white parabolic radar dish with glowing cyan feed tip
    dish_pivot = bpy.data.objects.new("TowerDishPivot", None)
    dish_pivot.location = (tx, ty, 0.334)
    iso.link_obj(dish_pivot)
    turret = bh.add_cyl("DishTurret", 0.022, 0.028, (0.0, 0.0, 0.010), m_dark, vertices=14)
    turret.parent = dish_pivot
    bh.add_parabolic_dish(
        "TowerRadarDish", radius=0.078, depth=0.026, thickness=0.009,
        location=(0.0, 0.0, 0.042), rotation=(0.0, math.radians(52.0), math.radians(15.0)),
        m_dish=m_white, m_rim=m_dark, m_feed=m_dark, m_tip=m_cyan_tip,
        segs=24, rings=4, parent=dish_pivot,
    )

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        dish_pivot.rotation_euler = (0.0, 0.0, t * math.pi * 2.0)
        pulse = 0.5 + 0.5 * math.sin(t * math.pi * 2.0)
        iso.set_input(beacon_bsdf, ("Emission Strength",), 0.9 + 1.6 * pulse)
        bl_data.energy = 0.08 + 0.22 * pulse
        iso.set_input(blue_collar_bsdf, ("Emission Strength",), 1.55 + 0.85 * pulse)
        for bld in blue_lights:
            bld.energy = 0.16 + 0.14 * pulse
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_command_center()
