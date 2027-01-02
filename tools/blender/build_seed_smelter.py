#!/usr/bin/env python3
"""Hero-tier 256x256 HD animated Blender 4.0 builder for OutpostHD SEED Smelter (6f loop).

Matched faithfully to assets/ui/guide_structures/seed_smelter.png & hero Smelter quality:
  - Uses bh.add_hero_seed_legs() with pixel-flush colony tube arms, concrete footing pads,
    bolted gussets, and sharp longitudinal corrugated ribs
  - Elevated octagonal orange-trimmed service deck with bolted perimeter guard rail
  - Sloped olive-charcoal bunker with matte carbon soot hood, pouring sill/grate bars,
    2-tier 9-chunk ember slag bed, real red Cycles point light, roof hatch collar, ladder
  - Side dark bays with glowing crimson louvered vents & counter-pulsing cobalt intakes
  - Pressurized blue-grey vertical chem tank with bolted bands + rigid 90-deg flanged duct
  - Twin-banded stepped smokestack with bolted base flange, cooling ribs & 4 staggered smoke puffs
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "seed_smelter")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def build_seed_smelter() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_body = iso.make_metal_material("m_body", (0.145, 0.140, 0.104), metallic=0.38, roughness=0.58, noise_scale=44.0, bump_strength=0.11, color_var=0.15, ao_factor=0.88, dust_factor=0.18)
    m_dark = iso.make_metal_material("m_dark", (0.036, 0.038, 0.036), metallic=0.56, roughness=0.52, noise_scale=52.0, bump_strength=0.14, color_var=0.12, dust_factor=0.16)
    m_soot = iso.make_metal_material("m_soot", (0.016, 0.015, 0.014), metallic=0.05, roughness=0.92, noise_scale=58.0, bump_strength=0.18, color_var=0.12, dust_factor=0.04)
    m_bore = iso.make_metal_material("m_bore", (0.005, 0.005, 0.005), metallic=0.05, roughness=0.95, color_var=0.02, dust_factor=0.0)
    m_rib = iso.make_metal_material("m_rib", (0.30, 0.31, 0.30), metallic=0.56, roughness=0.40, noise_scale=52.0, bump_strength=0.09, color_var=0.10, dust_factor=0.08)
    m_steel = iso.make_metal_material("m_steel", (0.20, 0.21, 0.20), metallic=0.54, roughness=0.46, noise_scale=54.0, bump_strength=0.10, color_var=0.10, dust_factor=0.08)
    m_pipe_steel = iso.make_metal_material("m_pipe_steel", (0.52, 0.54, 0.54), metallic=0.62, roughness=0.28, noise_scale=54.0, bump_strength=0.05, color_var=0.08, dust_factor=0.05)
    m_apron = iso.make_metal_material("m_apron", (0.18, 0.20, 0.15), metallic=0.04, roughness=0.84, noise_scale=46.0, bump_strength=0.18, color_var=0.14, dust_factor=0.26)
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)
    m_tube_win = bh.make_emissive("m_tube_win", (1.0, 0.72, 0.14), strength=1.25)

    m_orange = iso.make_metal_material("m_orange", (0.76, 0.30, 0.022), metallic=0.26, roughness=0.40, color_var=0.08, dust_factor=0.06)
    m_yellow = iso.make_metal_material("m_yellow", (0.84, 0.64, 0.032), metallic=0.20, roughness=0.42, color_var=0.08, dust_factor=0.05)
    m_tank = iso.make_metal_material("m_tank", (0.36, 0.43, 0.52), metallic=0.28, roughness=0.32, noise_scale=52.0, bump_strength=0.04, color_var=0.09, dust_factor=0.05)
    m_tank_skirt = iso.make_metal_material("m_tank_skirt", (0.12, 0.15, 0.10), metallic=0.32, roughness=0.54, dust_factor=0.12)

    m_chamber = iso.make_metal_material("m_chamber", (0.20, 0.006, 0.002), metallic=0.12, roughness=0.76, color_var=0.10, dust_factor=0.0)
    ch_bsdf = next((n for n in m_chamber.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if ch_bsdf is not None:
        iso.set_input(ch_bsdf, ("Emission Color", "Emission"), (0.55, 0.006, 0.001, 1.0))
        iso.set_input(ch_bsdf, ("Emission Strength",), 0.30)

    m_red_0, red_bsdf_0 = iso.make_emissive_material("m_red_0", (1.0, 0.012, 0.002), strength=1.6)
    m_red_1, red_bsdf_1 = iso.make_emissive_material("m_red_1", (1.0, 0.012, 0.002), strength=1.6)
    m_mouth_back, mouth_back_bsdf = iso.make_emissive_material("m_mouth_back", (0.90, 0.010, 0.001), strength=1.25)
    m_ember, ember_bsdf = iso.make_emissive_material("m_ember", (1.0, 0.14, 0.006), strength=2.1)
    m_blue_0, blue_bsdf_0 = iso.make_emissive_material("m_blue_0", (0.04, 0.36, 1.0), strength=1.45)
    m_blue_1, blue_bsdf_1 = iso.make_emissive_material("m_blue_1", (0.04, 0.36, 1.0), strength=1.45)

    # 1. Hero SEED foundation legs with pixel-flush ground-clipped colony tube arms
    bh.add_hero_seed_legs(m_tube_steel, m_tube_dark, m_rib, m_tube_win, m_trim=m_body, m_apron=m_apron)

    # 2. Octagonal burnt-orange collar deck + bolted perimeter safety rail
    bh.add_cyl("OrangeCollar", 0.290, 0.044, (0.0, 0.0, 0.222), m_orange, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    bh.add_cyl("OrangeCollarTrim", 0.270, 0.012, (0.0, 0.0, 0.245), m_dark, vertices=8, rotation=(0.0, 0.0, math.pi / 8.0))
    for k in range(8):
        a = math.radians(k * 45.0 + 22.5)
        bh.add_cyl(f"DeckPost_{k}", 0.0032, 0.026, (math.cos(a) * 0.268, math.sin(a) * 0.268, 0.258), m_dark, vertices=6)

    # 3. Steep trapezoidal olive-charcoal furnace bunker + roof hatch collar + ladder
    bx, by, bot_x, bot_y, top_x, top_y, b_h, z_base = 0.02, 0.02, 0.33, 0.30, 0.23, 0.21, 0.195, 0.238
    bh.add_trapezoid_bunker("SeedBunker", bot_x=bot_x, bot_y=bot_y, top_x=top_x, top_y=top_y, height=b_h, location=(bx, by, z_base), mat=m_body, bevel=0.010)
    bh.add_bolted_flange("RoofPitRing", 0.060, 0.016, (bx, by, z_base + b_h + 0.004), m_steel, m_dark, bolts=8)
    bh.add_cyl("RoofPitBore", 0.044, 0.018, (bx, by, z_base + b_h + 0.004), m_bore, vertices=20)
    bh.add_ladder("SeedLadder", (bx + 0.155, by + 0.115, z_base + 0.010), (bx + 0.115, by + 0.095, z_base + b_h + 0.004), (0.0, 1.0, 0.0), width=0.026, rungs=7, mat=m_steel, rail_r=0.0028, rung_r=0.0020)

    # 4. SW sloped face (-Y): 2 chunky angled dark-grey furnace vent pods with louvers
    slope_rx = math.atan2((bot_y - top_y) * 0.5, b_h)
    y_sw = by - (bot_y * 0.5 - ((bot_y - top_y) * 0.5) * 0.45) - 0.020
    for k, vx_off in enumerate((-0.072, 0.058)):
        pod = iso.add_cube(f"VentPod_{k}", scale=(0.070, 0.056, 0.152), location=(bx + vx_off, y_sw, z_base + 0.092), rotation=(-slope_rx, 0.0, 0.0), mat=m_dark, bevel=0.008)
        rm = m_red_0 if k == 0 else m_red_1
        bm = m_blue_0 if k == 0 else m_blue_1
        ug = iso.add_cube(f"PodRed_{k}", scale=(0.042, 0.016, 0.072), location=(0.0, -0.025, 0.022), mat=rm, bevel=0.002)
        ug.parent = pod
        for li, lz in enumerate((-0.006, 0.016, 0.038)):
            lv = iso.add_cube(f"PodLv_{k}_{li}", scale=(0.044, 0.016, 0.006), location=(0.0, -0.029, lz), mat=m_dark, bevel=0.001)
            lv.parent = pod
        bg = bh.add_cyl(f"PodBlue_{k}", 0.019, 0.014, (0.0, -0.025, -0.042), bm, rotation=(math.pi * 0.5, 0.0, 0.0), vertices=14)
        bg.parent = pod

    # 5. Hero 3D hollow bolted molten-red furnace mouth + soot hood + 2-tier 9-chunk ember slag bed
    slope_ry = math.atan2((bot_x - top_x) * 0.5, b_h)
    mz = z_base + 0.086
    mx = bx + (bot_x * 0.5) - ((bot_x - top_x) * 0.5) * (0.086 / b_h)
    mp = bpy.data.objects.new("SeedMouthPivot", None)
    mp.location = (mx + 0.004, by, mz)
    mp.rotation_euler = (0.0, -slope_ry, 0.0)
    iso.link_obj(mp)

    fw, fh, bt, fd = 0.146, 0.128, 0.020, 0.026
    for bn, sc, loc in (
        ("SFlTop", (fd, fw, bt), (fd * 0.45, 0.0, fh * 0.5 - bt * 0.5)),
        ("SFlBot", (fd, fw, bt), (fd * 0.45, 0.0, -fh * 0.5 + bt * 0.5)),
        ("SFlL", (fd, bt, fh - bt * 2.0), (fd * 0.45, -fw * 0.5 + bt * 0.5, 0.0)),
        ("SFlR", (fd, bt, fh - bt * 2.0), (fd * 0.45, fw * 0.5 - bt * 0.5, 0.0)),
    ):
        fb = iso.add_cube(bn, scale=sc, location=loc, mat=m_steel, bevel=0.003)
        fb.parent = mp
    for bi, (by_p, bz_p) in enumerate((
        (-0.045, 0.053), (-0.015, 0.053), (0.015, 0.053), (0.045, 0.053),
        (-0.045, -0.053), (0.045, -0.053),
        (-0.062, -0.020), (-0.062, 0.020), (0.062, -0.020), (0.062, 0.020),
    )):
        bt_o = bh.add_cyl(f"SBolt_{bi}", 0.0055, 0.012, (fd * 0.94, by_p, bz_p), m_dark, rotation=(0.0, math.pi * 0.5, 0.0), vertices=6)
        bt_o.parent = mp
    hood = iso.add_cube("SMouthHood", scale=(0.038, fw + 0.010, 0.012), location=(fd * 0.62, 0.0, fh * 0.5 + 0.004), mat=m_soot, bevel=0.002)
    hood.parent = mp

    in_w, in_h, cd = fw - bt * 2.0, fh - bt * 2.0, 0.064
    for cn, sc, loc in (
        ("SChBk", (0.012, in_w + 0.01, in_h + 0.01), (-cd * 0.45, 0.0, 0.0)),
        ("SChL", (cd, 0.012, in_h + 0.01), (-0.004, -in_w * 0.5, 0.0)),
        ("SChR", (cd, 0.012, in_h + 0.01), (-0.004, in_w * 0.5, 0.0)),
        ("SChT", (cd, in_w + 0.01, 0.012), (-0.004, 0.0, in_h * 0.5)),
        ("SChF", (cd, in_w + 0.01, 0.012), (-0.004, 0.0, -in_h * 0.5)),
    ):
        cw = iso.add_cube(cn, scale=sc, location=loc, mat=m_chamber, bevel=0.001)
        cw.parent = mp
    bg_m = iso.add_cube("SMouthBack", scale=(0.010, in_w * 0.92, in_h * 0.86), location=(-0.024, 0.0, -0.002), mat=m_mouth_back, bevel=0.001)
    bg_m.parent = mp
    fp_m = iso.add_cube("SEmberPool", scale=(0.044, in_w * 0.92, 0.012), location=(0.002, 0.0, -in_h * 0.40), mat=m_ember, bevel=0.002)
    fp_m.parent = mp
    for ei, (ex, ey, er, ez_off) in enumerate((
        (-0.004, -0.030, 0.011, 0.0), (0.008, -0.010, 0.013, 0.002), (-0.001, 0.012, 0.011, 0.001),
        (0.010, 0.030, 0.012, 0.002), (0.014, -0.020, 0.009, 0.0), (0.003, 0.002, 0.014, 0.003),
        (-0.006, 0.022, 0.009, 0.011), (0.005, -0.018, 0.008, 0.012), (0.002, 0.008, 0.010, 0.013),
    )):
        em = bh.add_sphere(f"SEmber_{ei}", er, (ex, ey, -in_h * 0.30 + ez_off), m_ember if ei % 2 == 0 else m_mouth_back, scale=(1.1, 1.0, 0.65), segments=8, rings=6)
        em.parent = mp
    for gi in range(5):
        gy = -0.044 + gi * 0.022
        gr = iso.add_cube(f"SlagBar_{gi}", scale=(0.048, 0.008, 0.012), location=(0.028, gy, -0.068), rotation=(0.0, 0.55, 0.0), mat=m_rib, bevel=0.001)
        gr.parent = mp

    mouth_light_data = bpy.data.lights.new("SeedFurnaceLight", type="POINT")
    mouth_light_data.color = (1.0, 0.024, 0.002)
    mouth_light_data.energy = 0.52
    mouth_light_data.shadow_soft_size = 0.022
    ml = bpy.data.objects.new("SeedFurnaceLight", mouth_light_data)
    ml.location = (mx + 0.024, by, mz - 0.014)
    iso.link_obj(ml)

    # 6. Back-left pressurized vertical blue-grey chem tank + bolted collar + rigid 90-deg duct
    tx, ty = -0.172, -0.040
    bh.add_cyl("TankSkirt", 0.088, 0.112, (tx, ty, z_base + 0.046), m_tank_skirt, vertices=22)
    bh.add_cyl("TankBody", 0.086, 0.116, (tx, ty, z_base + 0.145), m_tank, vertices=24)
    bh.add_sphere("TankDome", 0.086, (tx, ty, z_base + 0.203), m_tank, scale=(1.0, 1.0, 0.42), segments=24, rings=10)
    bh.add_bolted_flange("TankRing", 0.090, 0.012, (tx, ty, z_base + 0.102), m_dark, m_rib, bolts=8)
    pa, pb = (tx, ty, z_base + 0.236), (tx, ty, z_base + 0.292)
    pc, pd = (bx - 0.055, by - 0.010, z_base + 0.292), (bx - 0.055, by - 0.010, z_base + b_h - 0.002)
    bh.add_rigid_pipe_segment("SDuctR", pa, pb, 0.012, m_pipe_steel, vertices=12)
    bh.add_rigid_pipe_segment("SDuctH", pb, pc, 0.012, m_pipe_steel, vertices=12)
    bh.add_rigid_pipe_segment("SDuctD", pc, pd, 0.012, m_pipe_steel, vertices=12)
    bh.add_sphere("SElbow1", 0.0145, pb, m_pipe_steel, segments=10, rings=8)
    bh.add_sphere("SElbow2", 0.0145, pc, m_pipe_steel, segments=10, rings=8)
    bh.add_bolted_flange("SDuctRoofCollar", 0.022, 0.012, (pd[0], pd[1], z_base + b_h + 0.004), m_steel, m_dark, bolts=6)

    # 7. Back-right stepped smokestack: bolted flange, cooling ribs, yellow bands & 4 smoke puffs
    sx, sy = 0.058, 0.168
    bh.add_bolted_flange("SStackFlange", 0.048, 0.014, (sx, sy, z_base + 0.112), m_steel, m_dark, bolts=8)
    bh.add_cyl("SStackBase", 0.040, 0.076, (sx, sy, z_base + 0.145), m_dark, vertices=22)
    for ri in range(4):
        ra = math.pi * 0.5 * ri + math.pi * 0.25
        iso.add_cube(f"SStackRib_{ri}", scale=(0.006, 0.006, 0.048), location=(sx + math.cos(ra) * 0.040, sy + math.sin(ra) * 0.040, z_base + 0.150), rotation=(0.0, 0.0, ra), mat=m_steel, bevel=0.001)
    bh.add_cyl("SStackY1", 0.0416, 0.026, (sx, sy, z_base + 0.158), m_yellow, vertices=22)
    bh.add_cone("SStackNeck", 0.040, 0.024, 0.050, (sx, sy, z_base + 0.205), m_dark, vertices=22)
    bh.add_cyl("SStackExp", 0.029, 0.010, (sx, sy, z_base + 0.236), m_steel, vertices=20)
    bh.add_cyl("SStackTop", 0.024, 0.122, (sx, sy, z_base + 0.290), m_soot, vertices=22)
    bh.add_cyl("SStackY2", 0.0254, 0.026, (sx, sy, z_base + 0.326), m_yellow, vertices=22)
    bh.add_cyl("SStackBore", 0.015, 0.012, (sx, sy, z_base + 0.348), m_bore, vertices=16)

    smoke_items = []
    for pi in range(4):
        smat, smix = bh.make_smoke_material(f"m_ssmoke_{pi}", (0.14, 0.13, 0.12), alpha=0.0)
        pobj = bh.add_sphere(f"SSmoke_{pi}", 0.018, (sx, sy, z_base + 0.340), smat, segments=10, rings=8)
        smoke_items.append((pobj, smix, pi))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(t * math.pi * 2.0 + 0.8)
        wb = 0.5 + 0.5 * math.sin(t * math.pi * 2.0 + math.pi * 0.6 + 0.8)
        iso.set_input(red_bsdf_0, ("Emission Strength",), 0.32 + 1.63 * wa)
        iso.set_input(red_bsdf_1, ("Emission Strength",), 0.32 + 1.63 * wb)
        iso.set_input(blue_bsdf_0, ("Emission Strength",), 0.45 + 1.45 * wb)
        iso.set_input(blue_bsdf_1, ("Emission Strength",), 0.45 + 1.45 * wa)
        iso.set_input(mouth_back_bsdf, ("Emission Strength",), 0.38 + 1.25 * wa)
        iso.set_input(ember_bsdf, ("Emission Strength",), 0.85 + 1.65 * wa)
        mouth_light_data.energy = 0.14 + 0.60 * wa
        for pobj, smix, pi in smoke_items:
            ph = (t + pi / 4.0) % 1.0
            # Keep smoke cleanly inside top edge (z <= ~0.68) so border_a == 0
            pobj.location = (sx + ph * 0.022, sy + ph * 0.012, z_base + 0.345 + ph * 0.088)
            sc = 0.68 + ph * 0.80
            pobj.scale = (sc, sc, sc * 0.70)
            smix.inputs["Fac"].default_value = 0.38 * math.sin(ph * math.pi)
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_seed_smelter()
