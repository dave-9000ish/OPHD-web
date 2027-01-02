#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD Recycling Facility.

Matched faithfully to assets/ui/guide_structures/recycling.png:
  - 4 ground-clipped flush colony tube arms with bolted dark junction collars & concrete pads
  - Central golden-ochre hemispherical shredder dome framed by 8 curved bmesh meridian ribs
    (add_curved_meridian_rib), riveted cream-gold equatorial band, recessed pure-crimson furnace
    portholes behind vertical mullions + subtle warm lower Cycles glow, bolted apex manifold cap
  - 4 conical fluted cyclone separator hoppers with alternating orange/cream tapered ribs,
    bolted base flanges, top cyclone caps, and curved overhead steel transfer ducts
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
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "recycling")))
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
    iso.set_input(bsdf, ("Emission Color",), (0.84, 0.88, 0.90, 1.0))
    iso.set_input(bsdf, ("Emission Strength",), 0.35)
    mix.inputs["Fac"].default_value = 0.22
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat, mix


def build_recycling() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_orange = iso.make_metal_material("m_orange", (0.84, 0.36, 0.018), metallic=0.26, roughness=0.38, noise_scale=44.0, bump_strength=0.10, color_var=0.14, ao_factor=0.86, dust_factor=0.10)
    m_cream = iso.make_metal_material("m_cream", (0.88, 0.76, 0.46), metallic=0.14, roughness=0.44, noise_scale=48.0, bump_strength=0.08, color_var=0.10, dust_factor=0.05)
    m_dark = iso.make_metal_material("m_dark", (0.045, 0.048, 0.050), metallic=0.52, roughness=0.52, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.16)
    m_steel = iso.make_metal_material("m_steel", (0.28, 0.30, 0.32), metallic=0.56, roughness=0.38, noise_scale=50.0, bump_strength=0.09, color_var=0.10, dust_factor=0.10)
    m_concrete = iso.make_metal_material("m_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_tube_steel = iso.make_metal_material("m_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28)
    m_tube_dark = iso.make_metal_material("m_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30)

    m_win = bh.make_emissive("m_win", (1.0, 0.80, 0.20), strength=1.35)
    # Deep molten crimson portholes (G <= 0.015), split into 2 alternating digester groups
    m_red_a, red_a_bsdf = iso.make_emissive_material("m_red_port_a", (1.0, 0.015, 0.002), strength=2.0)
    m_red_b, red_b_bsdf = iso.make_emissive_material("m_red_port_b", (1.0, 0.015, 0.002), strength=2.0)

    # 1. Ground-clipped flush colony tube arms with dark armored junction collars
    for d_name, dx, dy, ang in (("E", 1, 0, 0.0), ("N", 0, 1, math.pi * 0.5), ("W", -1, 0, math.pi), ("S", 0, -1, math.pi * 1.5)):
        bh.add_flush_colony_tube_arm(
            f"RecArm_{d_name}", d_name, start_r=0.185, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )
        hood = bh.add_cyl(
            f"RecCollar_{d_name}", iso.TUBE_RADIUS + 0.018, 0.052,
            (dx * 0.225, dy * 0.225, iso.TUBE_CENTER_Z + 0.012),
            m_dark, rotation=(0.0, math.pi * 0.5, ang), vertices=22,
        )
        iso._clip_mesh_above_ground(hood, 0.0)

    # 2. Central golden-ochre dome + 8 curved bmesh meridian ribs + cream band + crimson portholes
    bh.add_cyl("CoreFoot", 0.236, 0.014, (0.0, 0.0, 0.007), m_concrete, vertices=32)
    bh.add_cyl("CoreBase", 0.218, 0.092, (0.0, 0.0, 0.048), m_orange, vertices=32)
    bh.add_sphere("CoreDome", 0.216, (0.0, 0.0, 0.088), m_orange, scale=(1.0, 1.0, 0.94), segments=36, rings=18)
    bh.add_torus("CoreCreamBand", 0.212, 0.012, (0.0, 0.0, 0.136), m_cream, major_seg=36, minor_seg=8)
    for bi in range(16):
        ba = 2.0 * math.pi * bi / 16.0
        bh.add_cyl(f"BandRivet_{bi}", 0.0045, 0.008, (math.cos(ba) * 0.224, math.sin(ba) * 0.224, 0.136), m_dark, rotation=(0.0, math.pi * 0.5, ba), vertices=6)

    for k in range(8):
        theta = math.radians(k * 45.0 + 22.5)
        bh.add_curved_meridian_rib(
            f"DomeRib_{k}", 0.0, 0.0, 0.216, 0.088, 0.94,
            theta=theta, phi_start=0.20, phi_end=1.28,
            width=0.024, thick=0.012, mat=m_dark, steps=10,
        )

    for k in range(12):
        ang = math.radians(k * 30.0 + 15.0)
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"Port_{k}", scale=(0.018, 0.030, 0.038), location=(ca * 0.214, sa * 0.214, 0.100), rotation=(0.0, 0.0, ang), mat=m_red_a if (k // 2) % 2 == 0 else m_red_b, bevel=0.002)
        iso.add_cube(f"PortBar_{k}", scale=(0.022, 0.006, 0.042), location=(ca * 0.218, sa * 0.218, 0.100), rotation=(0.0, 0.0, ang), mat=m_dark, bevel=0.0005)
    core_lt_d = bpy.data.lights.new("RecycleRedSpill", type="POINT")
    core_lt_d.color = (1.0, 0.08, 0.01)
    core_lt_d.energy = 0.18
    core_lt_d.shadow_soft_size = 0.06
    core_lt = bpy.data.objects.new("RecycleRedSpill", core_lt_d)
    core_lt.location = (0.16, -0.19, 0.100)
    iso.link_obj(core_lt)

    bh.add_bolted_flange("ApexBase", 0.060, 0.042, (0.0, 0.0, 0.286), m_orange, m_dark, bolts=8)
    bh.add_bolted_flange("ApexCap", 0.046, 0.028, (0.0, 0.0, 0.316), m_dark, m_steel, bolts=6)

    # 3. Four fluted cyclone separator hoppers with bolted flanges, caps & curved transfer ducts
    for k in range(4):
        ang = math.radians(k * 90.0 + 45.0)
        ca, sa = math.cos(ang), math.sin(ang)
        hx, hy = ca * 0.325, sa * 0.325
        bh.add_cyl(f"HopPad_{k}", 0.128, 0.010, (hx, hy, 0.005), m_concrete, vertices=20)
        bh.add_bolted_flange(f"HopFoot_{k}", 0.118, 0.016, (hx, hy, 0.014), m_dark, m_steel, bolts=8)
        bh.add_cone(f"HopCone_{k}", 0.116, 0.056, 0.188, (hx, hy, 0.106), m_orange, vertices=20)
        for ri in range(6):
            ra = math.radians(ri * 60.0)
            bh.add_rigid_pipe_segment(
                f"HopRib_{k}_{ri}",
                (hx + math.cos(ra) * 0.114, hy + math.sin(ra) * 0.114, 0.020),
                (hx + math.cos(ra) * 0.056, hy + math.sin(ra) * 0.056, 0.194),
                0.0115, m_cream, vertices=6,
            )
        bh.add_bolted_flange(f"HopCap_{k}", 0.062, 0.024, (hx, hy, 0.206), m_orange, m_dark, bolts=6)
        bh.add_cyl(f"HopHub_{k}", 0.028, 0.024, (hx, hy, 0.226), m_dark, vertices=14)
        iso.add_tube_curve(f"HopPipe_{k}", [(ca * 0.044, sa * 0.044, 0.304), (ca * 0.195, sa * 0.195, 0.296), (hx, hy, 0.232)], 0.0165, m_steel, resolution=6)
        bh.add_cyl(f"DuctFl_{k}", 0.022, 0.012, (ca * 0.195, sa * 0.195, 0.296), m_dark, rotation=(0.0, math.pi * 0.5, ang), vertices=12)

    # Subtle pale translucent steam wisps venting from central dome top vent
    puffs = []
    for pi in range(3):
        pm, pmix = make_steam_material(f"mat_rec_steam_{pi}")
        pf = bh.add_sphere(f"RecWisp_{pi}", 0.022, (0.0, 0.0, 0.345), pm, segments=10, rings=8)
        pf.visible_shadow = False
        puffs.append((pf, pmix, pi / 3.0))

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        wa = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        wb = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(red_a_bsdf, ("Emission Strength",), 1.2 + 1.5 * wa)
        iso.set_input(red_b_bsdf, ("Emission Strength",), 1.2 + 1.5 * wb)
        core_lt_d.energy = 0.12 + 0.12 * wa
        for pf, pmix, phase in puffs:
            ph = (t + phase) % 1.0
            sc = 0.65 + 0.90 * ph
            fade = math.sin(math.pi * ph)
            pf.location = (0.018 * ph, 0.012 * ph, 0.335 + 0.092 * ph)
            pf.scale = (sc, sc, sc * 0.72)
            pmix.inputs["Fac"].default_value = 0.26 * fade
        out = OUT_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {OUT_DIR}", flush=True)


if __name__ == "__main__":
    build_recycling()
