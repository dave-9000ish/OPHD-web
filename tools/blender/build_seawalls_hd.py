#!/usr/bin/env python3
"""Hero-tier 2x HD Blender 4.0 builder for OutpostHD 3D buttressed concrete sea walls.

Renders 22 calibrated 256x128 pieces per planet (mars, mercury, ganymede) to
.build/blender_frames/seawalls/<planet>/{deck_01..15,vwall_1..3,corner_4..7}.png:
  - deck_01..15: beveled precast concrete quay coping deck with expansion joints,
                 bullnose outer lip, 3D galvanized steel double railings, heavy cast-iron
                 mooring bollards at exposed corners, and subtle safety hazard curb ticks.
  - vwall_1..3:  true vertical retaining walls hanging straight down into water with
                 5 tapered counterfort buttress piers/edge, recessed concrete panels,
                 horizontal steel conduit pipe + clamps, and wet dark tide-stain footing.
  - corner_4..7: matching concave inner elbow concrete coping caps + mooring bollard.

Uses iso_studio.py's exact 128x55 isometric camera (render_size=512, crop bottom half
y in [256, 512] -> premultiplied LANCZOS 256x128 -> BC-3 stylized).
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bpy
from PIL import Image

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

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_ROOT = REPO_ROOT / ".build" / "blender_frames" / "seawalls"
CYCLES_SAMPLES = 44

SEAWALL_MAT_PALS = {
    "mars": {
        "conc": (0.48, 0.45, 0.41),
        "conc_dark": (0.28, 0.25, 0.22),
        "wall": (0.40, 0.37, 0.33),
        "pier": (0.50, 0.46, 0.41),
        "wet": (0.12, 0.14, 0.15),
        "rail": (0.24, 0.26, 0.28),
        "pipe": (0.36, 0.38, 0.40),
        "bollard": (0.14, 0.14, 0.16),
        "hazard": (0.76, 0.56, 0.10),
        "dust": 0.18,
    },
    "mercury": {
        "conc": (0.44, 0.45, 0.48),
        "conc_dark": (0.24, 0.25, 0.28),
        "wall": (0.36, 0.37, 0.41),
        "pier": (0.47, 0.48, 0.52),
        "wet": (0.10, 0.12, 0.15),
        "rail": (0.22, 0.24, 0.28),
        "pipe": (0.34, 0.36, 0.40),
        "bollard": (0.12, 0.13, 0.16),
        "hazard": (0.72, 0.58, 0.14),
        "dust": 0.04,
    },
    "ganymede": {
        "conc": (0.46, 0.48, 0.52),
        "conc_dark": (0.25, 0.27, 0.31),
        "wall": (0.38, 0.40, 0.45),
        "pier": (0.49, 0.51, 0.56),
        "wet": (0.10, 0.14, 0.18),
        "rail": (0.24, 0.28, 0.32),
        "pipe": (0.36, 0.40, 0.44),
        "bollard": (0.13, 0.15, 0.18),
        "hazard": (0.74, 0.60, 0.16),
        "dust": 0.02,
    },
}

DECK_W = 0.165
DECK_H = 0.024
WALL_DEPTH = 0.175


def _make_mats(planet: str) -> dict:
    p = SEAWALL_MAT_PALS[planet]
    return {
        "conc": iso.make_metal_material("m_sw_conc", p["conc"], metallic=0.06, roughness=0.78, noise_scale=54.0, bump_strength=0.18, color_var=0.14, dust_factor=p["dust"]),
        "conc_dark": iso.make_metal_material("m_sw_cdark", p["conc_dark"], metallic=0.08, roughness=0.84, noise_scale=58.0, bump_strength=0.20, color_var=0.12, dust_factor=p["dust"]),
        "wall": iso.make_metal_material("m_sw_wall", p["wall"], metallic=0.06, roughness=0.82, noise_scale=50.0, bump_strength=0.22, color_var=0.14, dust_factor=p["dust"] * 0.6),
        "pier": iso.make_metal_material("m_sw_pier", p["pier"], metallic=0.06, roughness=0.76, noise_scale=52.0, bump_strength=0.18, color_var=0.12, dust_factor=p["dust"] * 0.5),
        "wet": iso.make_metal_material("m_sw_wet", p["wet"], metallic=0.12, roughness=0.42, noise_scale=56.0, bump_strength=0.20, color_var=0.16, dust_factor=0.0),
        "rail": iso.make_metal_material("m_sw_rail", p["rail"], metallic=0.72, roughness=0.34, noise_scale=48.0, bump_strength=0.06, dust_factor=0.04),
        "pipe": iso.make_metal_material("m_sw_pipe", p["pipe"], metallic=0.66, roughness=0.38, noise_scale=50.0, bump_strength=0.08, dust_factor=0.05),
        "bollard": iso.make_metal_material("m_sw_bollard", p["bollard"], metallic=0.68, roughness=0.44, dust_factor=0.04),
        "hazard": iso.make_metal_material("m_sw_hazard", p["hazard"], metallic=0.14, roughness=0.52, color_var=0.08, dust_factor=p["dust"] * 0.5),
    }


def _setup_scene(hide_shadow_catcher: bool = False) -> bpy.types.Scene:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=512, samples=CYCLES_SAMPLES)
    scene.render.use_border = True
    scene.render.use_crop_to_border = False
    scene.render.border_min_x = 0.0
    scene.render.border_max_x = 1.0
    scene.render.border_min_y = 0.0
    scene.render.border_max_y = 0.56
    if hide_shadow_catcher:
        sc = bpy.data.objects.get("ShadowCatcher")
        if sc is not None:
            sc.hide_render = True
    return scene


def _save_256x128(raw_path: Path, out_path: Path, shadow_scale: float = 0.65) -> None:
    im = Image.open(raw_path).convert("RGBA")
    # Bottom half [256..512] corresponds exactly to the 128x64 (256x128 @ 2x) tile cell
    crop = im.crop((0, 256, 512, 512))
    small = crop.convert("RGBa").resize((256, 128), Image.Resampling.LANCZOS).convert("RGBA")
    styled = bc3_style.stylize_bc3_frame(small)
    refined = pss.refine_shadows(styled, shadow_scale=shadow_scale, edge_fade_px=0)
    px = refined.load()
    for y in range(128):
        for x in range(256):
            if px[x, y][3] < 6:
                px[x, y] = (0, 0, 0, 0)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    refined.save(out_path, "PNG", optimize=True)


def _add_bollard(name: str, x: float, y: float, z: float, mats: dict) -> None:
    iso.add_cube(f"{name}_Base", scale=(0.044, 0.044, 0.008), location=(x, y, z + 0.004), mat=mats["conc_dark"], bevel=0.002)
    bh.add_cyl(f"{name}_Post", 0.015, 0.036, (x, y, z + 0.022), mats["bollard"], vertices=10)
    bh.add_cyl(f"{name}_Cap", 0.020, 0.010, (x, y, z + 0.041), mats["bollard"], vertices=10)


def _add_deck_edge(edge_name: str, mats: dict) -> None:
    """Add beveled precast concrete quay deck + 3D steel safety railing along one tile edge.

    Verified iso_studio.py edge mapping:
      SE (mask & 1): x = +0.5    NW (mask & 2): x = -0.5
      SW (mask & 4): y = -0.5    NE (mask & 8): y = +0.5
    """
    is_x_edge = edge_name in ("SE", "NW")
    sgn = 1.0 if edge_name in ("SE", "NE") else -1.0
    c_off = sgn * (0.5 - DECK_W * 0.5)
    r_off = sgn * (0.5 - 0.024)
    lip_off = sgn * (0.5 - 0.016)
    curb_off = sgn * (0.5 - DECK_W + 0.012)

    # 3 segmented precast concrete slabs per edge for crisp expansion joints
    for si in range(3):
        t0 = -0.5 + si / 3.0
        t1 = -0.5 + (si + 1) / 3.0
        tc = (t0 + t1) * 0.5
        tlen = (t1 - t0) - 0.008
        if is_x_edge:
            iso.add_cube(f"Slab_{edge_name}_{si}", scale=(DECK_W, tlen, DECK_H), location=(c_off, tc, DECK_H * 0.5), mat=mats["conc"], bevel=0.003)
        else:
            iso.add_cube(f"Slab_{edge_name}_{si}", scale=(tlen, DECK_W, DECK_H), location=(tc, c_off, DECK_H * 0.5), mat=mats["conc"], bevel=0.003)

    # Bullnose outer concrete lip & dark recessed inner land-side curb
    if is_x_edge:
        iso.add_cube(f"Lip_{edge_name}", scale=(0.032, 1.0, DECK_H + 0.008), location=(lip_off, 0.0, (DECK_H + 0.008) * 0.5), mat=mats["pier"], bevel=0.004)
        iso.add_cube(f"Curb_{edge_name}", scale=(0.022, 1.0, 0.014), location=(curb_off, 0.0, DECK_H + 0.005), mat=mats["conc_dark"], bevel=0.002)
        for hi in (-0.34, 0.0, 0.34):
            iso.add_cube(f"Haz_{edge_name}_{hi:+.2f}", scale=(0.014, 0.11, 0.004), location=(sgn * (0.5 - 0.056), hi, DECK_H + 0.001), mat=mats["hazard"], bevel=0.001)
    else:
        iso.add_cube(f"Lip_{edge_name}", scale=(1.0, 0.032, DECK_H + 0.008), location=(0.0, lip_off, (DECK_H + 0.008) * 0.5), mat=mats["pier"], bevel=0.004)
        iso.add_cube(f"Curb_{edge_name}", scale=(1.0, 0.022, 0.014), location=(0.0, curb_off, DECK_H + 0.005), mat=mats["conc_dark"], bevel=0.002)
        for hi in (-0.34, 0.0, 0.34):
            iso.add_cube(f"Haz_{edge_name}_{hi:+.2f}", scale=(0.11, 0.014, 0.004), location=(hi, sgn * (0.5 - 0.056), DECK_H + 0.001), mat=mats["hazard"], bevel=0.001)

    # 3D galvanized steel double safety railings (posts + top/mid rails)
    post_ts = (-0.42, -0.21, 0.0, 0.21, 0.42)
    z_base = DECK_H + 0.006
    rail_h = 0.044
    for pi, pt in enumerate(post_ts):
        px, py = (r_off, pt) if is_x_edge else (pt, r_off)
        bh.add_cyl(f"RPost_{edge_name}_{pi}", 0.0055, rail_h, (px, py, z_base + rail_h * 0.5), mats["rail"], vertices=6)
    for rz in (z_base + rail_h * 0.52, z_base + rail_h - 0.004):
        p0 = (r_off, -0.49) if is_x_edge else (-0.49, r_off)
        p1 = (r_off, 0.49) if is_x_edge else (0.49, r_off)
        bh.add_rigid_pipe_segment(f"Rail_{edge_name}_{rz:.3f}", (p0[0], p0[1], rz), (p1[0], p1[1], rz), 0.0045, mats["rail"], vertices=6)


def _add_vertical_wall(edge_name: str, mats: dict) -> None:
    """Add true vertical counterfort buttressed retaining wall hanging down from z=0.004 to z=-0.175."""
    is_x_edge = edge_name == "NW"  # x = -0.5 facing SE (sunlit)
    # Center the wall slightly inside the water tile edge so outer edge stays flush with coping deck
    if is_x_edge:
        # Face normal toward +X
        wx = -0.5 + 0.018
        iso.add_cube(f"WallMain_{edge_name}", scale=(0.036, 1.0, WALL_DEPTH), location=(wx, 0.0, -WALL_DEPTH * 0.5 + 0.004), mat=mats["wall"], bevel=0.003)
        # Tide-stain wet waterline footing band
        iso.add_cube(f"WallWet_{edge_name}", scale=(0.040, 1.0, 0.036), location=(wx + 0.002, 0.0, -WALL_DEPTH + 0.018), mat=mats["wet"], bevel=0.002)
        # Top concrete coping drip shadow lip
        iso.add_cube(f"WallCap_{edge_name}", scale=(0.046, 1.0, 0.018), location=(wx + 0.004, 0.0, -0.005), mat=mats["conc_dark"], bevel=0.002)
        # 5 tapered counterfort buttress piers
        for pi in range(5):
            ty = -0.40 + pi * 0.20
            iso.add_cube(f"PierTop_{edge_name}_{pi}", scale=(0.042, 0.042, WALL_DEPTH - 0.010), location=(wx + 0.022, ty, -WALL_DEPTH * 0.5 + 0.004), rotation=(0.0, -0.09, 0.0), mat=mats["pier"], bevel=0.004)
        # Horizontal galvanized conduit/drainage pipe mid-wall + clamps
        bh.add_rigid_pipe_segment(f"Pipe_{edge_name}", (wx + 0.036, -0.50, -0.088), (wx + 0.036, 0.50, -0.088), 0.012, mats["pipe"], vertices=8)
        for ci in (-0.30, -0.10, 0.10, 0.30):
            iso.add_cube(f"Clamp_{edge_name}_{ci:+.2f}", scale=(0.018, 0.014, 0.032), location=(wx + 0.036, ci, -0.088), mat=mats["bollard"], bevel=0.001)
    else:
        # NE edge of water tile: y = +0.5 facing -Y (shadowed)
        wy = 0.5 - 0.018
        iso.add_cube(f"WallMain_{edge_name}", scale=(1.0, 0.036, WALL_DEPTH), location=(0.0, wy, -WALL_DEPTH * 0.5 + 0.004), mat=mats["wall"], bevel=0.003)
        iso.add_cube(f"WallWet_{edge_name}", scale=(1.0, 0.040, 0.036), location=(0.0, wy - 0.002, -WALL_DEPTH + 0.018), mat=mats["wet"], bevel=0.002)
        iso.add_cube(f"WallCap_{edge_name}", scale=(1.0, 0.046, 0.018), location=(0.0, wy - 0.004, -0.005), mat=mats["conc_dark"], bevel=0.002)
        for pi in range(5):
            tx = -0.40 + pi * 0.20
            iso.add_cube(f"PierTop_{edge_name}_{pi}", scale=(0.042, 0.042, WALL_DEPTH - 0.010), location=(tx, wy - 0.022, -WALL_DEPTH * 0.5 + 0.004), rotation=(-0.09, 0.0, 0.0), mat=mats["pier"], bevel=0.004)
        bh.add_rigid_pipe_segment(f"Pipe_{edge_name}", (-0.50, wy - 0.036, -0.088), (0.50, wy - 0.036, -0.088), 0.012, mats["pipe"], vertices=8)
        for ci in (-0.30, -0.10, 0.10, 0.30):
            iso.add_cube(f"Clamp_{edge_name}_{ci:+.2f}", scale=(0.014, 0.018, 0.032), location=(ci, wy - 0.036, -0.088), mat=mats["bollard"], bevel=0.001)


def render_planet(planet: str) -> None:
    out_dir = OUT_ROOT / planet
    raw_tmp = out_dir / "_raw.png"
    out_dir.mkdir(parents=True, exist_ok=True)

    # 1. Row 5: 15 coping deck bitmasks
    for mask in range(1, 16):
        scene = _setup_scene(hide_shadow_catcher=False)
        mats = _make_mats(planet)
        if mask & 1:
            _add_deck_edge("SE", mats)
        if mask & 2:
            _add_deck_edge("NW", mats)
        if mask & 4:
            _add_deck_edge("SW", mats)
        if mask & 8:
            _add_deck_edge("NE", mats)
        # Add heavy cast-iron mooring bollards at exposed outer corners
        for bx, by, m1, m2 in (
            (0.5 - DECK_W * 0.55, -0.5 + DECK_W * 0.55, 1, 4),
            (-0.5 + DECK_W * 0.55, -0.5 + DECK_W * 0.55, 2, 4),
            (0.5 - DECK_W * 0.55, 0.5 - DECK_W * 0.55, 1, 8),
            (-0.5 + DECK_W * 0.55, 0.5 - DECK_W * 0.55, 2, 8),
        ):
            if (mask & m1) and (mask & m2):
                _add_bollard(f"Bol_{m1}_{m2}", bx, by, DECK_H, mats)
        scene.render.filepath = str(raw_tmp)
        bpy.ops.render.render(write_still=True)
        _save_256x128(raw_tmp, out_dir / f"deck_{mask:02d}.png", shadow_scale=0.62)

    # 2. Row 6 cols 1..3: 3 true vertical retaining walls (hide shadow catcher so wall floats cleanly on water)
    for wmask in (1, 2, 3):
        scene = _setup_scene(hide_shadow_catcher=True)
        mats = _make_mats(planet)
        if wmask & 1:
            _add_vertical_wall("NW", mats)
        if wmask & 2:
            _add_vertical_wall("NE", mats)
        if wmask == 3:
            # Heavy chamfered corner pier where NW & NE walls meet at (-0.5, +0.5)
            iso.add_cube("CornerPier", scale=(0.072, 0.072, WALL_DEPTH + 0.008), location=(-0.5 + 0.036, 0.5 - 0.036, -WALL_DEPTH * 0.5 + 0.002), mat=mats["pier"], bevel=0.008)
        scene.render.filepath = str(raw_tmp)
        bpy.ops.render.render(write_still=True)
        _save_256x128(raw_tmp, out_dir / f"vwall_{wmask}.png", shadow_scale=1.0)

    # 3. Row 6 cols 4..7: 4 concave inner corner caps
    corner_coords = [
        (4, 0.5 - DECK_W * 0.5, -0.5 + DECK_W * 0.5),
        (5, -0.5 + DECK_W * 0.5, -0.5 + DECK_W * 0.5),
        (6, 0.5 - DECK_W * 0.5, 0.5 - DECK_W * 0.5),
        (7, -0.5 + DECK_W * 0.5, 0.5 - DECK_W * 0.5),
    ]
    for col_idx, cx, cy in corner_coords:
        scene = _setup_scene(hide_shadow_catcher=False)
        mats = _make_mats(planet)
        iso.add_cube("CornerCap", scale=(DECK_W, DECK_W, DECK_H), location=(cx, cy, DECK_H * 0.5), mat=mats["conc"], bevel=0.003)
        _add_bollard("CBol", cx, cy, DECK_H, mats)
        scene.render.filepath = str(raw_tmp)
        bpy.ops.render.render(write_still=True)
        _save_256x128(raw_tmp, out_dir / f"corner_{col_idx}.png", shadow_scale=0.62)

    raw_tmp.unlink(missing_ok=True)
    print(f"Rendered 22 hero seawall pieces for {planet} -> {out_dir}", flush=True)


def build_all() -> None:
    for planet in ("mars", "mercury", "ganymede"):
        render_planet(planet)


if __name__ == "__main__":
    build_all()
