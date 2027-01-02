#!/usr/bin/env python3
"""Hero-tier 2x HD Blender 4.0 builder for OutpostHD ocean hydro-telemetry buoys.

Outputs:
  assets/tsets_hd/terraform_buoys.png (256x128 RGBA = 2 slots of 128x128, BC-3 stylized)
    Slot 0: safety-orange hazard collar + radar telemetry mast
    Slot 1: brushed-steel telemetry collar + sensor mast
"""

from __future__ import annotations

import math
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
OUT_PNG = REPO_ROOT / "assets" / "tsets_hd" / "terraform_buoys.png"
TMP_DIR = REPO_ROOT / ".build" / "blender_frames" / "terraform_buoys"
CYCLES_SAMPLES = 44


def _render_buoy(slot: int, out_path: Path) -> None:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=256, samples=CYCLES_SAMPLES)
    cam = scene.camera
    cam.data.ortho_scale = iso.ORTHO_SCALE * 0.62
    from mathutils import Vector
    ca, sa = math.cos(iso.AZIMUTH_RAD), math.sin(iso.AZIMUTH_RAD)
    ce, se = math.cos(iso.ELEVATION_RAD), math.sin(iso.ELEVATION_RAD)
    target = Vector((0.0, 0.0, 0.09))
    pos = target + Vector((10.0 * ce * ca, 10.0 * ce * sa, 10.0 * se))
    cam.location = pos
    cam.rotation_euler = (target - pos).to_track_quat("-Z", "Y").to_euler()

    m_ring = iso.make_metal_material("m_b_ring", (0.10, 0.12, 0.15), metallic=0.58, roughness=0.46, dust_factor=0.0)
    m_steel = iso.make_metal_material("m_b_steel", (0.48, 0.52, 0.56), metallic=0.68, roughness=0.34, dust_factor=0.0)
    m_accent = iso.make_metal_material(
        "m_b_accent",
        (0.84, 0.34, 0.04) if slot == 0 else (0.28, 0.52, 0.72),
        metallic=0.30,
        roughness=0.38,
        dust_factor=0.0,
    )
    m_dark = iso.make_metal_material("m_b_dark", (0.06, 0.07, 0.09), metallic=0.52, roughness=0.48, dust_factor=0.0)
    m_beacon, _ = iso.make_emissive_material(
        "m_b_beacon",
        (1.0, 0.66, 0.18) if slot == 0 else (0.36, 0.90, 1.0),
        strength=4.2,
    )

    # Octagonal hull float + bumper ring + collar
    bh.add_cyl("FloatBase", 0.115, 0.048, (0.0, 0.0, 0.024), m_ring, vertices=8)
    bh.add_torus("Bumper", 0.118, 0.016, (0.0, 0.0, 0.030), m_dark, major_seg=12, minor_seg=6)
    bh.add_cone("Collar", 0.088, 0.066, 0.056, (0.0, 0.0, 0.074), m_accent, vertices=8)

    # Sensor deck & lattice/mast
    bh.add_cyl("Deck", 0.070, 0.014, (0.0, 0.0, 0.106), m_steel, vertices=8)
    for k in range(3):
        ang = math.radians(k * 120.0 + 30.0)
        bx, by = math.cos(ang) * 0.040, math.sin(ang) * 0.040
        bh.add_rigid_pipe_segment(f"Leg_{k}", (bx, by, 0.110), (bx * 0.35, by * 0.35, 0.220), 0.008, m_steel, vertices=6)
    bh.add_cyl("Housing", 0.034, 0.042, (0.0, 0.0, 0.222), m_dark, vertices=8)
    bh.add_cyl("Mast", 0.010, 0.072, (0.0, 0.0, 0.270), m_steel, vertices=8)
    bh.add_sphere("Beacon", 0.020, (0.0, 0.0, 0.312), m_beacon, segments=10, rings=8)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)


def build_buoys() -> None:
    TMP_DIR.mkdir(parents=True, exist_ok=True)
    sheet = Image.new("RGBA", (256, 128), (0, 0, 0, 0))
    for slot in (0, 1):
        raw_p = TMP_DIR / f"buoy_{slot}.png"
        _render_buoy(slot, raw_p)
        im = Image.open(raw_p).convert("RGBA")
        small = im.convert("RGBa").resize((128, 128), Image.Resampling.LANCZOS).convert("RGBA")
        styled = bc3_style.stylize_bc3_frame(small)
        refined = pss.refine_shadows(styled, shadow_scale=0.55, edge_fade_px=12)
        px = refined.load()
        for y in range(128):
            for x in range(128):
                r, g, b, a = px[x, y]
                if a < 8 or x == 0 or y == 0 or x == 127 or y == 127:
                    px[x, y] = (0, 0, 0, 0)
        sheet.paste(refined, (slot * 128, 0))
    q = sheet.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    OUT_PNG.parent.mkdir(parents=True, exist_ok=True)
    q.save(OUT_PNG, "PNG", optimize=True)
    print(f"Saved {OUT_PNG} ({q.size[0]}x{q.size[1]}, {OUT_PNG.stat().st_size // 1024} KiB)", flush=True)


if __name__ == "__main__":
    build_buoys()
