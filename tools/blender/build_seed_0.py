#!/usr/bin/env python3
"""Hero-tier 256x256 HD static Blender 4.0 builder for OutpostHD SEED Lander (seed_0).

Matched faithfully to data/structures/seed_0.png:
  - Conical titanium-silver descent capsule with 6-8 crisp vertical royal-blue ribs,
    riveted circumferential panel seams, recessed oval/rectangular armored hatches,
    twin vibrant yellow upper collar bands, and dark bolted heatshield skirt with
    attitude thruster bells & green/yellow base utility pods
  - Open recessed front cargo bay with warm amber interior equipment + real amber Cycles
    bay spill light + long chevron-striped steel loading ramp with red safety tip strip
  - Two side deployed stabilizer ramps with red edge strips
  - Top recessed hatch bay with hinged petal doors & concave parabolic silver comms dish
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
import batch_helpers as bh

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_DIR = Path(os.environ.get("OPHD_FRAMES_DIR", str(REPO_ROOT / ".build" / "blender_frames" / "seed_0")))
RENDER_SIZE = int(os.environ.get("OPHD_RENDER_SIZE", "512"))
CYCLES_SAMPLES = 44


def add_tapered_capsule(name: str, mat: bpy.types.Material, segs: int = 36) -> bpy.types.Object:
    bm = bmesh.new()
    profile = [
        (0.242, 0.045), (0.275, 0.095), (0.275, 0.140), (0.255, 0.215),
        (0.220, 0.310), (0.180, 0.390), (0.132, 0.445), (0.088, 0.468),
    ]
    rings = [
        [bm.verts.new((math.cos(2 * math.pi * k / segs) * r, math.sin(2 * math.pi * k / segs) * r, z)) for k in range(segs)]
        for r, z in profile
    ]
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        for k in range(segs):
            kn = (k + 1) % segs
            bm.faces.new((a[k], a[kn], b[kn], b[k]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    iso.set_smooth(obj, 42.0)
    return obj


def build_seed_0() -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=RENDER_SIZE, samples=CYCLES_SAMPLES)

    m_hull = iso.make_metal_material("m_hull", (0.52, 0.54, 0.57), metallic=0.46, roughness=0.40, noise_scale=52.0, bump_strength=0.10, color_var=0.14, ao_factor=0.84, dust_factor=0.20)
    m_dark = iso.make_metal_material("m_dark", (0.065, 0.072, 0.082), metallic=0.56, roughness=0.54, noise_scale=48.0, bump_strength=0.14, color_var=0.14, ao_factor=0.88, dust_factor=0.24)
    m_yellow = iso.make_metal_material("m_yellow", (0.82, 0.64, 0.05), metallic=0.20, roughness=0.40, noise_scale=46.0, bump_strength=0.06, color_var=0.10, dust_factor=0.10)
    m_blue = iso.make_metal_material("m_blue", (0.08, 0.24, 0.66), metallic=0.34, roughness=0.38, noise_scale=46.0, bump_strength=0.08, color_var=0.10, dust_factor=0.12)
    m_red = iso.make_metal_material("m_red", (0.70, 0.05, 0.03), metallic=0.20, roughness=0.42, color_var=0.08, dust_factor=0.12)
    m_green = iso.make_metal_material("m_green", (0.12, 0.36, 0.12), metallic=0.32, roughness=0.48, color_var=0.12, dust_factor=0.16)
    m_ramp = iso.make_metal_material("m_ramp", (0.44, 0.50, 0.56), metallic=0.54, roughness=0.44, noise_scale=54.0, bump_strength=0.12, color_var=0.12, dust_factor=0.22)
    m_bay_glow = bh.make_emissive("m_bay_glow", (1.0, 0.74, 0.10), strength=2.2)

    # 1. Bolted heatshield landing skirt, thruster bells & utility pods
    bh.add_bolted_flange("BaseRing", 0.270, 0.052, (0, 0, 0.052), m_dark, m_hull, bolts=12)
    for k in range(8):
        ang = math.radians(k * 45 + 22.5)
        ca, sa = math.cos(ang), math.sin(ang)
        bh.add_cone(f"Pod_{k}", 0.040, 0.028, 0.056, (ca * 0.265, sa * 0.265, 0.036), m_dark, vertices=14)
        if k % 2 == 0:
            bh.add_sphere(f"Tank_{k}", 0.027, (math.cos(ang + 0.39) * 0.262, math.sin(ang + 0.39) * 0.262, 0.068), m_green if (k % 4 == 0) else m_yellow, segments=14, rings=10)

    # 2. Main capsule hull + riveted seam rings + twin yellow stripes + vertical blue ribs
    add_tapered_capsule("Hull", m_hull)
    for idx, (r, z) in enumerate(((0.194, 0.365), (0.162, 0.410))):
        bh.add_torus(f"YellowBand_{idx}", r, 0.0115, (0, 0, z), m_yellow, major_seg=36, minor_seg=10)
    for sz, sr in ((0.145, 0.274), (0.285, 0.230)):
        bh.add_torus(f"SeamRing_{sz:.2f}", sr, 0.0038, (0, 0, sz), m_dark, major_seg=36, minor_seg=6)

    for k in range(8):
        ang = math.radians(k * 45 + 22.5)
        ca, sa = math.cos(ang), math.sin(ang)
        # Match capsule cone taper (r=0.255 at z=0.215 -> r=0.180 at z=0.390, leaning inward toward top)
        iso.add_cube(f"BlueRib_{k}", scale=(0.014, 0.014, 0.252), location=(ca * 0.242, sa * 0.242, 0.245), rotation=(0.0, -0.34, ang), mat=m_blue, bevel=0.002)
        for rz in (0.16, 0.24, 0.32):
            rr_b = 0.268 - (rz - 0.14) * 0.36
            bh.add_sphere(f"RibRiv_{k}_{rz:.2f}", 0.0042, (ca * (rr_b + 0.010), sa * (rr_b + 0.010), rz), m_hull, segments=6, rings=4)

    # Recessed armored porthole hatches (upper & lower tiers, pushed proudly outside hull slope)
    for k in range(6):
        ang = math.radians(k * 60 + 15)
        if abs(((math.degrees(ang) + 45 + 180) % 360) - 180) < 35:
            continue
        ca, sa = math.cos(ang), math.sin(ang)
        iso.add_cube(f"Hatch_{k}", scale=(0.018, 0.054, 0.064), location=(ca * 0.254, sa * 0.254, 0.22), rotation=(0.0, -0.34, ang), mat=m_dark, bevel=0.004)
        iso.add_cube(f"HatchIn_{k}", scale=(0.016, 0.036, 0.044), location=(ca * 0.260, sa * 0.260, 0.22), rotation=(0.0, -0.34, ang), mat=m_hull, bevel=0.002)

    # 3. Open recessed front cargo bay with warm equipment glow + real amber spill light
    bay_ang = math.radians(-45.0)
    bx, by = math.cos(bay_ang), math.sin(bay_ang)
    iso.add_cube("BayFrame", scale=(0.062, 0.118, 0.148), location=(bx * 0.236, by * 0.236, 0.145), rotation=(0.0, 0.24, bay_ang), mat=m_dark, bevel=0.005)
    iso.add_cube("BayInterior", scale=(0.040, 0.088, 0.114), location=(bx * 0.250, by * 0.250, 0.142), rotation=(0.0, 0.24, bay_ang), mat=m_bay_glow, bevel=0.002)
    iso.add_cube("BayCrate", scale=(0.024, 0.038, 0.032), location=(bx * 0.264, by * 0.264, 0.114), rotation=(0.0, 0.24, bay_ang), mat=m_green, bevel=0.002)
    bay_lt_d = bpy.data.lights.new("SeedBayLight", type="POINT")
    bay_lt_d.color = (1.0, 0.72, 0.14)
    bay_lt_d.energy = 0.28
    bay_lt_d.shadow_soft_size = 0.04
    bay_lt = bpy.data.objects.new("SeedBayLight", bay_lt_d)
    bay_lt.location = (bx * 0.30, by * 0.30, 0.125)
    iso.link_obj(bay_lt)

    # 4. Three splayed chevron landing ramps with red safety tip strips & edge curbs
    for r_idx, r_deg in enumerate((-45.0, 48.0, -138.0)):
        ang = math.radians(r_deg)
        dx, dy = math.cos(ang), math.sin(ang)
        px, py = -dy, dx
        ramp_len = 0.26 if r_idx == 0 else 0.31
        dist_mid = 0.235 + ramp_len * 0.48
        tilt = 0.28 if r_idx == 0 else 0.25
        iso.add_cube(f"Ramp_{r_idx}", scale=(ramp_len, 0.082, 0.014), location=(dx * dist_mid, dy * dist_mid, 0.042), rotation=(0.0, tilt, ang), mat=m_ramp, bevel=0.003)
        for side in (-1.0, 1.0):
            iso.add_cube(f"RampCurb_{r_idx}_{int(side)}", scale=(ramp_len, 0.008, 0.022), location=(dx * dist_mid + px * side * 0.040, dy * dist_mid + py * side * 0.040, 0.046), rotation=(0.0, tilt, ang), mat=m_dark, bevel=0.001)
        tip_d = 0.235 + ramp_len * 0.96
        iso.add_cube(f"RampTip_{r_idx}", scale=(0.022, 0.086, 0.016), location=(dx * tip_d, dy * tip_d, 0.009), rotation=(0.0, tilt, ang), mat=m_red, bevel=0.002)
        for s_idx in range(4):
            sd = 0.275 + s_idx * (ramp_len * 0.20)
            sz = 0.072 - s_idx * 0.016
            iso.add_cube(f"Tread_{r_idx}_{s_idx}", scale=(0.018, 0.068, 0.008), location=(dx * sd, dy * sd, sz), rotation=(0.0, tilt, ang), mat=m_dark, bevel=0.0)

    # 5. Top recessed hatch collar, hinged petal doors & concave parabolic silver comms dish
    bh.add_bolted_flange("TopHatch", 0.088, 0.028, (0, 0, 0.466), m_dark, m_hull, bolts=8)
    for k in range(3):
        ang = math.radians(k * 120 + 15)
        iso.add_cube(f"TopFin_{k}", scale=(0.046, 0.012, 0.040), location=(math.cos(ang) * 0.095, math.sin(ang) * 0.095, 0.472), rotation=(0.0, -0.35, ang), mat=m_hull, bevel=0.002)
    bh.add_cyl("DishMast", 0.009, 0.110, (-0.025, 0.032, 0.514), m_dark, vertices=10)
    bh.add_parabolic_dish(
        "CommsDish", radius=0.056, depth=0.018, thickness=0.007,
        location=(-0.022, 0.036, 0.568), rotation=(0.65, -0.42, 0.35),
        m_dish=m_hull, m_rim=m_dark, m_feed=m_dark, segs=20, rings=4,
    )

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out = OUT_DIR / "frame_000.png"
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)
    print(f"Rendered {out}", flush=True)


if __name__ == "__main__":
    build_seed_0()
