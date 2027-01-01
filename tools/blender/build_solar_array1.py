#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Solar Panel Array (solar_array1).

Matched against assets/ui/guide_structures/solar_panel.png and data/structures/solar_array1.png:
  - 4 rows of tightly stepped deep royal-cobalt photovoltaic arrays with crisp silver cell gridlines
  - Low-glare silicon shader so deep blue stays rich and never washes out against Mars soil
  - Sleek dark-charcoal inverter/combiner box with 2x2 blue status/PV top tiles
  - Rich crimson insulated power collection conduit and dark steel pylons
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

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "solar_array1")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "solar_array1.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def make_solar_cell_material() -> bpy.types.Material:
    """Deep royal-cobalt silicon wafers with fine bright-silver cell gridlines and controlled glare."""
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

    # Crisp photovoltaic cell grid matching guide_structures/solar_panel.png (target sRGB ~(55, 82, 150), sat >= 0.62)
    brick.offset = 0.0
    brick.inputs["Scale"].default_value = 34.0
    brick.inputs["Mortar Size"].default_value = 0.018
    brick.inputs["Mortar Smooth"].default_value = 0.01
    # Deep royal cobalt silicon; high metallic tints specular reflection blue instead of washing out to white!
    brick.inputs["Color1"].default_value = (0.005, 0.028, 0.185, 1.0)
    brick.inputs["Color2"].default_value = (0.010, 0.046, 0.265, 1.0)
    brick.inputs["Mortar"].default_value = (0.14, 0.26, 0.56, 1.0)
    brick.inputs["Brick Width"].default_value = 0.52
    brick.inputs["Row Height"].default_value = 0.34

    noise.inputs["Scale"].default_value = 26.0
    noise.inputs["Detail"].default_value = 4.0

    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs["Factor"].default_value = 0.10
    rgba_in = [i for i in mix.inputs if i.type == "RGBA"]
    rgba_out = [o for o in mix.outputs if o.type == "RGBA"][0]

    bump.inputs["Strength"].default_value = 0.07
    bump.inputs["Distance"].default_value = 0.004

    # High metallic + low dielectric specular eliminates white sky/sun glare while keeping crisp blue sheen
    iso.set_input(bsdf, ("Metallic",), 0.52)
    iso.set_input(bsdf, ("Roughness",), 0.36)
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
    m_frame = iso.make_metal_material(
        "mat_alu_frame", (0.28, 0.34, 0.42), metallic=0.60, roughness=0.44, noise_scale=56.0, bump_strength=0.08
    )
    m_trim = iso.make_metal_material(
        "mat_cell_mullion", (0.42, 0.50, 0.62), metallic=0.52, roughness=0.40, noise_scale=64.0, bump_strength=0.05
    )
    m_dark = iso.make_metal_material(
        "mat_steel_dark", (0.06, 0.07, 0.09), metallic=0.48, roughness=0.56, noise_scale=44.0, bump_strength=0.14
    )
    m_red = iso.make_metal_material(
        "mat_conduit_red", (0.52, 0.04, 0.04), metallic=0.28, roughness=0.44, noise_scale=38.0, bump_strength=0.10
    )
    m_led, _ = iso.make_emissive_material("mat_inverter_led", (0.05, 0.32, 0.95), strength=1.2)
    m_amber, _ = iso.make_emissive_material("mat_inverter_amber", (1.0, 0.32, 0.06), strength=1.8)

    # 4 tightly stepped rows of tilted solar arrays spanning the 1x1 diamond
    tilt_rad = math.radians(18.5)
    row_xs = (-0.335, -0.112, 0.112, 0.335)
    col_ys = (-0.365, -0.219, -0.073, 0.073, 0.219, 0.365)

    for r_idx, rx in enumerate(row_xs):
        # Continuous dark steel support rail beneath each row
        iso.add_cube(
            f"RowRail_{r_idx}",
            scale=(0.030, 0.84, 0.018),
            location=(rx, 0.0, 0.052),
            mat=m_dark,
            bevel=0.002,
        )
        # Support pylons seated firmly on z=0
        for p_idx, py in enumerate((-0.36, -0.12, 0.12, 0.36)):
            iso.add_cube(
                f"Pylon_{r_idx}_{p_idx}",
                scale=(0.032, 0.028, 0.064),
                location=(rx, py, 0.032),
                mat=m_dark,
                bevel=0.002,
            )
            iso.add_cube(
                f"FootPad_{r_idx}_{p_idx}",
                scale=(0.052, 0.044, 0.010),
                location=(rx, py, 0.005),
                mat=m_dark,
                bevel=0.002,
            )

        # Panel bank: 6 closely spaced framed modules per row with slim frames so blue cells dominate
        for c_idx, cy in enumerate(col_ys):
            iso.add_cube(
                f"PanelFrame_{r_idx}_{c_idx}",
                scale=(0.194, 0.138, 0.012),
                location=(rx, cy, 0.088),
                rotation=(0.0, tilt_rad, 0.0),
                mat=m_frame,
                bevel=0.0015,
            )
            iso.add_cube(
                f"PanelCell_{r_idx}_{c_idx}",
                scale=(0.184, 0.128, 0.007),
                location=(rx - 0.003, cy, 0.095),
                rotation=(0.0, tilt_rad, 0.0),
                mat=m_cell,
                bevel=0.0008,
            )
            # Crisp thin central silver busbar across each module
            iso.add_cube(
                f"PanelBus_{r_idx}_{c_idx}",
                scale=(0.184, 0.005, 0.004),
                location=(rx - 0.004, cy, 0.0975),
                rotation=(0.0, tilt_rad, 0.0),
                mat=m_trim,
                bevel=0.0,
            )

    # Rich crimson insulated power collection conduit along SW edge (-Y) with taps to every row
    conduit_y = -0.452
    iso.add_tube_curve(
        "RedMainConduit",
        [
            (-0.34, -0.36, 0.018),
            (-0.36, conduit_y, 0.018),
            (0.0, conduit_y, 0.018),
            (0.36, conduit_y, 0.018),
            (0.34, -0.36, 0.018),
        ],
        bevel_depth=0.013,
        mat=m_red,
    )
    for r_idx, rx in enumerate(row_xs):
        iso.add_cylinder(
            f"RedTap_{r_idx}",
            radius=0.010,
            depth=0.10,
            location=(rx, -0.405, 0.018),
            rotation=(math.pi / 2.0, 0.0, 0.0),
            vertices=14,
            mat=m_red,
        )

    # Compact dark-charcoal inverter / combiner box on SW conduit with 2x2 blue top cells
    bx, by = -0.02, -0.428
    iso.add_cube("InverterBox", scale=(0.106, 0.082, 0.068), location=(bx, by, 0.034), mat=m_dark, bevel=0.003)
    iso.add_cube("InverterRim", scale=(0.112, 0.086, 0.008), location=(bx, by, 0.068), mat=m_frame, bevel=0.0015)
    # 2x2 blue status/PV tiles on top matching guide_structures/solar_panel.png
    for gx in (-0.022, 0.022):
        for gy in (-0.016, 0.016):
            iso.add_cube(
                f"InverterTile_{gx:.2f}_{gy:.2f}",
                scale=(0.034, 0.024, 0.006),
                location=(bx + gx, by + gy, 0.074),
                mat=m_led,
                bevel=0.0008,
            )
    # Front dark louver ribs + tiny amber/red connector LED on SW face
    for i in range(3):
        iso.add_cube(
            f"InverterLouver_{i}",
            scale=(0.066, 0.008, 0.008),
            location=(bx - 0.008, by - 0.042, 0.018 + i * 0.016),
            mat=m_frame,
            bevel=0.001,
        )
    iso.add_cube("InverterPort", scale=(0.014, 0.010, 0.018), location=(bx + 0.036, by - 0.042, 0.028), mat=m_amber, bevel=0.001)

    # Small twin mounting clamps on SE edge (+X)
    for i, cy in enumerate((-0.16, 0.16)):
        iso.add_cube(
            f"SeClamp_{i}",
            scale=(0.052, 0.044, 0.026),
            location=(0.445, cy, 0.013),
            mat=m_dark,
            bevel=0.002,
        )


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_solar_array()

    FRAMES_DIR.mkdir(parents=True, exist_ok=True)
    BLEND_OUT.parent.mkdir(parents=True, exist_ok=True)
    out_path = FRAMES_DIR / "frame_00.png"
    bpy.context.scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND_OUT))
    print(f"Rendered {out_path} and saved {BLEND_OUT}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
