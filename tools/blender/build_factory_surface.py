#!/usr/bin/env python3
"""Calibrated 256x256 HD static Blender 4.0 build for OutpostHD Surface Factory (factory_surface).

Matched against assets/ui/guide_structures/surface_factory.png and data/structures/factory_surface.png:
  - Sloped-wall steel-grey main manufacturing hall with cobalt-blue roof parapet rim
  - 6 tall warm-lit rectangular industrial windows along SW (-Y) and SE (+X) walls with dark vertical pilasters
  - Twin dark-framed warm-yellow glowing roof skylights (SE half) & twin twin-fan HVAC units (NW half)
  - Two tall ribbed cylindrical rear silos on the NE side with burnt-orange domed caps
  - Two cream-silver spherical chemical tanks on orange cradle legs on the NW side with forest-green tops & feed pipes
  - Arched SE cargo loading bay with warm glowing double hangar doors beside the SE tube stub
  - Pixel-flush standard tube stubs
"""

from __future__ import annotations

import math
import os
import sys
from pathlib import Path

import bmesh
import bpy

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import iso_studio as iso

REPO_ROOT = SCRIPT_DIR.parent.parent
FRAMES_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "factory_surface")))
BLEND_OUT = Path(os.environ.get("OPHD_BLEND_OUT", str(SCRIPT_DIR / "factory_surface.blend")))

RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def add_battered_hall(
    name: str,
    hx: float,
    hy: float,
    height: float,
    taper: float,
    location: tuple[float, float, float],
    mat: bpy.types.Material,
) -> bpy.types.Object:
    """Create a tapered trapezoidal factory hall block (wider at base, slightly narrower at roof)."""
    bm = bmesh.new()
    cx, cy, cz = location
    b = [
        bm.verts.new((-hx, -hy, 0.0)),
        bm.verts.new((hx, -hy, 0.0)),
        bm.verts.new((hx, hy, 0.0)),
        bm.verts.new((-hx, hy, 0.0)),
    ]
    tx, ty = hx * taper, hy * taper
    t = [
        bm.verts.new((-tx, -ty, height)),
        bm.verts.new((tx, -ty, height)),
        bm.verts.new((tx, ty, height)),
        bm.verts.new((-tx, ty, height)),
    ]
    bm.faces.new((b[3], b[2], b[1], b[0]))
    bm.faces.new((t[0], t[1], t[2], t[3]))
    for i in range(4):
        ni = (i + 1) % 4
        bm.faces.new((b[i], b[ni], t[ni], t[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = (cx, cy, cz)
    iso.link_obj(obj)
    mod = obj.modifiers.new(name="Bevel", type="BEVEL")
    mod.width = 0.008
    mod.segments = 2
    iso.set_smooth(obj, split_angle_deg=35.0)
    obj.data.materials.append(mat)
    return obj


def build_surface_factory() -> None:
    m_hull = iso.make_metal_material(
        "mat_sf_hull", (0.28, 0.34, 0.42), metallic=0.52, roughness=0.46, noise_scale=46.0, bump_strength=0.12
    )
    m_silver = iso.make_metal_material(
        "mat_sf_silver", (0.48, 0.54, 0.60), metallic=0.58, roughness=0.38, noise_scale=52.0, bump_strength=0.08
    )
    m_dark = iso.make_metal_material(
        "mat_sf_dark", (0.07, 0.08, 0.10), metallic=0.48, roughness=0.54, noise_scale=48.0, bump_strength=0.14
    )
    m_blue_trim = iso.make_metal_material(
        "mat_sf_blue", (0.06, 0.24, 0.58), metallic=0.36, roughness=0.40, noise_scale=44.0, bump_strength=0.06
    )
    m_orange = iso.make_metal_material(
        "mat_sf_orange", (0.72, 0.30, 0.03), metallic=0.34, roughness=0.42, noise_scale=42.0, bump_strength=0.08
    )
    m_green = iso.make_metal_material(
        "mat_sf_green", (0.05, 0.32, 0.08), metallic=0.34, roughness=0.44, noise_scale=42.0, bump_strength=0.08
    )
    m_cream = iso.make_metal_material(
        "mat_sf_cream", (0.58, 0.60, 0.56), metallic=0.40, roughness=0.44, noise_scale=48.0, bump_strength=0.08
    )
    m_win_warm, _ = iso.make_emissive_material("mat_sf_win_warm", (1.0, 0.88, 0.42), strength=2.4)
    m_sky_yellow, _ = iso.make_emissive_material("mat_sf_skylight", (1.0, 0.80, 0.18), strength=2.6)
    m_win_tube, _ = iso.make_emissive_material("mat_window_yellow", (1.0, 0.72, 0.14), strength=1.6)

    # 1. Pixel-flush standard tube stubs on all 4 axes
    iso.add_standard_tube_stubs(m_hull, m_dark, m_win_tube, axes=("NW", "NE", "SW", "SE"), start_r=0.22, end_r=0.495)

    # 2. Main battered industrial factory hall centered slightly toward S/SE to leave room for NW tanks & NE silos
    hx, hy, hall_h = 0.275, 0.195, 0.215
    cx, cy = 0.025, -0.025
    add_battered_hall("MainHall", hx, hy, hall_h, taper=0.90, location=(cx, cy, 0.0), mat=m_hull)

    # Cobalt-blue roof parapet rim + recessed dark roof deck
    iso.add_cube(
        "RoofBlueTrim",
        scale=(hx * 1.84, hy * 1.84, 0.018),
        location=(cx, cy, hall_h + 0.004),
        mat=m_blue_trim,
        bevel=0.004,
    )
    iso.add_cube(
        "RoofDeck",
        scale=(hx * 1.70, hy * 1.70, 0.016),
        location=(cx, cy, hall_h + 0.012),
        mat=m_hull,
        bevel=0.003,
    )

    # 3. Industrial vertical pilasters & tall glowing warm-yellow windows proud of SW (-Y) and SE (+X) facades
    # At z=0.125, battered wall surface sits at ~0.942 * hy (SW) and ~0.942 * hx (SE); place frames at 0.968 & glass at 0.988!
    sw_tilt = math.radians(-5.2)
    for i in range(6):
        u = -0.205 + i * 0.082
        iso.add_cube(
            f"SwWinFrame_{i}",
            scale=(0.062, 0.022, 0.122),
            location=(cx + u, cy - hy * 0.970, 0.130),
            rotation=(sw_tilt, 0.0, 0.0),
            mat=m_dark,
            bevel=0.001,
        )
        iso.add_cube(
            f"SwWinGlow_{i}",
            scale=(0.046, 0.018, 0.062),
            location=(cx + u, cy - hy * 0.992, 0.120),
            rotation=(sw_tilt, 0.0, 0.0),
            mat=m_win_warm,
            bevel=0.0005,
        )
    # Dark vertical structural pilasters between SW windows
    for i in range(7):
        u = -0.246 + i * 0.082
        iso.add_cube(
            f"SwPilaster_{i}",
            scale=(0.018, 0.028, 0.198),
            location=(cx + u, cy - hy * 0.972, 0.100),
            rotation=(sw_tilt, 0.0, 0.0),
            mat=m_dark,
            bevel=0.001,
        )

    # SE wall (+X face, normal pointing +X)
    se_tilt = math.radians(-6.2)
    for i in range(5):
        v = -0.130 + i * 0.065
        iso.add_cube(
            f"SeWinFrame_{i}",
            scale=(0.022, 0.050, 0.118),
            location=(cx + hx * 0.970, cy + v, 0.132),
            rotation=(0.0, se_tilt, 0.0),
            mat=m_dark,
            bevel=0.001,
        )
        iso.add_cube(
            f"SeWinGlow_{i}",
            scale=(0.018, 0.038, 0.058),
            location=(cx + hx * 0.992, cy + v, 0.122),
            rotation=(0.0, se_tilt, 0.0),
            mat=m_win_warm,
            bevel=0.0005,
        )
    for i in range(6):
        v = -0.162 + i * 0.065
        iso.add_cube(
            f"SePilaster_{i}",
            scale=(0.028, 0.016, 0.198),
            location=(cx + hx * 0.972, cy + v, 0.100),
            rotation=(0.0, se_tilt, 0.0),
            mat=m_dark,
            bevel=0.001,
        )

    # 4. Rooftop equipment: twin glowing yellow skylights (SE half) & twin dual-fan HVAC units (NW half)
    for idx, sy in enumerate((-0.072, 0.072)):
        # SE skylights
        sx = cx + 0.088
        iso.add_cube(
            f"SkylightFrame_{idx}",
            scale=(0.138, 0.092, 0.034),
            location=(sx, cy + sy, hall_h + 0.030),
            mat=m_dark,
            bevel=0.003,
        )
        iso.add_cube(
            f"SkylightGlass_{idx}",
            scale=(0.112, 0.068, 0.010),
            location=(sx, cy + sy, hall_h + 0.046),
            mat=m_sky_yellow,
            bevel=0.001,
        )
        # NW twin-fan HVAC exhaust boxes
        hx_u = cx - 0.105
        iso.add_cube(
            f"HvacBase_{idx}",
            scale=(0.132, 0.086, 0.036),
            location=(hx_u, cy + sy, hall_h + 0.032),
            mat=m_dark,
            bevel=0.003,
        )
        iso.add_cube(
            f"HvacCowl_{idx}",
            scale=(0.122, 0.076, 0.018),
            location=(hx_u, cy + sy, hall_h + 0.055),
            mat=m_silver,
            bevel=0.002,
        )
        for fan_dx in (-0.028, 0.028):
            iso.add_torus(
                f"HvacFanRim_{idx}_{fan_dx:.2f}",
                major_radius=0.020,
                minor_radius=0.005,
                location=(hx_u + fan_dx, cy + sy, hall_h + 0.065),
                major_segments=16,
                minor_segments=8,
                mat=m_dark,
            )

    # 5. Two tall ribbed metallic cylindrical rear silos on the NE side with burnt-orange domed caps
    for s_idx, (sx, sy, sh) in enumerate(((-0.085, 0.255, 0.345), (0.085, 0.255, 0.320))):
        r_silo = 0.082
        iso.add_cylinder(f"SiloBody_{s_idx}", radius=r_silo, depth=sh, location=(sx, sy, sh * 0.5), vertices=28, mat=m_silver)
        # Vertical dark structural ribs around silo
        for rib_i in range(10):
            ang = math.radians(rib_i * 36.0)
            iso.add_cube(
                f"SiloRib_{s_idx}_{rib_i}",
                scale=(0.008, 0.008, sh - 0.01),
                location=(sx + math.cos(ang) * (r_silo + 0.002), sy + math.sin(ang) * (r_silo + 0.002), sh * 0.5),
                rotation=(0.0, 0.0, ang),
                mat=m_dark,
                bevel=0.0,
            )
        # Horizontal hoop bands
        for hz in (0.11, 0.23):
            iso.add_torus(f"SiloHoop_{s_idx}_{hz:.2f}", major_radius=r_silo + 0.004, minor_radius=0.005, location=(sx, sy, hz), major_segments=28, minor_segments=8, mat=m_dark)
        # Burnt-orange domed cap
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=r_silo * 1.02, location=(sx, sy, sh - 0.005))
        cap = bpy.context.active_object
        cap.name = f"SiloCap_{s_idx}"
        cap.scale = (1.0, 1.0, 0.45)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        iso.set_smooth(cap, split_angle_deg=0.0)
        cap.data.materials.append(m_orange)

    # 6. Two spherical cream-silver chemical tanks on orange legs on the NW (-X) side with green dome caps & pipes
    for t_idx, (tx, ty) in enumerate(((-0.355, 0.060), (-0.355, -0.115))):
        tr = 0.078
        tz = 0.105
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, radius=tr, location=(tx, ty, tz))
        sph = bpy.context.active_object
        sph.name = f"ChemTank_{t_idx}"
        iso.set_smooth(sph, split_angle_deg=0.0)
        sph.data.materials.append(m_cream)

        # Forest-green upper dome cap (upper third only so cream sphere body stays prominent)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=14, radius=tr * 1.02, location=(tx, ty, tz))
        gcap = bpy.context.active_object
        gcap.name = f"ChemCap_{t_idx}"
        iso.set_smooth(gcap, split_angle_deg=0.0)
        gcap.data.materials.append(m_green)
        # Keep only the upper cap above tz + 0.034 cleanly via bmesh vertex deletion
        bm_g = bmesh.new()
        bm_g.from_mesh(gcap.data)
        to_del = [v for v in bm_g.verts if (gcap.matrix_world @ v.co).z < tz + 0.032]
        bmesh.ops.delete(bm_g, geom=to_del, context="VERTS")
        bm_g.to_mesh(gcap.data)
        bm_g.free()

        # Lower orange cradle skirt + 4 legs
        iso.add_torus(f"ChemCradle_{t_idx}", major_radius=tr * 0.72, minor_radius=0.010, location=(tx, ty, 0.044), major_segments=20, minor_segments=8, mat=m_orange)
        for li in range(4):
            lang = math.radians(li * 90.0 + 45.0)
            iso.add_tube_curve(
                f"ChemLeg_{t_idx}_{li}",
                [(tx + math.cos(lang) * 0.072, ty + math.sin(lang) * 0.072, 0.004),
                 (tx + math.cos(lang) * 0.052, ty + math.sin(lang) * 0.052, 0.056)],
                bevel_depth=0.009,
                mat=m_orange,
                resolution=4,
            )

        # Curved overhead steel feed pipe into the main factory hall roof
        iso.add_tube_curve(
            f"ChemPipe_{t_idx}",
            [(tx, ty, tz + tr + 0.006),
             (tx, ty, tz + tr + 0.042),
             (cx - hx * 0.82, ty, hall_h - 0.010)],
            bevel_depth=0.009,
            mat=m_silver,
            resolution=5,
        )

    # 7. Arched SE (+X, offset +Y) cargo loading bay projecting cleanly beside the SE tube stub
    by = 0.125
    bay = iso.add_cylinder(
        "CargoBayArch",
        radius=0.078,
        depth=0.140,
        location=(cx + hx + 0.048, by, 0.012),
        rotation=(0.0, math.pi / 2.0, 0.0),
        vertices=24,
        mat=m_silver,
    )
    iso._clip_mesh_above_ground(bay, 0.0)
    # Glowing double cargo hangar doors + dark mullion frame
    door_x = cx + hx + 0.120
    iso.add_cube("CargoDoorFrame", scale=(0.016, 0.112, 0.078), location=(door_x, by, 0.040), mat=m_dark, bevel=0.002)
    for dy in (-0.026, 0.026):
        iso.add_cube(f"CargoDoorLeaf_{dy:.2f}", scale=(0.016, 0.044, 0.064), location=(door_x + 0.006, by + dy, 0.036), mat=m_win_warm, bevel=0.001)

    # Subtle warm ground bounce light outside the cargo bay
    lt_data = bpy.data.lights.new("CargoBayGlow", type="POINT")
    lt_data.energy = 0.45
    lt_data.color = (1.0, 0.82, 0.28)
    lt_data.shadow_soft_size = 0.08
    lt_obj = bpy.data.objects.new("CargoBayGlow", lt_data)
    lt_obj.location = (door_x + 0.05, by, 0.06)
    iso.link_obj(lt_obj)


def main() -> int:
    iso.clear_scene()
    iso.setup_iso_studio(bpy.context.scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)
    build_surface_factory()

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
