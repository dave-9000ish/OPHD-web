#!/usr/bin/env python3
"""Calibrated 256x128 HD Blender 4.0 builder for OutpostHD Surface & Underground Tubes.

Renders all 11 junction shapes for both surface (smooth armored steel + glowing yellow viewports)
and underground (alternating dark/silver corrugated bellows + central hub dome) using the exact
iso_studio.py camera, lighting, Mars base-dust grounding, and TUBE_RADIUS=0.072 cross-section
so tubes weld pixel-flush into every 256x256 HD building.

Outputs:
  - .build/blender_frames/tubes_hd/<surf|ug>_<variant>.png (512x512 raw frames)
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "tubes_hd")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 32

# Exact OutpostHD isometric compass mapping in iso_studio.py world space:
#   N (NE screen) = +Y (90 deg)
#   E (SE screen) = +X (0 deg)
#   S (SW screen) = -Y (270 deg)
#   W (NW screen) = -X (180 deg)
DIR_VEC = {
    "E": (1.0, 0.0, 0.0),
    "N": (0.0, 1.0, math.pi * 0.5),
    "W": (-1.0, 0.0, math.pi),
    "S": (0.0, -1.0, math.pi * 1.5),
}

VARIANTS: list[tuple[str, str, tuple[str, ...]]] = [
    ("intersection", "straight_set", ("N", "E", "S", "W")),
    ("right", "straight_set", ("W", "E")),
    ("left", "straight_set", ("N", "S")),
    ("bend-ne", "bend", ("N", "E")),
    ("bend-es", "bend", ("E", "S")),
    ("bend-sw", "bend", ("S", "W")),
    ("bend-wn", "bend", ("W", "N")),
    ("tee-nes", "straight_set", ("N", "E", "S")),
    ("tee-esw", "straight_set", ("E", "S", "W")),
    ("tee-swn", "straight_set", ("S", "W", "N")),
    ("tee-wne", "straight_set", ("W", "N", "E")),
]


def build_arched_sweep(
    name: str,
    centerline: list[tuple[float, float]],
    radius: float,
    z_center: float,
    mat: bpy.types.Material,
    n_arc: int = 16,
    flatten_bottom: bool = True,
) -> bpy.types.Object:
    """Sweep a semi-circular tunnel cross-section cleanly along a 2D XY centerline."""
    bm = bmesh.new()
    rings: list[list[bmesh.types.BMVert]] = []
    n_pts = len(centerline)

    # Profile angles from -pi/2 (bottom-left) over top (0) to +pi/2 (bottom-right), plus flat ground base
    # Actually generate full circle clipped at z=0 so cross-section matches add_standard_tube_stubs identically!
    angles = [2.0 * math.pi * k / n_arc for k in range(n_arc)]

    for i, (px, py) in enumerate(centerline):
        if i == 0:
            tx, ty = centerline[1][0] - px, centerline[1][1] - py
        elif i == n_pts - 1:
            tx, ty = px - centerline[i - 1][0], py - centerline[i - 1][1]
        else:
            tx, ty = centerline[i + 1][0] - centerline[i - 1][0], centerline[i + 1][1] - centerline[i - 1][1]
        tlen = math.hypot(tx, ty) or 1.0
        tx /= tlen
        ty /= tlen
        # Perpendicular horizontal right vector
        rx, ry = -ty, tx

        row = []
        for ang in angles:
            ca, sa = math.cos(ang), math.sin(ang)
            wx = px + rx * (radius * ca)
            wy = py + ry * (radius * ca)
            wz = z_center + radius * sa
            if flatten_bottom and wz < 0.0:
                wz = 0.0
            row.append(bm.verts.new((wx, wy, wz)))
        rings.append(row)

    for i in range(n_pts - 1):
        a = rings[i]
        b = rings[i + 1]
        for k in range(n_arc):
            kn = (k + 1) % n_arc
            bm.faces.new((a[k], b[k], b[kn], a[kn]))

    # Cap ends cleanly
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(f"{name}Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    iso.link_obj(obj)
    iso.set_smooth(obj, split_angle_deg=42.0)
    obj.data.materials.append(mat)
    return obj


def clear_tube_geometry() -> None:
    """Remove all mesh/curve objects except the ground ShadowCatcher."""
    for obj in list(bpy.data.objects):
        if obj.name not in ("IsoCamera", "KeySun", "CoolFill", "MarsBounce", "ShadowCatcher"):
            bpy.data.objects.remove(obj, do_unlink=True)


def add_surface_arm(
    axis: str,
    start_r: float,
    end_r: float,
    m_steel: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_win: bpy.types.Material,
    add_sleeve: bool = True,
) -> None:
    dx, dy, ang = DIR_VEC[axis]
    length = max(0.04, end_r - start_r)
    mid_r = 0.5 * (start_r + end_r)

    # Ground contact skirt
    iso.add_cube(
        f"Skirt_{axis}",
        scale=(length, iso.TUBE_RADIUS * 1.94, 0.012),
        location=(dx * mid_r, dy * mid_r, 0.006),
        rotation=(0.0, 0.0, ang),
        mat=m_dark,
        bevel=0.002,
    )
    # Main steel barrel
    bay = iso.add_cylinder(
        f"Barrel_{axis}",
        radius=iso.TUBE_RADIUS,
        depth=length,
        location=(dx * mid_r, dy * mid_r, iso.TUBE_CENTER_Z),
        rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
        vertices=28,
        mat=m_steel,
    )
    iso._clip_mesh_above_ground(bay, 0.0)

    # Mid-span dark armored sleeve matching data/structures/tubes.png
    if add_sleeve and length >= 0.24:
        sleeve_r = 0.23
        sleeve = iso.add_cylinder(
            f"Sleeve_{axis}",
            radius=iso.TUBE_RADIUS + 0.0055,
            depth=0.145,
            location=(dx * sleeve_r, dy * sleeve_r, iso.TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=28,
            mat=m_dark,
        )
        iso._clip_mesh_above_ground(sleeve, 0.0)
        # Crisp metallic rib bands flanking the sleeve
        for off in (-0.072, 0.0, 0.072):
            rib = iso.add_cylinder(
                f"SleeveRib_{axis}_{off:.2f}",
                radius=iso.TUBE_RADIUS + 0.0075,
                depth=0.012,
                location=(dx * (sleeve_r + off), dy * (sleeve_r + off), iso.TUBE_CENTER_Z),
                rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
                vertices=28,
                mat=m_steel,
            )
            iso._clip_mesh_above_ground(rib, 0.0)

    # End airlock flange right at the tile seam (r = 0.495)
    flange = iso.add_cylinder(
        f"Flange_{axis}",
        radius=iso.TUBE_FLANGE_RADIUS,
        depth=iso.TUBE_FLANGE_DEPTH,
        location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), iso.TUBE_CENTER_Z),
        rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
        vertices=28,
        mat=m_dark,
    )
    iso._clip_mesh_above_ground(flange, 0.0)

    # End cap recess
    cap = iso.add_cylinder(
        f"Cap_{axis}",
        radius=iso.TUBE_RADIUS - 0.002,
        depth=0.010,
        location=(dx * (end_r - 0.002), dy * (end_r - 0.002), iso.TUBE_CENTER_Z),
        rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
        vertices=22,
        mat=m_dark,
    )
    iso._clip_mesh_above_ground(cap, 0.0)

    # Glowing warm-yellow horizontal viewport windows near the outer end
    win_r = end_r - 0.105
    for side in (-1.0, 1.0):
        px = dx * win_r - dy * (side * (iso.TUBE_RADIUS - 0.009))
        py = dy * win_r + dx * (side * (iso.TUBE_RADIUS - 0.009))
        iso.add_cube(
            f"Win_{axis}_{'L' if side < 0 else 'R'}",
            scale=(0.095, 0.020, 0.028),
            location=(px, py, iso.TUBE_CENTER_Z + 0.036),
            rotation=(0.0, 0.0, ang),
            mat=m_win,
            bevel=0.002,
        )


def add_ug_arm(
    axis: str,
    start_r: float,
    end_r: float,
    m_ug_dark: bpy.types.Material,
    m_ug_silver: bpy.types.Material,
) -> None:
    """Corrugated alternating dark/silver pressurized bellows tunnel arm for underground tubes."""
    dx, dy, ang = DIR_VEC[axis]
    length = max(0.04, end_r - start_r)
    mid_r = 0.5 * (start_r + end_r)

    # Base dark core barrel
    core = iso.add_cylinder(
        f"UgCore_{axis}",
        radius=iso.TUBE_RADIUS - 0.004,
        depth=length,
        location=(dx * mid_r, dy * mid_r, iso.TUBE_CENTER_Z),
        rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
        vertices=28,
        mat=m_ug_dark,
    )
    iso._clip_mesh_above_ground(core, 0.0)

    # Alternating raised bright metallic bellows rings
    step = 0.048
    r = start_r + 0.024
    idx = 0
    while r <= end_r - 0.032:
        ring = iso.add_cylinder(
            f"UgRib_{axis}_{idx}",
            radius=iso.TUBE_RADIUS + 0.005,
            depth=0.022,
            location=(dx * r, dy * r, iso.TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=28,
            mat=m_ug_silver,
        )
        iso._clip_mesh_above_ground(ring, 0.0)
        r += step
        idx += 1

    # End airlock flange
    flange = iso.add_cylinder(
        f"UgFlange_{axis}",
        radius=iso.TUBE_FLANGE_RADIUS,
        depth=iso.TUBE_FLANGE_DEPTH,
        location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), iso.TUBE_CENTER_Z),
        rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
        vertices=28,
        mat=m_ug_dark,
    )
    iso._clip_mesh_above_ground(flange, 0.0)


def build_bend_tube(
    a_dir: str,
    b_dir: str,
    underground: bool,
    m_steel: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_win: bpy.types.Material,
    m_ug_dark: bpy.types.Material,
    m_ug_silver: bpy.types.Material,
) -> None:
    """Build a smooth 90-degree arched elbow connecting edge midpoint a_dir to edge midpoint b_dir."""
    ax, ay, _ = DIR_VEC[a_dir]
    bx, by, _ = DIR_VEC[b_dir]
    end_r = 0.495
    elbow_r = 0.24  # Smooth quarter-circle elbow centered at (ax+bx)*elbow_r? Wait:
    # A quarter-circle tangent to segment along a_dir (ending at a_dir*end_r) and b_dir (ending at b_dir*end_r):
    # Starts curving at a_dir * elbow_r, ends at b_dir * elbow_r, arc center = (a_dir + b_dir) * elbow_r!
    cx = (ax + bx) * elbow_r
    cy = (ay + by) * elbow_r

    # Centerline points: straight from a_dir*end_r -> a_dir*elbow_r, quarter arc -> b_dir*elbow_r, straight -> b_dir*end_r
    pts: list[tuple[float, float]] = []
    # Straight entry A
    for t in (0.0, 0.5, 1.0):
        r = end_r + (elbow_r - end_r) * t
        pts.append((ax * r, ay * r))
    # Quarter arc around (cx, cy) from vector (-bx*elbow_r, -by*elbow_r) to (-ax*elbow_r, -ay*elbow_r)
    n_arc_pts = 12
    for k in range(1, n_arc_pts):
        th = (math.pi * 0.5) * (k / n_arc_pts)
        vx = -bx * math.cos(th) - ax * math.sin(th)
        vy = -by * math.cos(th) - ay * math.sin(th)
        pts.append((cx + vx * elbow_r, cy + vy * elbow_r))
    # Straight exit B
    for t in (0.0, 0.5, 1.0):
        r = elbow_r + (end_r - elbow_r) * t
        pts.append((bx * r, by * r))

    if not underground:
        # Smooth continuous curved steel elbow
        build_arched_sweep("BendMain", pts, iso.TUBE_RADIUS, iso.TUBE_CENTER_Z, m_steel, n_arc=24)
        # Low ground-contact dark curb tucked cleanly at z=[0..0.012] so it never overlaps the steel arch
        build_arched_sweep("BendSkirt", pts, iso.TUBE_RADIUS * 1.04, -iso.TUBE_RADIUS + 0.012, m_dark, n_arc=16)
        # Armored sleeves, end flanges, and yellow side viewports on each straight leg
        for d_name in (a_dir, b_dir):
            add_surface_arm(d_name, elbow_r + 0.02, end_r, m_steel, m_dark, m_win, add_sleeve=True)
    else:
        # Underground corrugated elbow: dark core sweep + silver bellows rings sampled along centerline!
        build_arched_sweep("UgBendCore", pts, iso.TUBE_RADIUS - 0.004, iso.TUBE_CENTER_Z, m_ug_dark, n_arc=24)
        # Place evenly spaced corrugated bellows rings along the arc + legs
        arc_pts_dense: list[tuple[float, float]] = []
        # Accumulate arc length
        cum = [0.0]
        for i in range(1, len(pts)):
            cum.append(cum[-1] + math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1]))
        total_len = cum[-1]
        n_rings = max(8, int(total_len / 0.048))
        for ri in range(1, n_rings):
            s = total_len * (ri / n_rings)
            # Interpolate position & tangent
            for j in range(1, len(pts)):
                if cum[j] >= s:
                    seg_len = max(1e-6, cum[j] - cum[j - 1])
                    frac = (s - cum[j - 1]) / seg_len
                    px = pts[j - 1][0] + (pts[j][0] - pts[j - 1][0]) * frac
                    py = pts[j - 1][1] + (pts[j][1] - pts[j - 1][1]) * frac
                    ang = math.atan2(pts[j][1] - pts[j - 1][1], pts[j][0] - pts[j - 1][0])
                    ring = iso.add_cylinder(
                        f"UgBendRing_{ri}",
                        radius=iso.TUBE_RADIUS + 0.005,
                        depth=0.020,
                        location=(px, py, iso.TUBE_CENTER_Z),
                        rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
                        vertices=24,
                        mat=m_ug_silver,
                    )
                    iso._clip_mesh_above_ground(ring, 0.0)
                    break
        # End flanges
        for d_name in (a_dir, b_dir):
            dx, dy, ang = DIR_VEC[d_name]
            flange = iso.add_cylinder(
                f"UgBendFlange_{d_name}",
                radius=iso.TUBE_FLANGE_RADIUS,
                depth=iso.TUBE_FLANGE_DEPTH,
                location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), iso.TUBE_CENTER_Z),
                rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
                vertices=24,
                mat=m_ug_dark,
            )
            iso._clip_mesh_above_ground(flange, 0.0)


def build_variant(
    kind: str,
    dirs: tuple[str, ...],
    underground: bool,
    mats: dict[str, bpy.types.Material],
) -> None:
    end_r = 0.495
    if kind == "bend":
        build_bend_tube(
            dirs[0],
            dirs[1],
            underground,
            mats["steel"],
            mats["dark"],
            mats["win"],
            mats["ug_dark"],
            mats["ug_silver"],
        )
        return

    if not underground:
        # Central junction cap for tees and 4-way intersections
        if len(dirs) >= 3:
            hub = iso.add_cylinder(
                "CenterHub",
                radius=iso.TUBE_RADIUS + 0.010,
                depth=iso.TUBE_RADIUS + iso.TUBE_CENTER_Z + 0.006,
                location=(0.0, 0.0, (iso.TUBE_RADIUS + iso.TUBE_CENTER_Z + 0.006) * 0.5),
                vertices=28,
                mat=mats["steel"],
            )
            cap = iso.add_cylinder(
                "CenterCap",
                radius=iso.TUBE_RADIUS - 0.008,
                depth=0.012,
                location=(0.0, 0.0, iso.TUBE_RADIUS + iso.TUBE_CENTER_Z + 0.004),
                vertices=24,
                mat=mats["dark"],
            )
        for d_name in dirs:
            add_surface_arm(d_name, 0.0, end_r, mats["steel"], mats["dark"], mats["win"], add_sleeve=True)
    else:
        if len(dirs) >= 3:
            # Ribbed domed underground junction node matching tube_junctions.png row 2
            iso.add_cylinder(
                "UgHubBase",
                radius=iso.TUBE_RADIUS + 0.016,
                depth=0.068,
                location=(0.0, 0.0, 0.034),
                vertices=28,
                mat=mats["ug_dark"],
            )
            bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=iso.TUBE_RADIUS + 0.012, location=(0.0, 0.0, 0.056))
            dome = bpy.context.active_object
            dome.name = "UgHubDome"
            dome.scale = (1.0, 1.0, 0.42)
            bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
            iso.set_smooth(dome, split_angle_deg=0.0)
            dome.data.materials.append(mats["ug_silver"])
            iso.add_torus(
                "UgHubRim",
                major_radius=iso.TUBE_RADIUS + 0.014,
                minor_radius=0.007,
                location=(0.0, 0.0, 0.064),
                major_segments=28,
                minor_segments=8,
                mat=mats["ug_dark"],
            )
        for d_name in dirs:
            add_ug_arm(d_name, 0.02 if len(dirs) >= 3 else 0.0, end_r, mats["ug_dark"], mats["ug_silver"])


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    mats = {
        "steel": iso.make_metal_material(
            "mat_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28
        ),
        "dark": iso.make_metal_material(
            "mat_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30
        ),
        "win": iso.make_emissive_material("mat_tube_win", (1.0, 0.72, 0.14), strength=1.25)[0],
        "ug_dark": iso.make_metal_material(
            "mat_ug_dark", (0.055, 0.062, 0.075), metallic=0.48, roughness=0.54, noise_scale=52.0, bump_strength=0.14, dust_factor=0.10
        ),
        "ug_silver": iso.make_metal_material(
            "mat_ug_silver", (0.34, 0.38, 0.42), metallic=0.58, roughness=0.42, noise_scale=56.0, bump_strength=0.12, dust_factor=0.10
        ),
    }

    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    for layer_name, is_ug in (("surf", False), ("ug", True)):
        for v_name, kind, dirs in VARIANTS:
            clear_tube_geometry()
            build_variant(kind, dirs, is_ug, mats)
            out_path = FRAMES_DIR / f"{layer_name}_{v_name}.png"
            bpy.context.scene.render.filepath = str(out_path)
            bpy.ops.render.render(write_still=True)
            print(f"Rendered {out_path}", flush=True)

    print("All 22 HD tube frames rendered successfully.", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
