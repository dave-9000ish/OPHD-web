#!/usr/bin/env python3
"""Export clean, render-free 3D Blender asset collections from OutpostHD builders.

Saves 39 reusable .blend files into .build/colony_assets/<key>.blend, each
containing a single collection `Asset_<key>` stripped of studio scaffolding
(IsoCamera, KeySun, CoolFill, MarsBounce, ShadowCatcher) while preserving all
meshes, curves, empties, materials, parent hierarchies, and building practical
lights (POINT/SPOT/AREA).

Run headless:
  blender --background --python tools/blender/export_colony_assets.py
"""

from __future__ import annotations

import importlib
import math
import os
import sys
import traceback
import types
from pathlib import Path

os.environ["OPHD_SINGLE_FRAME"] = "1"

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent.parent
TOOLS_DIR = SCRIPT_DIR.parent
OUT_DIR = REPO_ROOT / ".build" / "colony_assets"
TMP_UNUSED_DIR = OUT_DIR / "_tmp_unused"

for p in (str(SCRIPT_DIR), str(TOOLS_DIR)):
    if p not in sys.path:
        sys.path.insert(0, p)

os.environ["OPHD_FRAMES_DIR"] = str(TMP_UNUSED_DIR)
os.environ["OPHD_BLEND_OUT"] = str(TMP_UNUSED_DIR / "unused.blend")

import bpy  # noqa: E402
import iso_studio as iso  # noqa: E402

STUDIO_NAMES = {"IsoCamera", "KeySun", "CoolFill", "MarsBounce", "ShadowCatcher"}


class _RenderStub:
    """Drop-in replacement for bpy.ops.render so builders never render sprites."""

    @staticmethod
    def render(*_args, **_kwargs):
        return {"FINISHED"}


def _noop_save(*_args, **_kwargs):
    return {"FINISHED"}


def _install_op_patches():
    """Patch bpy.ops.render.render and save_as_mainfile safely inside Blender 4.0."""
    orig_render_mod = bpy.ops.render
    orig_save = bpy.ops.wm.save_as_mainfile
    patched_render_attr = False
    try:
        bpy.ops.render.render = _RenderStub.render
        patched_render_attr = "attr"
    except Exception:
        try:
            bpy.ops.render = _RenderStub()
            patched_render_attr = "mod"
        except Exception:
            patched_render_attr = "none"

    try:
        bpy.ops.wm.save_as_mainfile = _noop_save
    except Exception:
        pass
    return orig_render_mod, orig_save, patched_render_attr


def _patch_module_render_calls(mod: types.ModuleType) -> None:
    """Also patch module-level references if any builder imported bpy differently."""
    # Ensure bpy.ops.render.render works even if attribute patch failed on read-only ops wrapper
    try:
        if bpy.ops.render.render is not _RenderStub.render:
            fake_bpy = types.SimpleNamespace(**{k: getattr(bpy, k) for k in ("data", "context", "app", "types", "path", "utils")})
            fake_wm = types.SimpleNamespace(
                read_factory_settings=bpy.ops.wm.read_factory_settings,
                save_as_mainfile=_noop_save,
            )
            fake_ops = types.SimpleNamespace(
                mesh=bpy.ops.mesh,
                object=bpy.ops.object,
                curve=bpy.ops.curve,
                transform=bpy.ops.transform,
                wm=fake_wm,
                render=_RenderStub(),
            )
            fake_bpy.ops = fake_ops
            mod.bpy = fake_bpy
    except Exception:
        pass


def _strip_studio_and_pack(key: str) -> int:
    """Remove studio cameras/suns/shadow-catcher and pack everything into Asset_<key>."""
    scene = bpy.context.scene
    for obj in list(bpy.data.objects):
        is_studio_name = obj.name in STUDIO_NAMES
        is_cam = obj.type == "CAMERA"
        is_sun = obj.type == "LIGHT" and obj.data is not None and obj.data.type == "SUN"
        if is_studio_name or is_cam or is_sun:
            bpy.data.objects.remove(obj, do_unlink=True)

    col_name = f"Asset_{key}"
    asset_col = bpy.data.collections.get(col_name)
    if asset_col is None:
        asset_col = bpy.data.collections.new(col_name)
        scene.collection.children.link(asset_col)

    remaining = list(bpy.data.objects)
    for obj in remaining:
        for col in list(obj.users_collection):
            if col != asset_col:
                col.objects.unlink(obj)
        if obj.name not in asset_col.objects:
            asset_col.objects.link(obj)
    return len(remaining)


def _write_asset_blend(key: str, orig_save) -> Path:
    out_path = OUT_DIR / f"{key}.blend"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    count = _strip_studio_and_pack(key)
    if count == 0:
        raise RuntimeError(f"Asset '{key}' has 0 objects after stripping studio scaffolding!")
    # Use bpy.data.libraries.write? No, save_as_mainfile preserves full scene/collection links cleanly.
    orig_save(filepath=str(out_path))
    size_kb = out_path.stat().st_size / 1024.0
    print(f"[EXPORT] {key:<22s} -> {out_path.name} ({count:3d} objs, {size_kb:7.1f} KB)", flush=True)
    return out_path


def _export_pattern_a(key: str, module_name: str, func_name: str, orig_save) -> None:
    mod = importlib.import_module(module_name)
    _patch_module_render_calls(mod)
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
    getattr(mod, func_name)()
    _write_asset_blend(key, orig_save)


def _export_pattern_b(key: str, module_name: str, func_name: str, orig_save) -> None:
    mod = importlib.import_module(module_name)
    _patch_module_render_calls(mod)
    getattr(mod, func_name)()
    _write_asset_blend(key, orig_save)


def _build_surface_tube_bend_welded(bt, a_dir: str, b_dir: str, mats: dict, end_r: float = 0.504) -> None:
    """Build a 90-degree arched surface elbow extending cleanly to end_r=0.504."""
    ax, ay, _ = bt.DIR_VEC[a_dir]
    bx, by, _ = bt.DIR_VEC[b_dir]
    elbow_r = 0.24
    cx = (ax + bx) * elbow_r
    cy = (ay + by) * elbow_r

    pts: list[tuple[float, float]] = []
    for t in (0.0, 0.5, 1.0):
        r = end_r + (elbow_r - end_r) * t
        pts.append((ax * r, ay * r))
    n_arc_pts = 12
    for k in range(1, n_arc_pts):
        th = (math.pi * 0.5) * (k / n_arc_pts)
        vx = -bx * math.cos(th) - ax * math.sin(th)
        vy = -by * math.cos(th) - ay * math.sin(th)
        pts.append((cx + vx * elbow_r, cy + vy * elbow_r))
    for t in (0.0, 0.5, 1.0):
        r = elbow_r + (end_r - elbow_r) * t
        pts.append((bx * r, by * r))

    bt.build_arched_sweep("BendMain", pts, iso.TUBE_RADIUS, iso.TUBE_CENTER_Z, mats["steel"], n_arc=24)
    bt.build_arched_sweep("BendSkirt", pts, iso.TUBE_RADIUS * 1.04, -iso.TUBE_RADIUS + 0.012, mats["dark"], n_arc=16)
    for d_name in (a_dir, b_dir):
        bt.add_surface_arm(d_name, elbow_r + 0.02, end_r, mats["steel"], mats["dark"], mats["win"], add_sleeve=True)


def _export_surface_tubes(orig_save) -> None:
    bt = importlib.import_module("build_tubes_hd")
    end_r = 0.504

    tube_specs = [
        ("tube_ew", "straight_set", ("W", "E")),
        ("tube_ns", "straight_set", ("N", "S")),
        ("tube_int", "straight_set", ("N", "E", "S", "W")),
        ("tube_tee_nes", "straight_set", ("N", "E", "S")),
        ("tube_tee_esw", "straight_set", ("E", "S", "W")),
        ("tube_tee_swn", "straight_set", ("S", "W", "N")),
        ("tube_tee_wne", "straight_set", ("W", "N", "E")),
        ("tube_bend_ne", "bend", ("N", "E")),
        ("tube_bend_es", "bend", ("E", "S")),
        ("tube_bend_sw", "bend", ("S", "W")),
        ("tube_bend_wn", "bend", ("W", "N")),
    ]

    for key, kind, dirs in tube_specs:
        iso.clear_scene()
        iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
        mats = {
            "steel": iso.make_metal_material(
                "mat_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28
            ),
            "dark": iso.make_metal_material(
                "mat_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30
            ),
            "win": iso.make_emissive_material("mat_tube_win", (1.0, 0.72, 0.14), strength=1.25)[0],
        }
        if kind == "bend":
            _build_surface_tube_bend_welded(bt, dirs[0], dirs[1], mats, end_r=end_r)
        else:
            if len(dirs) >= 3:
                iso.add_cylinder(
                    "CenterHub",
                    radius=iso.TUBE_RADIUS + 0.010,
                    depth=iso.TUBE_RADIUS + iso.TUBE_CENTER_Z + 0.006,
                    location=(0.0, 0.0, (iso.TUBE_RADIUS + iso.TUBE_CENTER_Z + 0.006) * 0.5),
                    vertices=28,
                    mat=mats["steel"],
                )
                iso.add_cylinder(
                    "CenterCap",
                    radius=iso.TUBE_RADIUS - 0.008,
                    depth=0.012,
                    location=(0.0, 0.0, iso.TUBE_RADIUS + iso.TUBE_CENTER_Z + 0.004),
                    vertices=24,
                    mat=mats["dark"],
                )
            for d_name in dirs:
                bt.add_surface_arm(d_name, 0.0, end_r, mats["steel"], mats["dark"], mats["win"], add_sleeve=True)
        _write_asset_blend(key, orig_save)


def _build_ug_tube_bend_welded(bt, a_dir: str, b_dir: str, mats: dict, end_r: float = 0.504) -> None:
    """Build a corrugated underground 90-degree elbow extending cleanly to end_r=0.504."""
    ax, ay, _ = bt.DIR_VEC[a_dir]
    bx, by, _ = bt.DIR_VEC[b_dir]
    elbow_r = 0.24
    cx = (ax + bx) * elbow_r
    cy = (ay + by) * elbow_r

    pts: list[tuple[float, float]] = []
    for t in (0.0, 0.5, 1.0):
        r = end_r + (elbow_r - end_r) * t
        pts.append((ax * r, ay * r))
    n_arc_pts = 12
    for k in range(1, n_arc_pts):
        th = (math.pi * 0.5) * (k / n_arc_pts)
        vx = -bx * math.cos(th) - ax * math.sin(th)
        vy = -by * math.cos(th) - ay * math.sin(th)
        pts.append((cx + vx * elbow_r, cy + vy * elbow_r))
    for t in (0.0, 0.5, 1.0):
        r = elbow_r + (end_r - elbow_r) * t
        pts.append((bx * r, by * r))

    bt.build_arched_sweep("UgBendCore", pts, iso.TUBE_RADIUS - 0.004, iso.TUBE_CENTER_Z, mats["ug_dark"], n_arc=24)
    cum = [0.0]
    for i in range(1, len(pts)):
        cum.append(cum[-1] + math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1]))
    total_len = cum[-1]
    n_rings = max(8, int(total_len / 0.048))
    for ri in range(1, n_rings):
        s = total_len * (ri / n_rings)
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
                    mat=mats["ug_silver"],
                )
                iso._clip_mesh_above_ground(ring, 0.0)
                break
    for d_name in (a_dir, b_dir):
        dx, dy, ang = bt.DIR_VEC[d_name]
        flange = iso.add_cylinder(
            f"UgBendFlange_{d_name}",
            radius=iso.TUBE_FLANGE_RADIUS,
            depth=iso.TUBE_FLANGE_DEPTH,
            location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), iso.TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=24,
            mat=mats["ug_dark"],
        )
        iso._clip_mesh_above_ground(flange, 0.0)


def _export_ug_tubes(orig_save) -> None:
    bt = importlib.import_module("build_tubes_hd")
    end_r = 0.504

    tube_specs = [
        ("ug_tube_ew", "straight_set", ("W", "E")),
        ("ug_tube_ns", "straight_set", ("N", "S")),
        ("ug_tube_int", "straight_set", ("N", "E", "S", "W")),
        ("ug_tube_tee_nes", "straight_set", ("N", "E", "S")),
        ("ug_tube_tee_esw", "straight_set", ("E", "S", "W")),
        ("ug_tube_tee_swn", "straight_set", ("S", "W", "N")),
        ("ug_tube_tee_wne", "straight_set", ("W", "N", "E")),
        ("ug_tube_bend_ne", "bend", ("N", "E")),
        ("ug_tube_bend_es", "bend", ("E", "S")),
        ("ug_tube_bend_sw", "bend", ("S", "W")),
        ("ug_tube_bend_wn", "bend", ("W", "N")),
    ]

    for key, kind, dirs in tube_specs:
        iso.clear_scene()
        iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
        mats = {
            "ug_dark": iso.make_metal_material(
                "mat_ug_dark", (0.055, 0.062, 0.075), metallic=0.48, roughness=0.54, noise_scale=52.0, bump_strength=0.14, dust_factor=0.10
            ),
            "ug_silver": iso.make_metal_material(
                "mat_ug_silver", (0.44, 0.47, 0.52), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.10, dust_factor=0.04
            ),
        }
        if kind == "bend":
            _build_ug_tube_bend_welded(bt, dirs[0], dirs[1], mats, end_r=end_r)
        else:
            if len(dirs) >= 3:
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
                bt.add_ug_arm(d_name, 0.02 if len(dirs) >= 3 else 0.0, end_r, mats["ug_dark"], mats["ug_silver"])
        _write_asset_blend(key, orig_save)


def _export_paved_roads(orig_save) -> None:
    br = importlib.import_module("build_roads_hd")
    state = "intact"

    road_specs = [
        ("road_ew", "straight", ("W", "E")),
        ("road_ns", "straight", ("N", "S")),
        ("road_bend_ne", "bend", ("N", "E")),
        ("road_bend_es", "bend", ("E", "S")),
        ("road_bend_sw", "bend", ("S", "W")),
        ("road_bend_wn", "bend", ("W", "N")),
        ("road_tee_wne", "junction", ("W", "N", "E")),
        ("road_int", "junction", ("N", "E", "S", "W")),
    ]

    for key, kind, dirs in road_specs:
        iso.clear_scene()
        iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
        mats = {
            "tarmac": br.make_road_tarmac_mat(state),
            "curb": br.make_curb_mat(state),
            "shoulder": br.make_shoulder_mat(state),
            "tire": br.make_tire_mat(),
            "paint": br.make_weathered_paint_mat(state),
        }
        if kind == "straight":
            br.build_straight_or_diag(dirs[0], dirs[1], mats, state)
        elif kind == "bend":
            br.build_bend(dirs[0], dirs[1], mats, state)
        else:
            br.build_junction(dirs, mats, state)
        _write_asset_blend(key, orig_save)


def _export_vehicles(orig_save) -> None:
    oh = importlib.import_module("build_ore_haulers")
    for key, loaded in (("ore_truck_loaded", True), ("ore_truck_empty", False)):
        iso.clear_scene()
        iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
        mats = oh._make_materials()
        _yaw_root, _body_pivot, _wheels, ore_objs = oh.build_ore_truck_rig(mats)
        if not loaded:
            for obj in ore_objs:
                bpy.data.objects.remove(obj, do_unlink=True)
        _write_asset_blend(key, orig_save)

    rd = importlib.import_module("build_robodozer")
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
    rover_pivot = bpy.data.objects.new("RoverPivot", None)
    rover_pivot.location = (0.0, 0.0, 0.0)
    iso.link_obj(rover_pivot)
    rd._build_rover_body(rover_pivot, scale=1.05, offset=(0.0, 0.0, 0.0))
    _write_asset_blend("robodozer_rover", orig_save)

    dg = importlib.import_module("build_robodigger")
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=64, samples=1)
    m_earth = iso.make_metal_material("m_earth", (0.21, 0.13, 0.085), metallic=0.02, roughness=0.95, noise_scale=38.0, bump_strength=0.45, color_var=0.28, dust_factor=0.04)
    m_earth_dark = iso.make_metal_material("m_earth_dark", (0.095, 0.058, 0.038), metallic=0.02, roughness=0.96, noise_scale=42.0, bump_strength=0.40, color_var=0.24, dust_factor=0.04)
    mound_parts = [
        ("MoundCore", (0.16, 0.05, 0.025), (0.24, 0.19, 0.13), (0.12, -0.18, 0.45), m_earth),
        ("MoundPeak", (0.18, 0.08, 0.072), (0.14, 0.11, 0.085), (-0.15, 0.22, 1.05), m_earth),
        ("MoundRidgeA", (0.24, 0.01, 0.038), (0.13, 0.10, 0.075), (0.20, 0.15, 0.25), m_earth_dark),
        ("MoundRidgeB", (0.12, 0.12, 0.042), (0.13, 0.11, 0.078), (-0.18, 0.12, 2.1), m_earth),
        ("MoundSlopeF", (0.28, -0.05, 0.018), (0.11, 0.09, 0.046), (0.10, 0.25, 0.8), m_earth),
        ("MoundBack", (0.06, -0.06, 0.012), (0.18, 0.12, 0.038), (0.08, -0.12, 0.55), m_earth_dark),
        ("MoundTail", (-0.14, -0.05, 0.008), (0.18, 0.10, 0.030), (-0.06, 0.09, 0.35), m_earth_dark),
        ("Clod_0", (0.08, 0.06, 0.062), (0.065, 0.055, 0.045), (0.35, 0.22, 0.9), m_earth_dark),
        ("Clod_1", (0.22, 0.11, 0.048), (0.075, 0.062, 0.052), (-0.28, 0.35, 1.4), m_earth),
        ("Clod_2", (0.31, 0.04, 0.022), (0.068, 0.052, 0.038), (0.25, -0.22, 0.3), m_earth_dark),
        ("Clod_3", (0.02, -0.11, 0.016), (0.062, 0.048, 0.032), (-0.15, 0.28, 2.2), m_earth),
        ("Clod_4", (-0.22, -0.03, 0.012), (0.058, 0.046, 0.026), (0.18, -0.16, 1.1), m_earth_dark),
        ("Clod_5", (0.15, -0.07, 0.028), (0.072, 0.058, 0.044), (0.22, 0.18, 0.7), m_earth_dark),
    ]
    for mn, mloc, msc, mrot, mmat in mound_parts:
        iso.add_cube(mn, scale=msc, location=mloc, rotation=mrot, mat=mmat, bevel=0.012)
    dg_pivot = bpy.data.objects.new("RoverPivot", None)
    dg_pivot.location = (0.0, 0.0, 0.0)
    iso.link_obj(dg_pivot)
    dg._build_digger_body(dg_pivot, scale=1.08, offset=(-0.05, -0.02, 0.015))
    _write_asset_blend("robodigger", orig_save)


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    TMP_UNUSED_DIR.mkdir(parents=True, exist_ok=True)

    _orig_render_mod, orig_save, patch_mode = _install_op_patches()
    print(f"Exporting 67 colony assets -> {OUT_DIR} (render patch={patch_mode})", flush=True)

    pattern_a = [
        ("agridome", "build_agridome", "build_agridome"),
        ("solar_array1", "build_solar_array1", "build_solar_array"),
        ("solar_plant", "build_solar_plant", "build_solar_plant"),
        ("chap", "build_chap", "build_chap"),
        ("fusion_reactor", "build_fusion_reactor", "build_fusion_reactor"),
        ("storage_tanks", "build_storage_tanks", "build_storage_tanks"),
        ("warehouse", "build_warehouse", "build_warehouse"),
        ("factory_surface", "build_factory_surface", "build_surface_factory"),
        ("factory_underground", "build_factory_underground", "build_underground_factory"),
        ("park", "build_park", "build_park"),
    ]
    pattern_b = [
        ("command_center", "build_command_center", "build_command_center"),
        ("smelter", "build_smelter", "build_smelter"),
        ("communications_tower", "build_communications_tower", "build_communications_tower"),
        ("mine_facility", "build_mine_facility", "build_mine_facility"),
        ("mass_driver", "build_mass_driver", "build_mass_driver"),
        ("nursery_01", "build_nursery_01", "build_nursery_01"),
        ("construction_01", "build_construction_01", "build_construction_01"),
        ("lander_0", "build_lander_0", "build_lander_0"),
        ("air_shaft", "build_air_shaft", "build_air_shaft"),
        ("labo_surface", "build_labo_surface", "build_labo_surface"),
        ("recycling", "build_recycling", "build_recycling"),
        ("robot_control", "build_robot_control", "build_robot_control"),
        ("maintenance", "build_maintenance", "build_maintenance"),
        ("air_shaft_ug", "build_air_shaft_ug", "build_air_shaft_ug"),
        ("recreation_center", "build_recreation_center", "build_recreation_center"),
        ("residential_1", "build_residential_1", "build_residential_1"),
        ("commercial", "build_commercial", "build_commercial"),
        ("university", "build_university", "build_university"),
        ("medical", "build_medical", "build_medical"),
        ("laboratory_underground", "build_laboratory_underground", "build_laboratory_underground"),
        ("police_underground", "build_police_underground", "build_police_underground"),
        ("red_light_district", "build_red_light_district", "build_red_light_district"),
        ("mine_shaft", "build_mine_shaft", "build_mine_shaft"),
    ]

    failures: list[tuple[str, str]] = []
    for key, mod_name, fn_name in pattern_a:
        try:
            _export_pattern_a(key, mod_name, fn_name, orig_save)
        except Exception as exc:
            failures.append((key, f"{exc}\n{traceback.format_exc()}"))
            print(f"[ERROR] {key}: {exc}", flush=True)

    for key, mod_name, fn_name in pattern_b:
        try:
            _export_pattern_b(key, mod_name, fn_name, orig_save)
        except Exception as exc:
            failures.append((key, f"{exc}\n{traceback.format_exc()}"))
            print(f"[ERROR] {key}: {exc}", flush=True)

    try:
        _export_surface_tubes(orig_save)
    except Exception as exc:
        failures.append(("surface_tubes", f"{exc}\n{traceback.format_exc()}"))
        print(f"[ERROR] surface_tubes: {exc}", flush=True)

    try:
        _export_ug_tubes(orig_save)
    except Exception as exc:
        failures.append(("ug_tubes", f"{exc}\n{traceback.format_exc()}"))
        print(f"[ERROR] ug_tubes: {exc}", flush=True)

    try:
        _export_paved_roads(orig_save)
    except Exception as exc:
        failures.append(("paved_roads", f"{exc}\n{traceback.format_exc()}"))
        print(f"[ERROR] paved_roads: {exc}", flush=True)

    try:
        _export_vehicles(orig_save)
    except Exception as exc:
        failures.append(("vehicles", f"{exc}\n{traceback.format_exc()}"))
        print(f"[ERROR] vehicles: {exc}", flush=True)

    blends = sorted(p for p in OUT_DIR.glob("*.blend") if not p.name.startswith("_"))
    print(f"Done. Exported {len(blends)} .blend assets into {OUT_DIR}.", flush=True)
    if failures:
        print(f"FAILURES ({len(failures)}):", flush=True)
        for key, tb in failures:
            print(f"--- {key} ---\n{tb}", flush=True)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
