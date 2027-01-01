#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD CHAP Facility (chap).

Matched against assets/ui/guide_structures/chap.png and data/structures/chap.png:
  - Broad terraced brushed-silver & steel-blue atmospheric processor hull
  - Wide stepped front louvered air-intake stairs at South with bright glowing icy-blue trim strip proudly above
  - Angled side shoulder overhangs with glowing cyan trim lines clearly visible outside the hull
  - Tall sharp vertical olive-slate radiator fin banks flanking the twin stepped cyan-lit dorsal intake hoods
  - Signature emerald-green (W) and burnt-orange (E) external scrubber pipe loops with steel bands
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
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "chap")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "chap.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def build_chap() -> None:
    m_hull = iso.make_metal_material(
        "mat_chap_hull", (0.28, 0.36, 0.46), metallic=0.56, roughness=0.42, noise_scale=46.0, bump_strength=0.10
    )
    m_silver = iso.make_metal_material(
        "mat_chap_silver", (0.44, 0.52, 0.62), metallic=0.62, roughness=0.34, noise_scale=52.0, bump_strength=0.06
    )
    m_dark = iso.make_metal_material(
        "mat_chap_dark", (0.06, 0.08, 0.10), metallic=0.50, roughness=0.56, noise_scale=48.0, bump_strength=0.14
    )
    m_olive = iso.make_metal_material(
        "mat_chap_olive", (0.24, 0.28, 0.17), metallic=0.42, roughness=0.46, noise_scale=48.0, bump_strength=0.10
    )
    m_green = iso.make_metal_material(
        "mat_pipe_green", (0.05, 0.38, 0.10), metallic=0.38, roughness=0.40, noise_scale=38.0, bump_strength=0.10
    )
    m_orange = iso.make_metal_material(
        "mat_pipe_orange", (0.68, 0.28, 0.05), metallic=0.44, roughness=0.42, noise_scale=38.0, bump_strength=0.10
    )
    m_blue, _ = iso.make_emissive_material("mat_chap_blue", (0.22, 0.72, 1.0), strength=3.2)
    m_win, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.6)

    # 1. Four pixel-flush standard tube stubs
    iso.add_standard_tube_stubs(m_hull, m_dark, m_win, axes=("NW", "NE", "SW", "SE"), start_r=0.22, end_r=0.495)

    south_ang = math.radians(-45.0)
    cs, ss = math.cos(south_ang), math.sin(south_ang)
    tx, ty = -ss, cs

    # 2. Central armored hull (sized cleanly inside the front/shoulder glowing trim perimeter!)
    iso.add_cylinder(
        "BasePlinth",
        radius=0.320,
        depth=0.068,
        location=(0.0, 0.0, 0.034),
        rotation=(0.0, 0.0, math.radians(22.5)),
        vertices=8,
        mat=m_dark,
    )
    iso.add_cylinder(
        "BaseHull",
        radius=0.302,
        depth=0.044,
        location=(0.0, 0.0, 0.086),
        rotation=(0.0, 0.0, math.radians(22.5)),
        vertices=8,
        mat=m_hull,
    )
    # Brushed-silver upper apron deck protruding slightly over the cyan under-rim
    iso.add_cylinder(
        "UpperApron",
        radius=0.295,
        depth=0.022,
        location=(0.0, 0.0, 0.126),
        rotation=(0.0, 0.0, math.radians(22.5)),
        vertices=8,
        mat=m_silver,
    )

    # 3. Proud stepped front louvered air-intake stairs at South (+X, -Y)
    for step in range(5):
        d = 0.285 + step * 0.030
        z = 0.084 - step * 0.017
        iso.add_cube(
            f"FrontStepDark_{step}",
            scale=(0.032, 0.305, 0.015),
            location=(cs * d, ss * d, z - 0.005),
            rotation=(0.0, 0.0, south_ang),
            mat=m_dark,
            bevel=0.001,
        )
        iso.add_cube(
            f"FrontStepSlat_{step}",
            scale=(0.026, 0.298, 0.009),
            location=(cs * (d + 0.004), ss * (d + 0.004), z + 0.004),
            rotation=(0.0, 0.0, south_ang),
            mat=m_olive,
            bevel=0.001,
        )

    # Vivid icy-cyan light bar proudly mounted along the front apron lip & angled SW/SE shoulder lips!
    iso.add_cube(
        "FrontBlueTrim",
        scale=(0.026, 0.300, 0.016),
        location=(cs * 0.298, ss * 0.298, 0.106),
        rotation=(0.0, 0.0, south_ang),
        mat=m_blue,
        bevel=0.001,
    )
    iso.add_cube(
        "FrontApronCap",
        scale=(0.056, 0.312, 0.016),
        location=(cs * 0.284, ss * 0.284, 0.126),
        rotation=(0.0, 0.0, south_ang),
        mat=m_silver,
        bevel=0.002,
    )
    for side_ang in (-6.0, -84.0):
        rad = math.radians(side_ang)
        iso.add_cube(
            f"ShoulderTrim_{int(abs(side_ang))}",
            scale=(0.024, 0.140, 0.016),
            location=(math.cos(rad) * 0.308, math.sin(rad) * 0.308, 0.114),
            rotation=(0.0, 0.0, rad),
            mat=m_blue,
            bevel=0.001,
        )
        iso.add_cube(
            f"ShoulderCap_{int(abs(side_ang))}",
            scale=(0.042, 0.148, 0.015),
            location=(math.cos(rad) * 0.298, math.sin(rad) * 0.298, 0.130),
            rotation=(0.0, 0.0, rad),
            mat=m_silver,
            bevel=0.002,
        )

    # 4. Central stepped dorsal spine with twin crisp cyan-lit scrubber intakes (elevated to match guide!)
    for idx, (dist, hz, w_y) in enumerate(((-0.130, 0.210, 0.136), (0.092, 0.172, 0.126))):
        hx, hy = cs * dist, ss * dist
        iso.add_cube(
            f"SpineBase_{idx}",
            scale=(0.136, w_y + 0.018, 0.062),
            location=(hx, hy, hz - 0.028),
            rotation=(0.0, 0.0, south_ang),
            mat=m_dark,
            bevel=0.002,
        )
        # Glowing icy-blue intake window protruding cleanly on the front (South) face of the hood
        iso.add_cube(
            f"SpineGlow_{idx}",
            scale=(0.126, w_y - 0.004, 0.030),
            location=(hx + cs * 0.014, hy + ss * 0.014, hz + 0.004),
            rotation=(0.0, 0.0, south_ang),
            mat=m_blue,
            bevel=0.001,
        )
        # Stepped brushed-silver & olive cowl cap
        for tier in range(3):
            iso.add_cube(
                f"SpineCowl_{idx}_{tier}",
                scale=(0.134 - tier * 0.026, (w_y + 0.014) - tier * 0.026, 0.018),
                location=(hx, hy, hz + 0.028 + tier * 0.018),
                rotation=(0.0, 0.0, south_ang),
                mat=m_silver if tier == 0 else m_olive,
                bevel=0.002,
            )

    # 5. Tall sharp vertical radiator fin banks flanking West (-135) & East (+45)
    for side_name, side_sign in (("West", -1.0), ("East", 1.0)):
        bx = tx * (side_sign * 0.195) - cs * 0.025
        by = ty * (side_sign * 0.195) - ss * 0.025
        iso.add_cube(
            f"RadPlinth_{side_name}",
            scale=(0.185, 0.155, 0.044),
            location=(bx, by, 0.155),
            rotation=(0.0, 0.0, south_ang),
            mat=m_dark,
            bevel=0.002,
        )
        for f in range(7):
            off = -0.072 + f * 0.024
            fx = bx + cs * off
            fy = by + ss * off
            iso.add_cube(
                f"RadBlade_{side_name}_{f}",
                scale=(0.011, 0.145, 0.072),
                location=(fx, fy, 0.200),
                rotation=(0.0, 0.0, south_ang),
                mat=m_silver if f in (0, 6) else m_olive,
                bevel=0.001,
            )
        iso.add_cube(
            f"RadTie_{side_name}",
            scale=(0.160, 0.020, 0.012),
            location=(bx, by, 0.238),
            rotation=(0.0, 0.0, south_ang),
            mat=m_dark,
            bevel=0.001,
        )

    # 6. Signature external scrubber pipe arcs (emerald green W, copper-orange E) with steel collar bands
    for pname, sx, sy, pmat in (
        ("WestGreenPipe", -1.0, -1.0, m_green),
        ("EastOrangePipe", 1.0, 1.0, m_orange),
    ):
        pts = [
            (sx * 0.24, sy * 0.20, 0.018),
            (sx * 0.325, sy * 0.28, 0.062),
            (sx * 0.315, sy * 0.26, 0.165),
            (sx * 0.20, sy * 0.16, 0.172),
        ]
        iso.add_tube_curve(pname, pts, bevel_depth=0.022, mat=pmat, resolution=6)
        iso.add_cylinder(
            f"{pname}_Collar",
            radius=0.028,
            depth=0.018,
            location=(sx * 0.32, sy * 0.27, 0.114),
            vertices=16,
            mat=m_silver,
        )


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_chap()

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
