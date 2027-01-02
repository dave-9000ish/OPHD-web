#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD destroyed.png (3 variants).

Matched faithfully to data/structures/destroyed.png (slots x=0, 128, 256 -> x=0, 256, 512):
  - Variant 0: collapsed steel girders, twisted dome ribs, broken tube stubs, amber lattice mast
  - Variant 1: charred structural wreckage with warm smoldering orange-red ember glow
  - Variant 2: heavy tangled steel debris, upright amber mast, canted yellow bulkhead panel
"""

from __future__ import annotations

import math
import os
import random
import sys
from pathlib import Path

import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "destroyed")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def _add_rubble_variant(variant: int) -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    rng = random.Random(700 + variant * 131)

    m_char = iso.make_metal_material("m_char", (0.09, 0.08, 0.08), metallic=0.32, roughness=0.84, noise_scale=58.0, bump_strength=0.22, color_var=0.22)
    m_steel = iso.make_metal_material("m_steel", (0.34, 0.36, 0.39), metallic=0.58, roughness=0.56, noise_scale=52.0, bump_strength=0.16, color_var=0.16)
    m_amber = iso.make_metal_material("m_amber", (0.68, 0.36, 0.06), metallic=0.36, roughness=0.58, noise_scale=46.0, bump_strength=0.14)
    m_yellow = iso.make_metal_material("m_yellow", (0.74, 0.62, 0.08), metallic=0.28, roughness=0.52)
    m_rust = iso.make_metal_material("m_rust", (0.36, 0.14, 0.06), metallic=0.34, roughness=0.72)

    m_ember, _ = iso.make_emissive_material("m_ember", (1.0, 0.24, 0.02), strength=3.8 if variant == 1 else 0.0)
    m_warn, _ = iso.make_emissive_material("m_warn", (1.0, 0.16, 0.05), strength=2.4)

    # Broken cardinal tube stubs (matching OutpostHD destroyed base footprint)
    for k in range(4):
        ang = math.radians(k * 90.0)
        ca, sa = math.cos(ang), math.sin(ang)
        length = 0.14 + (0.06 if k % 2 == 0 else 0.0)
        iso.add_cube(
            f"Stub_{k}",
            scale=(length, 0.068, 0.042),
            location=(ca * 0.26, sa * 0.26, 0.021),
            rotation=(rng.uniform(-0.08, 0.08), rng.uniform(-0.10, 0.10), ang),
            mat=m_steel if k != 1 else m_char,
            bevel=0.004,
        )
    # Small red indicator light on intact SE stub (seen in original)
    bh.add_sphere("StubLed", 0.008, (0.31, -0.01, 0.036), m_warn, segments=8, rings=6)

    # Scattered foundation rubble slabs & scorched chunks
    for i in range(28):
        a = rng.uniform(0.0, 2.0 * math.pi)
        r = rng.uniform(0.03, 0.32)
        sz = (rng.uniform(0.045, 0.13), rng.uniform(0.035, 0.09), rng.uniform(0.020, 0.062))
        mat = rng.choice((m_char, m_char, m_steel, m_rust, m_amber))
        iso.add_cube(
            f"Chunk_{i}",
            scale=sz,
            location=(math.cos(a) * r, math.sin(a) * r, sz[2] * 0.44),
            rotation=(rng.uniform(-0.55, 0.55), rng.uniform(-0.55, 0.55), rng.uniform(0.0, 3.14)),
            mat=mat,
            bevel=0.004,
        )

    # Twisted girders & bent dome ribs
    for i in range(18):
        a1 = rng.uniform(0.0, 2.0 * math.pi)
        r1 = rng.uniform(0.04, 0.30)
        p0 = (math.cos(a1) * r1, math.sin(a1) * r1, rng.uniform(0.01, 0.05))
        p1 = (p0[0] + rng.uniform(-0.20, 0.20), p0[1] + rng.uniform(-0.20, 0.20), rng.uniform(0.06, 0.19))
        bh.add_rigid_pipe_segment(f"Girder_{i}", p0, p1, rng.uniform(0.0055, 0.010), rng.choice((m_steel, m_char, m_amber)), vertices=6)

    # Signature upright/tilted amber lattice mast
    mx, my = (-0.08, 0.14) if variant == 2 else ((0.14, 0.10) if variant == 0 else (0.12, -0.02))
    mh = 0.22 if variant == 2 else 0.17
    for k in range(4):
        ox = 0.016 if k in (0, 3) else -0.016
        oy = 0.016 if k in (0, 1) else -0.016
        bh.add_cyl(f"MastLeg_{k}", 0.004, mh, (mx + ox, my + oy, mh * 0.5), m_amber if variant != 1 else m_char, vertices=6)
    for zi in range(4):
        z0 = 0.02 + zi * (mh * 0.22)
        bh.add_rigid_pipe_segment(f"MastBarA_{zi}", (mx - 0.016, my - 0.016, z0), (mx + 0.016, my + 0.016, z0 + 0.03), 0.003, m_amber, vertices=5)

    # Variant-specific focal details matching data/structures/destroyed.png
    if variant == 0:
        # Twisted dome ribs arcing across center
        for k in range(3):
            a = k * 1.05 + 0.4
            bh.add_torus(f"BentRib_{k}", 0.14, 0.006, (rng.uniform(-0.04, 0.04), rng.uniform(-0.04, 0.04), 0.06), m_steel, major_seg=20, minor_seg=6, rotation=(0.95, 0.35, a))
    elif variant == 1:
        # Smoldering glowing ember core inside collapsed red-black wreckage
        bh.add_sphere("EmberCore", 0.055, (-0.07, -0.06, 0.032), m_ember, scale=(1.3, 1.0, 0.55), segments=10, rings=8)
        iso.add_cube("EmberPanel", scale=(0.065, 0.018, 0.068), location=(-0.10, -0.08, 0.042), rotation=(0.25, -0.18, 0.8), mat=m_rust, bevel=0.003)
        lt_d = bpy.data.lights.new("EmberLight", type="POINT")
        lt_d.color = (1.0, 0.28, 0.04)
        lt_d.energy = 0.55
        lt_d.shadow_soft_size = 0.04
        lt_o = bpy.data.objects.new("EmberLight", lt_d)
        lt_o.location = (-0.07, -0.06, 0.075)
        iso.link_obj(lt_o)
    else:
        # Canted yellow bulkhead panel on left edge (matches frame 2 in destroyed.png)
        iso.add_cube("YellowBulkhead", scale=(0.085, 0.016, 0.078), location=(-0.22, -0.02, 0.046), rotation=(0.22, -0.15, 0.65), mat=m_yellow, bevel=0.003)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out = OUT_DIR / f"frame_{variant:03d}.png"
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)


def build_destroyed() -> None:
    for v in range(3):
        _add_rubble_variant(v)
    print(f"Rendered 3 destroyed variants -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_destroyed()
