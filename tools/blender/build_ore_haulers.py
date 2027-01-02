#!/usr/bin/env python3
"""Hero-tier 2x HD Blender 4.0 builder for OutpostHD Ore Haulers (ore_truck & ore_walker).

Outputs:
  - assets/robots/ore_truck.png  (320x1024 = 4 cols x 16 rows of 80x64 HD px)
  - assets/robots/ore_walker.png (320x1024 = 4 cols x 16 rows of 80x64 HD px)
  - assets/ui/interface/product_truck.png (128x128 clean hero icon)

Exact atlas layout (matching DetailMap.cpp):
  row = (0 if loaded else 8) + dirIndex   (0..7: E, SE, S, SW, W, NW, N, NE)
  col = animFrame                         (0..3)

Exact calibration to iso_studio.py (128x55 iso tiles, 2x HD pixel scale):
  AZIMUTH_RAD   = -45 deg
  ELEVATION_RAD = asin(55 / 128) ~= 25.4478 deg
  ortho_scale   = ORTHO_SCALE * (40 / 128)   (HORIZONTAL fit on 160x128 -> 80x64)
  (0, 0, 0)     -> (40.0, 40.0) in 80x64 (matches DetailMap.cpp anchor px-20, py-20 @ 1x)
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bpy
from mathutils import Vector

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))
TOOLS_DIR = SCRIPT_DIR.parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import iso_studio as iso
import batch_helpers as bh
import bc3_style
import pack_sprite_sheet as pss

from PIL import Image, ImageFilter

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_TRUCK_PNG = REPO_ROOT / "assets" / "robots" / "ore_truck.png"
OUT_WALKER_PNG = REPO_ROOT / "assets" / "robots" / "ore_walker.png"
OUT_SKIMMER_PNG = REPO_ROOT / "assets" / "robots" / "ore_skimmer.png"
OUT_ICON_PNG = REPO_ROOT / "assets" / "ui" / "interface" / "product_truck.png"
TMP_ROOT = REPO_ROOT / ".build" / "blender_frames" / "ore_haulers"

CELL_W, CELL_H = 80, 64
SS = 2  # 2x supersample -> 160x128 rendered per cell
RENDER_W, RENDER_H = CELL_W * SS, CELL_H * SS
CYCLES_SAMPLES = 44

TRUCK_MAP_SCALE = 0.74
WALKER_MAP_SCALE = 0.70
SKIMMER_MAP_SCALE = 0.78

ORTHO_HAULER = iso.ORTHO_SCALE * (40.0 / 128.0)
TARGET_Z_HAULER = ((4.0 / 128.0) * iso.ORTHO_SCALE) / math.cos(iso.ELEVATION_RAD)

# Local vehicle forward = +X; world yaws aligned to DetailMap.cpp DirVectors[0..7]
# Order: E, SE, S, SW, W, NW, N, NE
DIR_NAMES = ["E", "SE", "S", "SW", "W", "NW", "N", "NE"]
DIR_YAWS_DEG = [45.0, 0.0, -45.0, -90.0, -135.0, 180.0, 135.0, 90.0]


def verify_hauler_projection(tol: float = 0.05) -> None:
    ca, sa = math.cos(iso.AZIMUTH_RAD), math.sin(iso.AZIMUTH_RAD)
    ce, se = math.cos(iso.ELEVATION_RAD), math.sin(iso.ELEVATION_RAD)
    target = Vector((0.0, 0.0, TARGET_Z_HAULER))
    right = Vector((-sa, ca, 0.0))
    up = Vector((-se * ca, -se * sa, ce))
    px_per_unit = float(CELL_W) / ORTHO_HAULER
    rel = Vector((0.0, 0.0, 0.0)) - target
    px = CELL_W * 0.5 + rel.dot(right) * px_per_unit
    py = CELL_H * 0.5 - rel.dot(up) * px_per_unit
    if abs(px - 40.0) > tol or abs(py - 40.0) > tol:
        raise AssertionError(f"Hauler projection mismatch for (0,0,0): ({px:.3f}, {py:.3f}) != (40, 40)")


def setup_hauler_studio(scene: bpy.types.Scene, w: int, h: int, ortho_scale: float, target_z: float) -> None:
    iso.setup_iso_studio(scene, render_size=max(w, h), samples=CYCLES_SAMPLES)
    scene.render.resolution_x = w
    scene.render.resolution_y = h
    cam_obj = scene.camera
    cam_obj.data.sensor_fit = "HORIZONTAL"
    cam_obj.data.ortho_scale = ortho_scale
    ca, sa = math.cos(iso.AZIMUTH_RAD), math.sin(iso.AZIMUTH_RAD)
    ce, se = math.cos(iso.ELEVATION_RAD), math.sin(iso.ELEVATION_RAD)
    dist = 10.0
    target = Vector((0.0, 0.0, target_z))
    pos = target + Vector((dist * ce * ca, dist * ce * sa, dist * se))
    cam_obj.location = pos
    direction = target - pos
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def _make_materials() -> dict:
    return {
        "hull": iso.make_metal_material("m_h_hull", (0.24, 0.27, 0.31), metallic=0.58, roughness=0.40, noise_scale=58.0, bump_strength=0.10, color_var=0.10, dust_factor=0.12),
        "dark": iso.make_metal_material("m_h_dark", (0.065, 0.070, 0.080), metallic=0.46, roughness=0.54, noise_scale=60.0, bump_strength=0.12, dust_factor=0.10),
        "steel": iso.make_metal_material("m_h_steel", (0.50, 0.54, 0.58), metallic=0.72, roughness=0.30, noise_scale=64.0, bump_strength=0.06, color_var=0.08, dust_factor=0.06),
        "blue": iso.make_metal_material("m_h_blue", (0.10, 0.28, 0.72), metallic=0.34, roughness=0.36, color_var=0.08, dust_factor=0.06),
        "yellow": iso.make_metal_material("m_h_yellow", (0.86, 0.64, 0.08), metallic=0.22, roughness=0.42, color_var=0.08, dust_factor=0.06),
        "ore_a": iso.make_metal_material("m_h_ore_a", (0.76, 0.44, 0.14), metallic=0.36, roughness=0.66, noise_scale=48.0, bump_strength=0.32, color_var=0.24),
        "ore_b": iso.make_metal_material("m_h_ore_b", (0.56, 0.29, 0.09), metallic=0.28, roughness=0.74, noise_scale=54.0, bump_strength=0.30, color_var=0.24),
        "bed_in": iso.make_metal_material("m_h_bed_in", (0.09, 0.085, 0.08), metallic=0.38, roughness=0.78, noise_scale=60.0, bump_strength=0.18, dust_factor=0.20),
        "cyan": iso.make_emissive_material("m_h_cyan", (0.28, 0.88, 1.0), strength=3.4),
        "head": iso.make_emissive_material("m_h_head", (1.0, 0.96, 0.80), strength=4.0),
        "tail": iso.make_emissive_material("m_h_tail", (1.0, 0.14, 0.08), strength=3.0),
        "amber": iso.make_emissive_material("m_h_amber", (1.0, 0.72, 0.10), strength=3.2),
        "dome": iso.make_emissive_material("m_h_dome", (0.45, 0.92, 1.0), strength=2.6),
    }


def _attach(obj: bpy.types.Object, parent: bpy.types.Object) -> bpy.types.Object:
    obj.parent = parent
    return obj


def _add_ore_pile(parent: bpy.types.Object, mats: dict, cx: float, cy: float, cz: float, sx: float, sy: float) -> list[bpy.types.Object]:
    objs = []
    chunks = [
        (0.0, 0.0, 0.022, (0.068 * sx, 0.056 * sy, 0.036), (0.14, -0.18, 0.4), mats["ore_a"]),
        (-0.032 * sx, -0.018 * sy, 0.018, (0.048 * sx, 0.042 * sy, 0.032), (-0.22, 0.16, 1.1), mats["ore_b"]),
        (0.030 * sx, 0.016 * sy, 0.020, (0.046 * sx, 0.040 * sy, 0.030), (0.18, 0.24, 0.7), mats["ore_a"]),
        (-0.018 * sx, 0.022 * sy, 0.028, (0.042 * sx, 0.038 * sy, 0.026), (-0.12, -0.26, 2.0), mats["ore_a"]),
        (0.022 * sx, -0.020 * sy, 0.026, (0.040 * sx, 0.036 * sy, 0.024), (0.28, 0.12, 1.6), mats["ore_b"]),
        (0.0, 0.002, 0.038, (0.036 * sx, 0.034 * sy, 0.022), (0.10, 0.20, 0.9), mats["ore_a"]),
    ]
    for idx, (ox, oy, oz, sc, rot, mat) in enumerate(chunks):
        o = iso.add_cube(f"Ore_{idx}", scale=sc, location=(cx + ox, cy + oy, cz + oz), rotation=rot, mat=mat, bevel=0.007)
        _attach(o, parent)
        objs.append(o)
    return objs


def build_ore_truck_rig(mats: dict):
    yaw_root = bpy.data.objects.new("TruckYaw", None)
    iso.link_obj(yaw_root)
    body_pivot = bpy.data.objects.new("TruckBody", None)
    body_pivot.parent = yaw_root
    iso.link_obj(body_pivot)

    # Lower chassis deck & yellow safety skirt trim
    _attach(iso.add_cube("Chassis", scale=(0.245, 0.108, 0.028), location=(0.0, 0.0, 0.034), mat=mats["dark"], bevel=0.004), body_pivot)
    for sy in (-0.056, 0.056):
        _attach(iso.add_cube(f"Skirt_{sy:+.2f}", scale=(0.215, 0.008, 0.010), location=(0.0, sy, 0.034), mat=mats["yellow"], bevel=0.002), body_pivot)

    # Forward armored cab (+X is forward)
    _attach(iso.add_cube("Cab", scale=(0.088, 0.112, 0.068), location=(0.072, 0.0, 0.068), mat=mats["hull"], bevel=0.008), body_pivot)
    _attach(iso.add_cube("CabStripe", scale=(0.032, 0.116, 0.058), location=(0.064, 0.0, 0.066), mat=mats["blue"], bevel=0.004), body_pivot)
    # Bull-nose front grille & bumper
    _attach(iso.add_cube("Bumper", scale=(0.022, 0.120, 0.018), location=(0.122, 0.0, 0.034), mat=mats["steel"], bevel=0.003), body_pivot)
    _attach(iso.add_cube("Grille", scale=(0.012, 0.072, 0.026), location=(0.118, 0.0, 0.054), mat=mats["dark"], bevel=0.002), body_pivot)
    # Glowing cyan visor windshield
    _attach(iso.add_cube("Visor", scale=(0.014, 0.090, 0.022), location=(0.113, 0.0, 0.079), mat=mats["cyan"][0], bevel=0.002), body_pivot)
    # Twin warm-white headlights
    for hy in (-0.044, 0.044):
        _attach(iso.add_cube(f"HeadL_{hy:+.2f}", scale=(0.010, 0.016, 0.011), location=(0.121, hy, 0.052), mat=mats["head"][0], bevel=0.001), body_pivot)
    # Roof amber hazard strobe + comms whip antenna
    _attach(bh.add_cyl("StrobeBase", 0.013, 0.008, (0.056, 0.0, 0.105), mats["dark"], vertices=10), body_pivot)
    _attach(bh.add_sphere("Strobe", 0.011, (0.056, 0.0, 0.116), mats["amber"][0], segments=10, rings=8), body_pivot)
    _attach(bh.add_cyl("WhipAnt", 0.0028, 0.058, (0.038, 0.040, 0.130), mats["steel"], vertices=6), body_pivot)

    # Rear open ribbed armored ore dump bed
    _attach(iso.add_cube("BedFloor", scale=(0.146, 0.112, 0.018), location=(-0.052, 0.0, 0.048), mat=mats["bed_in"], bevel=0.003), body_pivot)
    for sy in (-0.056, 0.056):
        _attach(iso.add_cube(f"BedWall_{sy:+.2f}", scale=(0.148, 0.012, 0.048), location=(-0.052, sy, 0.070), mat=mats["hull"], bevel=0.003), body_pivot)
        _attach(iso.add_cube(f"BedTrim_{sy:+.2f}", scale=(0.146, 0.015, 0.012), location=(-0.052, sy, 0.072), mat=mats["blue"], bevel=0.002), body_pivot)
        for rx in (-0.098, -0.052, -0.006):
            _attach(iso.add_cube(f"BedRib_{sy:+.2f}_{rx:+.2f}", scale=(0.010, 0.018, 0.044), location=(rx, sy, 0.068), mat=mats["dark"], bevel=0.001), body_pivot)
    _attach(iso.add_cube("BedTail", scale=(0.012, 0.116, 0.048), location=(-0.122, 0.0, 0.070), mat=mats["hull"], bevel=0.003), body_pivot)
    _attach(iso.add_cube("BedFront", scale=(0.012, 0.114, 0.050), location=(0.018, 0.0, 0.072), mat=mats["hull"], bevel=0.003), body_pivot)
    # Rear red taillights
    for ty in (-0.040, 0.040):
        _attach(iso.add_cube(f"TailL_{ty:+.2f}", scale=(0.008, 0.018, 0.010), location=(-0.128, ty, 0.052), mat=mats["tail"][0], bevel=0.001), body_pivot)

    # 6 rugged wheels + rotating hub lugs
    wheels = []
    for wx in (-0.088, -0.012, 0.078):
        for wy in (-0.062, 0.062):
            wp = bpy.data.objects.new(f"WP_{wx:+.2f}_{wy:+.2f}", None)
            wp.location = (wx, wy, 0.025)
            wp.parent = yaw_root
            iso.link_obj(wp)
            w = bh.add_cyl(f"Tire_{wx:+.2f}_{wy:+.2f}", 0.025, 0.022, (wx, wy, 0.025), mats["dark"], vertices=12)
            w.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            w.parent = wp
            w.location = (0.0, 0.0, 0.0)
            hub = bh.add_cyl(f"Hub_{wx:+.2f}_{wy:+.2f}", 0.011, 0.025, (wx, wy, 0.025), mats["steel"], vertices=6)
            hub.rotation_euler = (math.pi * 0.5, 0.0, 0.0)
            hub.parent = wp
            hub.location = (0.0, 0.0, 0.0)
            wheels.append(wp)

    ore_objs = _add_ore_pile(body_pivot, mats, -0.052, 0.0, 0.058, sx=1.7, sy=1.5)
    return yaw_root, body_pivot, wheels, ore_objs


def build_ore_walker_rig(mats: dict):
    yaw_root = bpy.data.objects.new("WalkerYaw", None)
    iso.link_obj(yaw_root)
    body_pivot = bpy.data.objects.new("WalkerBody", None)
    body_pivot.parent = yaw_root
    iso.link_obj(body_pivot)

    z_body = 0.068
    # Tapered armored hexapod carapace
    _attach(iso.add_cube("WCore", scale=(0.195, 0.106, 0.044), location=(0.0, 0.0, z_body), mat=mats["hull"], bevel=0.010), body_pivot)
    _attach(iso.add_cube("WTrim", scale=(0.175, 0.112, 0.012), location=(0.0, 0.0, z_body - 0.008), mat=mats["blue"], bevel=0.003), body_pivot)
    _attach(iso.add_cube("WHead", scale=(0.064, 0.088, 0.036), location=(0.095, 0.0, z_body + 0.002), mat=mats["hull"], bevel=0.006), body_pivot)
    # Glowing cyan front optical visor
    _attach(iso.add_cube("WVisor", scale=(0.014, 0.066, 0.016), location=(0.125, 0.0, z_body + 0.004), mat=mats["cyan"][0], bevel=0.002), body_pivot)
    # Rear red tail LEDs
    for ty in (-0.032, 0.032):
        _attach(iso.add_cube(f"WTail_{ty:+.2f}", scale=(0.008, 0.016, 0.009), location=(-0.100, ty, z_body + 0.004), mat=mats["tail"][0], bevel=0.001), body_pivot)
    # Pulsing cyan telemetry dome on front deck
    _attach(bh.add_cyl("WDomeBase", 0.022, 0.008, (0.066, 0.0, z_body + 0.025), mats["dark"], vertices=12), body_pivot)
    _attach(bh.add_sphere("WDome", 0.018, (0.066, 0.0, z_body + 0.032), mats["dome"][0], scale=(1.0, 1.0, 0.72), segments=12, rings=8), body_pivot)

    # Dorsal ore hopper frame
    _attach(iso.add_cube("WHopFloor", scale=(0.122, 0.094, 0.012), location=(-0.032, 0.0, z_body + 0.022), mat=mats["bed_in"], bevel=0.002), body_pivot)
    for sy in (-0.046, 0.046):
        _attach(iso.add_cube(f"WHopW_{sy:+.2f}", scale=(0.122, 0.010, 0.028), location=(-0.032, sy, z_body + 0.036), mat=mats["steel"], bevel=0.002), body_pivot)
    for sx in (-0.090, 0.026):
        _attach(iso.add_cube(f"WHopE_{sx:+.2f}", scale=(0.010, 0.096, 0.028), location=(sx, 0.0, z_body + 0.036), mat=mats["steel"], bevel=0.002), body_pivot)

    ore_objs = _add_ore_pile(body_pivot, mats, -0.032, 0.0, z_body + 0.028, sx=1.35, sy=1.25)

    # 6 articulated legs with alternating tripod gait pivots
    legs = []
    leg_defs = [
        ("FL", 0.064, 0.044, 0.088, 0.086, 0),
        ("ML", 0.0, 0.048, 0.0, 0.094, 1),
        ("RL", -0.064, 0.044, -0.088, 0.086, 0),
        ("FR", 0.064, -0.044, 0.088, -0.086, 1),
        ("MR", 0.0, -0.048, 0.0, -0.094, 0),
        ("RR", -0.064, -0.044, -0.088, -0.086, 1),
    ]
    for lname, hx, hy, fx, fy, tripod in leg_defs:
        hip = (hx, hy, z_body - 0.006)
        knee = ((hx + fx) * 0.52, (hy + fy) * 0.58, z_body + 0.014)
        foot = (fx, fy, 0.004)
        lp = bpy.data.objects.new(f"Leg_{lname}", None)
        lp.location = hip
        lp.parent = yaw_root
        iso.link_obj(lp)
        femur = bh.add_rigid_pipe_segment(f"Femur_{lname}", hip, knee, 0.009, mats["steel"], vertices=6)
        femur.parent = lp
        femur.matrix_parent_inverse = lp.matrix_world.inverted()
        tibia = bh.add_rigid_pipe_segment(f"Tibia_{lname}", knee, foot, 0.0075, mats["dark"], vertices=6)
        tibia.parent = lp
        tibia.matrix_parent_inverse = lp.matrix_world.inverted()
        pad = bh.add_cyl(f"Foot_{lname}", 0.011, 0.006, foot, mats["yellow"], vertices=6)
        pad.parent = lp
        pad.matrix_parent_inverse = lp.matrix_world.inverted()
        legs.append((lp, tripod, 1.0 if hy > 0 else -1.0))

    return yaw_root, body_pivot, legs, ore_objs


def build_ore_skimmer_rig(mats: dict):
    """Build amphibious armored hover-skimmer / catamaran ore barge (+X forward)."""
    yaw_root = bpy.data.objects.new("SkimmerYaw", None)
    iso.link_obj(yaw_root)
    body_pivot = bpy.data.objects.new("SkimmerBody", None)
    body_pivot.parent = yaw_root
    iso.link_obj(body_pivot)

    # Dark rubberized hover-cushion skirt + recessed cyan air-cushion vent glow underneath
    _attach(iso.add_cube("SkirtCore", scale=(0.242, 0.132, 0.024), location=(0.0, 0.0, 0.020), mat=mats["dark"], bevel=0.009), body_pivot)
    for sx in (-0.114, 0.114):
        cap = bh.add_cyl(f"SkirtCap_{sx:+.2f}", 0.064, 0.022, (sx, 0.0, 0.020), mats["dark"], vertices=16)
        cap.scale = (0.55, 1.0, 1.0)
        _attach(cap, body_pivot)
    # Recessed cyan hover-cushion light band visibly floating just above water
    for sy in (-0.067, 0.067):
        _attach(iso.add_cube(f"HoverGlow_{sy:+.2f}", scale=(0.188, 0.006, 0.009), location=(0.0, sy, 0.011), mat=mats["dome"][0], bevel=0.001), body_pivot)
    _attach(iso.add_cube("HoverGlowBow", scale=(0.010, 0.088, 0.009), location=(0.128, 0.0, 0.011), mat=mats["dome"][0], bevel=0.001), body_pivot)
    _attach(iso.add_cube("HoverGlowStern", scale=(0.010, 0.088, 0.009), location=(-0.128, 0.0, 0.011), mat=mats["dome"][0], bevel=0.001), body_pivot)

    # Armored catamaran pontoon hull deck + cobalt stripes + yellow marine hazard bumpers
    _attach(iso.add_cube("HullDeck", scale=(0.228, 0.116, 0.020), location=(0.0, 0.0, 0.038), mat=mats["hull"], bevel=0.005), body_pivot)
    for sy in (-0.048, 0.048):
        _attach(iso.add_cube(f"Pontoon_{sy:+.2f}", scale=(0.238, 0.030, 0.026), location=(0.0, sy, 0.036), mat=mats["hull"], bevel=0.007), body_pivot)
        _attach(iso.add_cube(f"HullStripe_{sy:+.2f}", scale=(0.190, 0.007, 0.012), location=(0.004, sy + (0.015 if sy > 0 else -0.015), 0.038), mat=mats["blue"], bevel=0.002), body_pivot)
    for bx in (-0.122, 0.122):
        _attach(iso.add_cube(f"MarineBumper_{bx:+.2f}", scale=(0.016, 0.124, 0.012), location=(bx, 0.0, 0.034), mat=mats["yellow"], bevel=0.003), body_pivot)

    # Forward sloped armored marine bridge (+X)
    _attach(iso.add_cube("Bridge", scale=(0.084, 0.098, 0.056), location=(0.068, 0.0, 0.066), mat=mats["hull"], bevel=0.008), body_pivot)
    _attach(iso.add_cube("BridgeTrim", scale=(0.028, 0.102, 0.044), location=(0.058, 0.0, 0.064), mat=mats["blue"], bevel=0.004), body_pivot)
    _attach(iso.add_cube("BridgeVisor", scale=(0.014, 0.078, 0.020), location=(0.106, 0.0, 0.075), mat=mats["cyan"][0], bevel=0.002), body_pivot)
    for hy in (-0.036, 0.036):
        _attach(iso.add_cube(f"BowL_{hy:+.2f}", scale=(0.010, 0.015, 0.010), location=(0.112, hy, 0.052), mat=mats["head"][0], bevel=0.001), body_pivot)
    _attach(bh.add_cyl("SStrobeBase", 0.012, 0.007, (0.054, 0.0, 0.097), mats["dark"], vertices=10), body_pivot)
    _attach(bh.add_sphere("SStrobe", 0.010, (0.054, 0.0, 0.106), mats["amber"][0], segments=10, rings=8), body_pivot)
    _attach(bh.add_cyl("SWhipAnt", 0.0026, 0.054, (0.038, 0.036, 0.120), mats["steel"], vertices=6), body_pivot)

    # Mid-aft ribbed ore hopper
    _attach(iso.add_cube("SHopFloor", scale=(0.114, 0.096, 0.014), location=(-0.032, 0.0, 0.050), mat=mats["bed_in"], bevel=0.002), body_pivot)
    for sy in (-0.048, 0.048):
        _attach(iso.add_cube(f"SHopW_{sy:+.2f}", scale=(0.116, 0.010, 0.036), location=(-0.032, sy, 0.066), mat=mats["hull"], bevel=0.002), body_pivot)
        for rx in (-0.068, -0.032, 0.004):
            _attach(iso.add_cube(f"SHopRib_{sy:+.2f}_{rx:+.2f}", scale=(0.008, 0.015, 0.034), location=(rx, sy, 0.065), mat=mats["dark"], bevel=0.001), body_pivot)
    for sx in (-0.088, 0.024):
        _attach(iso.add_cube(f"SHopE_{sx:+.2f}", scale=(0.010, 0.098, 0.036), location=(sx, 0.0, 0.066), mat=mats["hull"], bevel=0.002), body_pivot)

    # Twin rear ducted air-propeller fan shrouds with spinning impeller hubs/blades
    fans = []
    for fy in (-0.038, 0.038):
        fx, fz = -0.104, 0.068
        shroud = bh.add_torus(f"FanShroud_{fy:+.2f}", 0.028, 0.008, (fx, fy, fz), mats["steel"], rotation=(0.0, math.pi * 0.5, 0.0), major_seg=18, minor_seg=8)
        _attach(shroud, body_pivot)
        # Mounting pylon to deck
        _attach(iso.add_cube(f"FanPylon_{fy:+.2f}", scale=(0.024, 0.014, 0.028), location=(fx, fy, 0.044), mat=mats["dark"], bevel=0.002), body_pivot)
        fp = bpy.data.objects.new(f"FanPivot_{fy:+.2f}", None)
        fp.location = (fx, fy, fz)
        fp.parent = body_pivot
        iso.link_obj(fp)
        hub = bh.add_cyl(f"FanHub_{fy:+.2f}", 0.008, 0.014, (0.0, 0.0, 0.0), mats["dark"], vertices=10)
        hub.rotation_euler = (0.0, math.pi * 0.5, 0.0)
        hub.parent = fp
        for bi in range(2):
            bl = iso.add_cube(f"FanBlade_{fy:+.2f}_{bi}", scale=(0.004, 0.046, 0.008), location=(0.0, 0.0, 0.0), rotation=(math.radians(bi * 90.0), 0.18, 0.0), mat=mats["dark"], bevel=0.001)
            bl.parent = fp
        fans.append(fp)
        # Stern red nav light
        _attach(iso.add_cube(f"SternL_{fy:+.2f}", scale=(0.008, 0.016, 0.009), location=(-0.128, fy, 0.044), mat=mats["tail"][0], bevel=0.001), body_pivot)

    ore_objs = _add_ore_pile(body_pivot, mats, -0.032, 0.0, 0.056, sx=1.45, sy=1.25)
    return yaw_root, body_pivot, fans, ore_objs


def _postprocess_cell(png_path: Path) -> Image.Image:
    im = Image.open(png_path).convert("RGBA")
    # Premultiplied LANCZOS downscale 160x128 -> 80x64
    small = im.convert("RGBa").resize((CELL_W, CELL_H), Image.Resampling.LANCZOS).convert("RGBA")
    # Apply approved BC-3 retro-Factorio style
    styled = bc3_style.stylize_bc3_frame(small)
    refined = pss.refine_shadows(styled, shadow_scale=0.72, edge_fade_px=6)
    # Alpha floor 6 + strict border_a == 0 clamp
    px = refined.load()
    w, h = refined.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 6 or x == 0 or y == 0 or x == w - 1 or y == h - 1:
                px[x, y] = (0, 0, 0, 0)
    return refined


def render_truck_sheet() -> None:
    iso.clear_scene()
    verify_hauler_projection()
    scene = bpy.context.scene
    setup_hauler_studio(scene, RENDER_W, RENDER_H, ORTHO_HAULER, TARGET_Z_HAULER)
    mats = _make_materials()
    yaw_root, body_pivot, wheels, ore_objs = build_ore_truck_rig(mats)
    yaw_root.scale = (TRUCK_MAP_SCALE, TRUCK_MAP_SCALE, TRUCK_MAP_SCALE)

    tmp_dir = TMP_ROOT / "truck"
    tmp_dir.mkdir(parents=True, exist_ok=True)
    sheet = Image.new("RGBA", (CELL_W * 4, CELL_H * 16), (0, 0, 0, 0))

    for loaded in (True, False):
        for o in ore_objs:
            o.hide_render = not loaded
        for d_idx, yaw_deg in enumerate(DIR_YAWS_DEG):
            yaw_root.rotation_euler = (0.0, 0.0, math.radians(yaw_deg))
            row = (0 if loaded else 8) + d_idx
            for f_idx in range(4):
                bob = 0.0020 if f_idx % 2 == 0 else -0.0012
                body_pivot.location = (0.0, 0.0, bob)
                for wp in wheels:
                    wp.rotation_euler = (0.0, math.radians(f_idx * 45.0), 0.0)
                iso.set_input(mats["amber"][1], ("Emission Strength",), 4.6 if f_idx in (0, 1) else 0.8)
                out_f = tmp_dir / f"r{row:02d}_c{f_idx}.png"
                scene.render.filepath = str(out_f)
                bpy.ops.render.render(write_still=True)
                cell = _postprocess_cell(out_f)
                sheet.paste(cell, (f_idx * CELL_W, row * CELL_H))

    q = sheet.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    OUT_TRUCK_PNG.parent.mkdir(parents=True, exist_ok=True)
    q.save(OUT_TRUCK_PNG, "PNG", optimize=True)
    print(f"Saved {OUT_TRUCK_PNG} ({q.size[0]}x{q.size[1]}, {OUT_TRUCK_PNG.stat().st_size // 1024} KiB)", flush=True)


def render_walker_sheet() -> None:
    iso.clear_scene()
    verify_hauler_projection()
    scene = bpy.context.scene
    setup_hauler_studio(scene, RENDER_W, RENDER_H, ORTHO_HAULER, TARGET_Z_HAULER)
    mats = _make_materials()
    yaw_root, body_pivot, legs, ore_objs = build_ore_walker_rig(mats)
    yaw_root.scale = (WALKER_MAP_SCALE, WALKER_MAP_SCALE, WALKER_MAP_SCALE)

    tmp_dir = TMP_ROOT / "walker"
    tmp_dir.mkdir(parents=True, exist_ok=True)
    sheet = Image.new("RGBA", (CELL_W * 4, CELL_H * 16), (0, 0, 0, 0))

    # Alternating tripod gait: phase angles over 4 frames
    gait_stride = [0.0, 1.0, 0.0, -1.0]
    gait_lift = [0.0, 1.0, 0.0, 0.0]

    for loaded in (True, False):
        for o in ore_objs:
            o.hide_render = not loaded
        for d_idx, yaw_deg in enumerate(DIR_YAWS_DEG):
            yaw_root.rotation_euler = (0.0, 0.0, math.radians(yaw_deg))
            row = (0 if loaded else 8) + d_idx
            for f_idx in range(4):
                body_pivot.location = (0.0, 0.0, 0.0030 if f_idx % 2 == 1 else -0.0015)
                for lp, tripod, side_sgn in legs:
                    ph_idx = (f_idx + (2 if tripod == 1 else 0)) % 4
                    st = gait_stride[ph_idx]
                    lf = gait_lift[ph_idx]
                    lp.rotation_euler = (0.0, math.radians(-10.0 * lf), math.radians(14.0 * st * side_sgn))
                iso.set_input(mats["dome"][1], ("Emission Strength",), 4.0 if f_idx in (0, 1) else 1.5)
                out_f = tmp_dir / f"r{row:02d}_c{f_idx}.png"
                scene.render.filepath = str(out_f)
                bpy.ops.render.render(write_still=True)
                cell = _postprocess_cell(out_f)
                sheet.paste(cell, (f_idx * CELL_W, row * CELL_H))

    q = sheet.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    OUT_WALKER_PNG.parent.mkdir(parents=True, exist_ok=True)
    q.save(OUT_WALKER_PNG, "PNG", optimize=True)
    print(f"Saved {OUT_WALKER_PNG} ({q.size[0]}x{q.size[1]}, {OUT_WALKER_PNG.stat().st_size // 1024} KiB)", flush=True)


def render_skimmer_sheet() -> None:
    iso.clear_scene()
    verify_hauler_projection()
    scene = bpy.context.scene
    setup_hauler_studio(scene, RENDER_W, RENDER_H, ORTHO_HAULER, TARGET_Z_HAULER)
    mats = _make_materials()
    yaw_root, body_pivot, fans, ore_objs = build_ore_skimmer_rig(mats)
    yaw_root.scale = (SKIMMER_MAP_SCALE, SKIMMER_MAP_SCALE, SKIMMER_MAP_SCALE)

    tmp_dir = TMP_ROOT / "skimmer"
    tmp_dir.mkdir(parents=True, exist_ok=True)
    sheet = Image.new("RGBA", (CELL_W * 4, CELL_H * 16), (0, 0, 0, 0))

    for loaded in (True, False):
        for o in ore_objs:
            o.hide_render = not loaded
        for d_idx, yaw_deg in enumerate(DIR_YAWS_DEG):
            yaw_root.rotation_euler = (0.0, 0.0, math.radians(yaw_deg))
            row = (0 if loaded else 8) + d_idx
            for f_idx in range(4):
                phase = f_idx * (math.pi * 0.5)
                body_pivot.location = (0.0, 0.0, 0.0028 * math.sin(phase) + 0.003)
                for fp in fans:
                    fp.rotation_euler = (math.radians(f_idx * 45.0), 0.0, 0.0)
                iso.set_input(mats["amber"][1], ("Emission Strength",), 4.6 if f_idx in (0, 1) else 0.8)
                iso.set_input(mats["dome"][1], ("Emission Strength",), 2.4 + 1.2 * (0.5 + 0.5 * math.sin(phase)))
                out_f = tmp_dir / f"r{row:02d}_c{f_idx}.png"
                scene.render.filepath = str(out_f)
                bpy.ops.render.render(write_still=True)
                cell = _postprocess_cell(out_f)
                sheet.paste(cell, (f_idx * CELL_W, row * CELL_H))

    q = sheet.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    OUT_SKIMMER_PNG.parent.mkdir(parents=True, exist_ok=True)
    q.save(OUT_SKIMMER_PNG, "PNG", optimize=True)
    print(f"Saved {OUT_SKIMMER_PNG} ({q.size[0]}x{q.size[1]}, {OUT_SKIMMER_PNG.stat().st_size // 1024} KiB)", flush=True)


def render_product_icon() -> None:
    iso.clear_scene()
    scene = bpy.context.scene
    setup_hauler_studio(scene, 256, 256, iso.ORTHO_SCALE * 0.28, 0.055)
    mats = _make_materials()
    yaw_root, _, _, _ = build_ore_truck_rig(mats)
    yaw_root.rotation_euler = (0.0, 0.0, math.radians(-22.0))
    iso.set_input(mats["amber"][1], ("Emission Strength",), 3.6)
    sc_obj = bpy.data.objects.get("ShadowCatcher")
    if sc_obj is not None:
        sc_obj.hide_render = True

    tmp_icon = TMP_ROOT / "product_truck_raw.png"
    tmp_icon.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(tmp_icon)
    bpy.ops.render.render(write_still=True)

    im = Image.open(tmp_icon).convert("RGBA")
    # Clean faint shadow-catcher matte & center tightly into 128x128
    data = bytearray(im.tobytes())
    w, h = im.size
    x0, y0, x1, y1 = w, h, 0, 0
    for y in range(h):
        row = y * w * 4
        for x in range(w):
            i = row + x * 4
            r, g, b, a = data[i], data[i + 1], data[i + 2], data[i + 3]
            if a < 90 or (a < 210 and (r + g + b) < 42):
                data[i] = data[i + 1] = data[i + 2] = data[i + 3] = 0
            else:
                if x < x0: x0 = x
                if y < y0: y0 = y
                if x > x1: x1 = x
                if y > y1: y1 = y
    cleaned = Image.frombytes("RGBA", (w, h), bytes(data))
    crop = cleaned.crop((max(0, x0 - 4), max(0, y0 - 4), min(w, x1 + 5), min(h, y1 + 5)))
    sc = min(116.0 / crop.width, 116.0 / crop.height)
    nw, nh = max(1, int(round(crop.width * sc))), max(1, int(round(crop.height * sc)))
    pre = crop.convert("RGBa").resize((nw, nh), Image.Resampling.LANCZOS).convert("RGBA")
    r_c, g_c, b_c, a_c = pre.split()
    rgb_s = Image.merge("RGB", (r_c, g_c, b_c)).filter(ImageFilter.UnsharpMask(radius=0.8, percent=45, threshold=2))
    rs, gs, bs = rgb_s.split()
    pre = Image.merge("RGBA", (rs, gs, bs, a_c))
    out = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    out.alpha_composite(pre, ((128 - nw) // 2, (128 - nh) // 2))
    OUT_ICON_PNG.parent.mkdir(parents=True, exist_ok=True)
    out.save(OUT_ICON_PNG, "PNG", optimize=True)
    print(f"Saved {OUT_ICON_PNG} ({out.size[0]}x{out.size[1]}, {OUT_ICON_PNG.stat().st_size // 1024} KiB)", flush=True)


def build_all() -> None:
    if "--skimmer-only" in sys.argv:
        render_skimmer_sheet()
        return
    render_truck_sheet()
    render_walker_sheet()
    render_skimmer_sheet()
    render_product_icon()


if __name__ == "__main__":
    build_all()
