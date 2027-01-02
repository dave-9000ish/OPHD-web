#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 build for OutpostHD Solar Panel Array (solar_array1).

Matched faithfully to assets/ui/guide_structures/solar_panel.png:
  - Approved rich dark photovoltaic royal-cobalt blue with crisp silver cell-grid mullions
  - Concrete footing blocks with bolted steel stanchions & diagonal backing truss rails
  - Red high-voltage collector cables with dark clip brackets feeding a detailed front dark
    inverter junction box with glowing cyan 2x2 indicator panel, heat-sink fins & warning decal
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "solar_array1")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "solar_array1.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def make_solar_cell_material() -> bpy.types.Material:
    mat = bpy.data.materials.new(name="mat_solar_cell")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    brick = nt.nodes.new("ShaderNodeTexBrick")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    mix = nt.nodes.new("ShaderNodeMix")
    bump = nt.nodes.new("ShaderNodeBump")

    brick.offset = 0.0
    brick.inputs["Scale"].default_value = 36.0
    brick.inputs["Mortar Size"].default_value = 0.020
    brick.inputs["Mortar Smooth"].default_value = 0.01
    brick.inputs["Color1"].default_value = (0.005, 0.026, 0.175, 1.0)
    brick.inputs["Color2"].default_value = (0.010, 0.044, 0.255, 1.0)
    brick.inputs["Mortar"].default_value = (0.16, 0.29, 0.60, 1.0)
    brick.inputs["Brick Width"].default_value = 0.52
    brick.inputs["Row Height"].default_value = 0.34

    noise.inputs["Scale"].default_value = 28.0
    noise.inputs["Detail"].default_value = 4.0

    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs["Factor"].default_value = 0.12
    rgba_in = [i for i in mix.inputs if i.type == "RGBA"]
    rgba_out = [o for o in mix.outputs if o.type == "RGBA"][0]

    bump.inputs["Strength"].default_value = 0.08
    bump.inputs["Distance"].default_value = 0.004

    iso.set_input(bsdf, ("Metallic",), 0.54)
    iso.set_input(bsdf, ("Roughness",), 0.34)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.05)

    nt.links.new(tc.outputs["Object"], brick.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(brick.outputs["Color"], rgba_in[0])
    nt.links.new(noise.outputs["Color"], rgba_in[1])
    nt.links.new(rgba_out, bsdf.inputs["Base Color"])
    nt.links.new(brick.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def build_solar_array() -> None:
    m_cell = make_solar_cell_material()
    m_frame = iso.make_metal_material("mat_alu_frame", (0.30, 0.36, 0.44), metallic=0.62, roughness=0.40, noise_scale=56.0, bump_strength=0.08, color_var=0.12)
    m_trim = iso.make_metal_material("mat_cell_mullion", (0.46, 0.54, 0.66), metallic=0.58, roughness=0.36, noise_scale=64.0, bump_strength=0.05)
    m_dark = iso.make_metal_material("mat_steel_dark", (0.055, 0.065, 0.080), metallic=0.52, roughness=0.54, noise_scale=46.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.18)
    m_concrete = iso.make_metal_material("mat_sa_conc", (0.20, 0.21, 0.17), metallic=0.04, roughness=0.86, noise_scale=54.0, bump_strength=0.18, color_var=0.16, dust_factor=0.26)
    m_red = iso.make_metal_material("mat_conduit_red", (0.58, 0.04, 0.03), metallic=0.28, roughness=0.40, noise_scale=40.0, bump_strength=0.08)
    m_yellow = iso.make_metal_material("mat_sa_warn", (0.82, 0.62, 0.04), metallic=0.16, roughness=0.44)
    m_led = bh.make_emissive("mat_inverter_led", (0.08, 0.52, 1.0), strength=1.8)
    m_amber = bh.make_emissive("mat_inverter_amber", (1.0, 0.36, 0.05), strength=2.0)

    tilt_rad = math.radians(18.5)
    row_xs = (-0.335, -0.112, 0.112, 0.335)
    col_ys = (-0.365, -0.219, -0.073, 0.073, 0.219, 0.365)

    for r_idx, rx in enumerate(row_xs):
        iso.add_cube(f"RowRail_{r_idx}", scale=(0.030, 0.84, 0.018), location=(rx, 0.0, 0.054), mat=m_dark, bevel=0.002)
        for p_idx, py in enumerate((-0.36, -0.12, 0.12, 0.36)):
            # Concrete footing block + bolted steel stanchion + rear diagonal strut
            iso.add_cube(f"FootPad_{r_idx}_{p_idx}", scale=(0.058, 0.048, 0.012), location=(rx, py, 0.006), mat=m_concrete, bevel=0.002)
            iso.add_cube(f"BasePlate_{r_idx}_{p_idx}", scale=(0.042, 0.034, 0.006), location=(rx, py, 0.014), mat=m_frame, bevel=0.001)
            iso.add_cube(f"Pylon_{r_idx}_{p_idx}", scale=(0.030, 0.026, 0.062), location=(rx, py, 0.042), mat=m_dark, bevel=0.002)
            bh.add_rigid_pipe_segment(f"BackBrace_{r_idx}_{p_idx}", (rx - 0.016, py, 0.020), (rx - 0.058, py, 0.098), 0.0045, m_frame, vertices=6)

        for c_idx, cy in enumerate(col_ys):
            iso.add_cube(f"PanelFrame_{r_idx}_{c_idx}", scale=(0.194, 0.138, 0.012), location=(rx, cy, 0.088), rotation=(0.0, tilt_rad, 0.0), mat=m_frame, bevel=0.0015)
            iso.add_cube(f"PanelCell_{r_idx}_{c_idx}", scale=(0.184, 0.128, 0.007), location=(rx - 0.003, cy, 0.095), rotation=(0.0, tilt_rad, 0.0), mat=m_cell, bevel=0.0008)
            iso.add_cube(f"PanelBus_{r_idx}_{c_idx}", scale=(0.184, 0.0055, 0.004), location=(rx - 0.004, cy, 0.0978), rotation=(0.0, tilt_rad, 0.0), mat=m_trim, bevel=0.0)
            iso.add_cube(f"PanelCross_{r_idx}_{c_idx}", scale=(0.0045, 0.128, 0.004), location=(rx - 0.004, cy, 0.0978), rotation=(0.0, tilt_rad, 0.0), mat=m_trim, bevel=0.0)

    # Red high-voltage collector cables with dark clip brackets
    conduit_y = -0.452
    iso.add_tube_curve(
        "RedMainConduit",
        [(-0.34, -0.36, 0.018), (-0.36, conduit_y, 0.018), (0.0, conduit_y, 0.018), (0.36, conduit_y, 0.018), (0.34, -0.36, 0.018)],
        bevel_depth=0.013, mat=m_red,
    )
    for cx_clip in (-0.24, -0.14, 0.14, 0.24):
        iso.add_cube(f"CableClip_{cx_clip:+.2f}", scale=(0.018, 0.030, 0.024), location=(cx_clip, conduit_y, 0.014), mat=m_dark, bevel=0.002)
    for r_idx, rx in enumerate(row_xs):
        bh.add_cyl(f"RedTap_{r_idx}", 0.010, 0.10, (rx, -0.405, 0.018), m_red, rotation=(math.pi / 2.0, 0.0, 0.0), vertices=14)

    # Detailed dark inverter junction box with concrete pad, 2x2 glowing blue tiles, heat-sink fins & warning decal
    bx, by = -0.02, -0.428
    iso.add_cube("InvPad", scale=(0.122, 0.096, 0.008), location=(bx, by, 0.004), mat=m_concrete, bevel=0.002)
    iso.add_cube("InverterBox", scale=(0.108, 0.082, 0.068), location=(bx, by, 0.038), mat=m_dark, bevel=0.003)
    iso.add_cube("InverterRim", scale=(0.114, 0.086, 0.008), location=(bx, by, 0.072), mat=m_frame, bevel=0.0015)
    for gx in (-0.022, 0.022):
        for gy in (-0.016, 0.016):
            iso.add_cube(f"InverterTile_{gx:.2f}_{gy:.2f}", scale=(0.034, 0.024, 0.006), location=(bx + gx, by + gy, 0.078), mat=m_led, bevel=0.0008)
    for i in range(4):
        iso.add_cube(f"InverterFin_{i}", scale=(0.066, 0.008, 0.006), location=(bx - 0.008, by - 0.043, 0.018 + i * 0.013), mat=m_frame, bevel=0.001)
    iso.add_cube("InverterWarn", scale=(0.018, 0.006, 0.014), location=(bx + 0.036, by - 0.042, 0.052), mat=m_yellow, bevel=0.0005)
    iso.add_cube("InverterPort", scale=(0.014, 0.010, 0.018), location=(bx + 0.036, by - 0.042, 0.028), mat=m_amber, bevel=0.001)

    for i, cy in enumerate((-0.16, 0.16)):
        iso.add_cube(f"SeClamp_{i}", scale=(0.052, 0.044, 0.026), location=(0.445, cy, 0.013), mat=m_dark, bevel=0.002)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_solar_array()
    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    out_path = FRAMES_DIR / "frame_00.png"
    bpy.context.scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    if os.environ.get("OPHD_SINGLE_FRAME", "0") != "1":
        BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
        bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    print(f"Rendered {out_path}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
