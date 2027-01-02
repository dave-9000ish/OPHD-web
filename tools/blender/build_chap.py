#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD CHAP Facility (chap).

Matched faithfully to assets/ui/guide_structures/chap.png:
  - Crisp cool-silver/light-slate stepped architectural terraces with electric cyan-blue
    recessed horizontal light trim under the eaves + subtle real blue Cycles spill lights
  - Tall central ribbed triple-hooded atrium tower with 2 glowing cyan-white arched entry visors
  - Front terraced entrance steps with subtle blue riser strip & steel handrails
  - Twin vertical olive-slate radiator fin banks with tie bars & roof bolt caps
  - Emerald-green (W) and copper-orange (E) external scrubber pipe loops with bolted flanges
  - Ground-clipped flush colony tube arms matching build_tubes_hd.py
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "chap")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "chap.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44
NUM_FRAMES = 6
SINGLE_FRAME = os.environ.get("OPHD_SINGLE_FRAME", "0") == "1"


def make_vapor_material(name: str, rgb: tuple[float, float, float], alpha: float = 0.22, emit: float = 0.45) -> tuple[bpy.types.Material, bpy.types.Node, bpy.types.Node]:
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    mix = nt.nodes.new("ShaderNodeMixShader")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    iso.set_input(bsdf, ("Base Color",), (*rgb, 1.0))
    iso.set_input(bsdf, ("Roughness",), 0.9)
    iso.set_input(bsdf, ("Emission Color",), (*rgb, 1.0))
    iso.set_input(bsdf, ("Emission Strength",), emit)
    mix.inputs["Fac"].default_value = alpha
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat, mix, bsdf


def build_chap() -> dict:
    m_hull = iso.make_metal_material(
        "mat_chap_hull", (0.34, 0.42, 0.52), metallic=0.50, roughness=0.42,
        noise_scale=46.0, bump_strength=0.11, color_var=0.14, ao_factor=0.86, dust_factor=0.12,
    )
    m_silver = iso.make_metal_material(
        "mat_chap_silver", (0.50, 0.56, 0.64), metallic=0.56, roughness=0.36,
        noise_scale=52.0, bump_strength=0.08, color_var=0.10, ao_factor=0.84, dust_factor=0.06,
    )
    m_dark = iso.make_metal_material(
        "mat_chap_dark", (0.055, 0.068, 0.088), metallic=0.52, roughness=0.54,
        noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18,
    )
    m_concrete = iso.make_metal_material(
        "mat_chap_conc", (0.21, 0.22, 0.18), metallic=0.04, roughness=0.84,
        noise_scale=54.0, bump_strength=0.18, color_var=0.16, ao_factor=0.82, dust_factor=0.26,
    )
    m_olive = iso.make_metal_material(
        "mat_chap_olive", (0.26, 0.30, 0.18), metallic=0.38, roughness=0.48,
        noise_scale=48.0, bump_strength=0.12, color_var=0.15, ao_factor=0.84, dust_factor=0.14,
    )
    m_green = iso.make_metal_material(
        "mat_pipe_green", (0.05, 0.42, 0.11), metallic=0.36, roughness=0.36,
        noise_scale=42.0, bump_strength=0.08, color_var=0.12, dust_factor=0.08,
    )
    m_orange = iso.make_metal_material(
        "mat_pipe_orange", (0.72, 0.30, 0.05), metallic=0.44, roughness=0.38,
        noise_scale=42.0, bump_strength=0.08, color_var=0.12, dust_factor=0.08,
    )
    m_tube_steel = iso.make_metal_material(
        "mat_tube_steel", (0.18, 0.22, 0.26), metallic=0.52, roughness=0.48, noise_scale=46.0, bump_strength=0.14, dust_factor=0.28
    )
    m_tube_dark = iso.make_metal_material(
        "mat_tube_dark", (0.045, 0.052, 0.064), metallic=0.48, roughness=0.58, noise_scale=48.0, bump_strength=0.16, dust_factor=0.30
    )
    m_blue, blue_bsdf = iso.make_emissive_material("mat_chap_blue", (0.18, 0.68, 1.0), strength=2.6)
    m_visor, visor_bsdf = iso.make_emissive_material("mat_chap_visor", (0.62, 0.90, 1.0), strength=3.0)
    m_win = bh.make_emissive("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.35)
    m_dot_cyan_a, dot_a_bsdf = iso.make_emissive_material("mat_dot_cyan_a", (0.10, 0.62, 1.0), strength=1.5)
    m_dot_cyan_b, dot_b_bsdf = iso.make_emissive_material("mat_dot_cyan_b", (0.18, 0.80, 1.0), strength=1.5)

    # 1. Ground-clipped flush colony tube arms matched to build_tubes_hd.py
    for d_name in ("E", "N", "W", "S"):
        bh.add_flush_colony_tube_arm(
            f"ChapArm_{d_name}", d_name, start_r=0.225, end_r=0.495,
            m_steel=m_tube_steel, m_dark=m_tube_dark, m_win=m_win,
            m_apron=m_concrete, m_dot=(m_dot_cyan_a if d_name == "S" else None),
            add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.105,
        )
    # Diagnostic LED dots along side apron corners (alternating phase groups)
    for di in range(4):
        da = math.radians(-22.5 - di * 15.0)
        iso.add_cube(
            f"ChapDiagLed_{di}",
            scale=(0.012, 0.020, 0.010),
            location=(math.cos(da) * 0.304, math.sin(da) * 0.304, 0.072),
            rotation=(0.0, 0.0, da),
            mat=m_dot_cyan_a if di % 2 == 0 else m_dot_cyan_b,
            bevel=0.001,
        )

    south_ang = math.radians(-45.0)
    cs, ss = math.cos(south_ang), math.sin(south_ang)
    tx, ty = -ss, cs

    # 2. Stepped cool-silver & slate architectural terraces
    bh.add_cyl("BaseFoot", 0.340, 0.016, (0.0, 0.0, 0.008), m_concrete, rotation=(0.0, 0.0, math.radians(22.5)), vertices=8)
    bh.add_cyl("BasePlinth", 0.320, 0.066, (0.0, 0.0, 0.036), m_dark, rotation=(0.0, 0.0, math.radians(22.5)), vertices=8)
    bh.add_cyl("BaseHull", 0.304, 0.044, (0.0, 0.0, 0.086), m_hull, rotation=(0.0, 0.0, math.radians(22.5)), vertices=8)
    bh.add_cyl("UpperApron", 0.296, 0.022, (0.0, 0.0, 0.126), m_silver, rotation=(0.0, 0.0, math.radians(22.5)), vertices=8)
    # Corner perimeter armor rivets around the silver apron
    for ri in range(8):
        ra = math.radians(ri * 45.0 + 22.5)
        bh.add_cyl(f"ApronBolt_{ri}", 0.0055, 0.010, (math.cos(ra) * 0.278, math.sin(ra) * 0.278, 0.139), m_dark, vertices=6)

    # 3. Terraced front entrance steps with subtle blue riser strip & steel side rails
    for step in range(5):
        d = 0.285 + step * 0.030
        z = 0.084 - step * 0.017
        iso.add_cube(f"FrontStepDark_{step}", scale=(0.032, 0.305, 0.015), location=(cs * d, ss * d, z - 0.005), rotation=(0.0, 0.0, south_ang), mat=m_dark, bevel=0.001)
        iso.add_cube(f"FrontStepSlat_{step}", scale=(0.026, 0.298, 0.009), location=(cs * (d + 0.004), ss * (d + 0.004), z + 0.004), rotation=(0.0, 0.0, south_ang), mat=m_silver if step % 2 == 0 else m_olive, bevel=0.001)
    for side in (-1.0, 1.0):
        bh.add_rigid_pipe_segment(
            f"StairRail_{int(side)}",
            (cs * 0.280 + tx * side * 0.152, ss * 0.280 + ty * side * 0.152, 0.118),
            (cs * 0.415 + tx * side * 0.152, ss * 0.415 + ty * side * 0.152, 0.042),
            0.004, m_silver, vertices=6,
        )

    # Electric cyan-blue recessed horizontal light trim under front & shoulder eaves
    iso.add_cube("FrontBlueTrim", scale=(0.024, 0.304, 0.015), location=(cs * 0.298, ss * 0.298, 0.106), rotation=(0.0, 0.0, south_ang), mat=m_blue, bevel=0.001)
    iso.add_cube("FrontApronCap", scale=(0.056, 0.314, 0.016), location=(cs * 0.284, ss * 0.284, 0.126), rotation=(0.0, 0.0, south_ang), mat=m_silver, bevel=0.002)
    for side_ang in (-6.0, -84.0):
        rad = math.radians(side_ang)
        iso.add_cube(f"ShoulderTrim_{int(abs(side_ang))}", scale=(0.022, 0.144, 0.015), location=(math.cos(rad) * 0.308, math.sin(rad) * 0.308, 0.114), rotation=(0.0, 0.0, rad), mat=m_blue, bevel=0.001)
        iso.add_cube(f"ShoulderCap_{int(abs(side_ang))}", scale=(0.042, 0.152, 0.015), location=(math.cos(rad) * 0.298, math.sin(rad) * 0.298, 0.130), rotation=(0.0, 0.0, rad), mat=m_silver, bevel=0.002)

    # Subtle blue Cycles spill light tucked under the front eave (lights stairs, not tubes)
    bl_d = bpy.data.lights.new("ChapBlueSpill", type="POINT")
    bl_d.color = (0.16, 0.64, 1.0)
    bl_d.energy = 0.18
    bl_d.shadow_soft_size = 0.04
    bl = bpy.data.objects.new("ChapBlueSpill", bl_d)
    bl.location = (cs * 0.315, ss * 0.315, 0.100)
    iso.link_obj(bl)

    # 4. Tall central ribbed triple-hooded atrium tower with 2 glowing cyan-white arched entry visors
    for idx, (dist, hz, w_y) in enumerate(((-0.130, 0.214, 0.140), (0.092, 0.174, 0.128))):
        hx, hy = cs * dist, ss * dist
        iso.add_cube(f"SpineBase_{idx}", scale=(0.140, w_y + 0.020, 0.064), location=(hx, hy, hz - 0.028), rotation=(0.0, 0.0, south_ang), mat=m_dark, bevel=0.002)
        iso.add_cube(f"SpineGlow_{idx}", scale=(0.128, w_y - 0.006, 0.032), location=(hx + cs * 0.014, hy + ss * 0.014, hz + 0.004), rotation=(0.0, 0.0, south_ang), mat=m_visor, bevel=0.001)
        # Vertical dark louver mullions across visor
        for mi in (-0.036, 0.0, 0.036):
            iso.add_cube(f"VisorMull_{idx}_{mi:+.2f}", scale=(0.014, 0.007, 0.034), location=(hx + cs * 0.072 + tx * mi, hy + ss * 0.072 + ty * mi, hz + 0.004), rotation=(0.0, 0.0, south_ang), mat=m_dark, bevel=0.0005)
        for tier in range(3):
            iso.add_cube(
                f"SpineCowl_{idx}_{tier}",
                scale=(0.136 - tier * 0.026, (w_y + 0.016) - tier * 0.026, 0.018),
                location=(hx, hy, hz + 0.028 + tier * 0.018),
                rotation=(0.0, 0.0, south_ang),
                mat=m_silver if tier in (0, 2) else m_olive,
                bevel=0.002,
            )

    # 5. Twin sharp vertical radiator fin banks flanking West & East with bolted tie bars
    for side_name, side_sign in (("West", -1.0), ("East", 1.0)):
        bx = tx * (side_sign * 0.195) - cs * 0.025
        by = ty * (side_sign * 0.195) - ss * 0.025
        iso.add_cube(f"RadPlinth_{side_name}", scale=(0.188, 0.158, 0.044), location=(bx, by, 0.155), rotation=(0.0, 0.0, south_ang), mat=m_dark, bevel=0.002)
        for f in range(7):
            off = -0.072 + f * 0.024
            iso.add_cube(f"RadBlade_{side_name}_{f}", scale=(0.011, 0.148, 0.074), location=(bx + cs * off, by + ss * off, 0.200), rotation=(0.0, 0.0, south_ang), mat=m_silver if f in (0, 6) else m_olive, bevel=0.001)
        iso.add_cube(f"RadTie_{side_name}", scale=(0.162, 0.020, 0.012), location=(bx, by, 0.238), rotation=(0.0, 0.0, south_ang), mat=m_dark, bevel=0.001)
        for b_off in (-0.068, 0.0, 0.068):
            bh.add_cyl(f"RadBolt_{side_name}_{b_off:+.2f}", 0.0045, 0.010, (bx + cs * b_off, by + ss * b_off, 0.246), m_silver, vertices=6)

    # Small side maintenance ladder on the East radiator flank
    bh.add_ladder(
        "EastLadder",
        p_bot=(tx * 0.285 - cs * 0.02, ty * 0.285 - ss * 0.02, 0.132),
        p_top=(tx * 0.285 - cs * 0.02, ty * 0.285 - ss * 0.02, 0.238),
        side_dir=(cs, ss, 0.0), width=0.024, rungs=5, mat=m_silver, rail_r=0.0028, rung_r=0.0020,
    )

    # 6. Signature external scrubber pipe loops (emerald green W, copper-orange E) with bolted flanges
    for pname, sx, sy, pmat in (
        ("WestGreenPipe", -1.0, -1.0, m_green),
        ("EastOrangePipe", 1.0, 1.0, m_orange),
    ):
        pts = [
            (sx * 0.24, sy * 0.20, 0.018),
            (sx * 0.328, sy * 0.282, 0.062),
            (sx * 0.318, sy * 0.262, 0.168),
            (sx * 0.20, sy * 0.16, 0.172),
        ]
        iso.add_tube_curve(pname, pts, bevel_depth=0.022, mat=pmat, resolution=6)
        bh.add_bolted_flange(f"{pname}_MidFlange", 0.030, 0.018, (sx * 0.323, sy * 0.272, 0.114), m_silver, m_dark, bolts=6)
        bh.add_bolted_flange(f"{pname}_BaseFlange", 0.031, 0.014, (sx * 0.24, sy * 0.20, 0.014), m_dark, m_silver, bolts=6)

    # 7. Subtle rising air-scrubber vapor puffs above upper atrium vents
    puffs = []
    for pi in range(3):
        pm, pmix, _ = make_vapor_material(f"mat_chap_vapor_{pi}", (0.72, 0.94, 1.0), alpha=0.20, emit=0.55)
        pf = bh.add_sphere(f"ChapVapor_{pi}", 0.022, (cs * -0.10, ss * -0.10, 0.295), pm, segments=12, rings=8)
        pf.visible_shadow = False
        puffs.append((pf, pmix, (-0.10 + (pi - 1) * 0.025, -0.02 + (pi % 2) * 0.035), pi / 3.0))

    return {
        "visor_bsdf": visor_bsdf,
        "blue_bsdf": blue_bsdf,
        "dot_a_bsdf": dot_a_bsdf,
        "dot_b_bsdf": dot_b_bsdf,
        "chap_light": bl_d,
        "puffs": puffs,
    }


def main() -> int:
    iso.clear_scene()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    anim = build_chap()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    n_render = 1 if SINGLE_FRAME else NUM_FRAMES
    for i in range(n_render):
        t = i / float(NUM_FRAMES)
        w = 0.5 + 0.5 * math.sin(2.0 * math.pi * t)
        w_alt = 0.5 + 0.5 * math.cos(2.0 * math.pi * t)
        iso.set_input(anim["visor_bsdf"], ("Emission Strength",), 1.9 + 1.15 * w)
        iso.set_input(anim["blue_bsdf"], ("Emission Strength",), 1.8 + 1.1 * w)
        iso.set_input(anim["dot_a_bsdf"], ("Emission Strength",), 0.9 + 1.4 * w)
        iso.set_input(anim["dot_b_bsdf"], ("Emission Strength",), 0.9 + 1.4 * w_alt)
        anim["chap_light"].energy = 0.13 + 0.10 * w
        for pf, pmix, (ox, oy), phase in anim["puffs"]:
            ph = (t + phase) % 1.0
            sc = 0.65 + 0.95 * ph
            fade = math.sin(math.pi * ph)
            pf.location = (ox + 0.015 * ph, oy + 0.015 * ph, 0.285 + 0.105 * ph)
            pf.scale = (sc, sc, sc * 0.72)
            pmix.inputs["Fac"].default_value = 0.24 * fade
        out_path = FRAMES_DIR / f"frame_{i:03d}.png"
        scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
    print(f"Rendered {n_render} frame(s) -> {FRAMES_DIR}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
