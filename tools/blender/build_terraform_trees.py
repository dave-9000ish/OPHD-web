#!/usr/bin/env python3
"""Hero-tier 2x HD Blender 4.0 builder for scientifically grounded early-terraforming trees & rocks.

Renders 8 progressive 256x256 slots per planet (mars, mercury, ganymede) onto a
TRANSPARENT ShadowCatcher plane ONLY (zero flat painted-on diamond grass squares!)
and packs them into assets/tsets_hd/terraform_props_<planet>.png (2048x256, <= 2048x2048).

Architectural scale (1 world unit ~= 26 m, calibrated against Agridome 0.48, Factory 0.34,
Transit Tube 0.144, Ore Truck 0.12):
  Slot 0: Pioneer crust & Dwarf Arctic Willow (Salix arctica) + ironstone boulders
  Slot 1: Dwarf Birch (Betula nana) & Krummholz Bristlecone Pines (Pinus longaeva)
  Slot 2: Early treeline stand: Bristlecone Pine & Siberian Larch (Larix gmelinii)
  Slot 3: Mixed sub-arctic woodland: Siberian Larch, Lodgepole Pine & Silver Birch (Betula pendula)
  Slot 4: Dense boreal taiga: Black/White Boreal Spruce (Picea mariana/glauca) & Siberian Larch
  Slot 5: Mature terraformed boreal forest: Spruce + Larch + Silver Birch canopy (80-90% Agridome h)
  Slot 6: Sculpted coastal basalt/ironstone rock outcrop + hardy shoreline sedge (Carex)
  Slot 7: Sculpted coastal basalt/ironstone rock outcrop variant + shoreline sedge
"""

from __future__ import annotations

import math
import random
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector
from PIL import Image

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))
TOOLS_DIR = SCRIPT_DIR.parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import iso_studio as iso
import bc3_style
import pack_sprite_sheet as pss

REPO_ROOT = SCRIPT_DIR.parent.parent
OUT_DIR = REPO_ROOT / "assets" / "tsets_hd"
TMP_DIR = REPO_ROOT / ".build" / "blender_frames" / "terraform_trees"
CYCLES_SAMPLES = 44

PLANET_PALS = {
    "mars": {
        "bark": (0.18, 0.11, 0.07),
        "birch_bark": (0.72, 0.69, 0.64),
        "spruce_d": (0.04, 0.14, 0.06),
        "spruce_l": (0.09, 0.24, 0.09),
        "larch_d": (0.13, 0.20, 0.06),
        "larch_l": (0.24, 0.34, 0.09),
        "birch_leaf": (0.26, 0.42, 0.11),
        "willow": (0.14, 0.22, 0.09),
        "rock": (0.34, 0.17, 0.10),
        "rock_wet": (0.16, 0.09, 0.06),
        "sedge": (0.18, 0.25, 0.09),
    },
    "mercury": {
        "bark": (0.16, 0.15, 0.14),
        "birch_bark": (0.64, 0.64, 0.66),
        "spruce_d": (0.06, 0.13, 0.09),
        "spruce_l": (0.12, 0.21, 0.14),
        "larch_d": (0.16, 0.19, 0.11),
        "larch_l": (0.26, 0.30, 0.17),
        "birch_leaf": (0.24, 0.34, 0.18),
        "willow": (0.15, 0.20, 0.13),
        "rock": (0.26, 0.25, 0.27),
        "rock_wet": (0.12, 0.12, 0.14),
        "sedge": (0.18, 0.22, 0.14),
    },
    "ganymede": {
        "bark": (0.15, 0.13, 0.14),
        "birch_bark": (0.72, 0.75, 0.78),
        "spruce_d": (0.04, 0.13, 0.11),
        "spruce_l": (0.09, 0.24, 0.20),
        "larch_d": (0.10, 0.19, 0.15),
        "larch_l": (0.18, 0.31, 0.24),
        "birch_leaf": (0.20, 0.36, 0.26),
        "willow": (0.12, 0.21, 0.16),
        "rock": (0.28, 0.29, 0.33),
        "rock_wet": (0.12, 0.14, 0.18),
        "sedge": (0.15, 0.24, 0.19),
    },
}


def _make_flat_mesh(name: str, bm: bmesh.types.BMesh, mat, location=(0, 0, 0), rotation=(0, 0, 0)):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = False
    obj = bpy.data.objects.new(name, mesh)
    obj.location = location
    obj.rotation_euler = rotation
    obj.data.materials.append(mat)
    iso.link_obj(obj)
    return obj


def _add_bough_wedge(bm: bmesh.types.BMesh, origin: Vector, yaw: float, pitch: float, length: float, width: float, thick: float) -> None:
    rot = Euler((pitch, 0.0, yaw), "XYZ").to_matrix().to_4x4()
    xf = Matrix.Translation(origin) @ rot
    pts = [
        Vector((0.0, 0.0, thick * 0.45)),
        Vector((-width * 0.52, length * 0.28, 0.0)),
        Vector((width * 0.52, length * 0.28, 0.0)),
        Vector((0.0, length, -thick * 0.32)),
        Vector((0.0, length * 0.22, -thick * 0.55)),
    ]
    vs = [bm.verts.new(xf @ p) for p in pts]
    bm.faces.new((vs[0], vs[1], vs[3]))
    bm.faces.new((vs[0], vs[3], vs[2]))
    bm.faces.new((vs[0], vs[2], vs[1]))
    bm.faces.new((vs[4], vs[3], vs[1]))
    bm.faces.new((vs[4], vs[2], vs[3]))
    bm.faces.new((vs[4], vs[1], vs[2]))


def _add_rock(name: str, x: float, y: float, rx: float, ry: float, rz: float, mat, rng: random.Random) -> None:
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
    # Deterministic low-frequency rock anisotropy so facets read as blocky stratified boulders
    ph1 = rng.uniform(0.0, math.tau)
    ph2 = rng.uniform(0.0, math.tau)
    for v in bm.verts:
        nx, ny, nz = v.co.x, v.co.y, v.co.z
        # Coherent angular lumpiness (no spiky single-vertex cones)
        lump = 0.88 + 0.14 * math.sin(nx * 2.7 + ph1) * math.cos(ny * 2.3 + ph2) + 0.08 * math.cos(nz * 3.1 + ph1)
        v.co.x = nx * rx * lump
        v.co.y = ny * ry * lump
        # Flat-bedded weathered top & slightly recessed underside so boulders sit firmly on shore
        z_shaped = nz
        if z_shaped > 0.48:
            z_shaped = 0.48 + (z_shaped - 0.48) * 0.34
        elif z_shaped < 0.0:
            z_shaped = z_shaped * 0.25
        v.co.z = max(0.0, z_shaped * rz * lump)
    _make_flat_mesh(name, bm, mat, location=(x, y, 0.0), rotation=(0.0, 0.0, rng.uniform(0, math.tau)))


def _add_conifer(name: str, x: float, y: float, h: float, r: float, m_trunk, m_dark, m_lit, tiers: int, rng: random.Random, tilt: float = 0.0) -> None:
    bm_t = bmesh.new()
    bmesh.ops.create_cone(
        bm_t, cap_ends=True, cap_tris=True, segments=6,
        radius1=r * 0.19, radius2=r * 0.05, depth=h * 0.78,
        matrix=Matrix.Translation((0.0, 0.0, h * 0.39)),
    )
    _make_flat_mesh(f"{name}_Tr", bm_t, m_trunk, location=(x, y, 0.0), rotation=(tilt, tilt * 0.5, 0.0))

    bm_d, bm_l = bmesh.new(), bmesh.new()
    for ti in range(tiers):
        zf = 0.18 + (ti / max(1, tiers - 1)) * 0.78
        tier_r = r * (1.14 - (zf - 0.16) * 0.94)
        cnt = 6 if ti < tiers // 2 else (5 if ti < tiers - 1 else 4)
        base_yaw = rng.uniform(0.0, math.tau)
        for bi in range(cnt):
            yaw = base_yaw + (bi / cnt) * math.tau + rng.uniform(-0.28, 0.28)
            pitch = rng.uniform(-0.34, -0.04) + ti * 0.038
            blen = max(0.02, tier_r * rng.uniform(0.76, 1.24))
            bw = blen * rng.uniform(0.48, 0.74)
            bt = blen * rng.uniform(0.24, 0.38)
            orig = Vector((0.0, 0.0, h * (zf + rng.uniform(-0.03, 0.03))))
            _add_bough_wedge(bm_l if (bi % 2 == 0 and ti >= 2) else bm_d, orig, yaw, pitch, blen, bw, bt)

    # Sharp apical spire
    _add_bough_wedge(bm_l, Vector((0.0, 0.0, h * 0.88)), rng.uniform(0, math.tau), 1.38, h * 0.20, r * 0.26, r * 0.22)
    _make_flat_mesh(f"{name}_Nd", bm_d, m_dark, location=(x, y, 0.0), rotation=(tilt, tilt * 0.5, 0.0))
    _make_flat_mesh(f"{name}_Nl", bm_l, m_lit, location=(x, y, 0.0), rotation=(tilt, tilt * 0.5, 0.0))


def _add_silver_birch(name: str, x: float, y: float, h: float, r: float, m_birch, m_leaf, m_alt, rng: random.Random) -> None:
    bm_t = bmesh.new()
    bmesh.ops.create_cone(
        bm_t, cap_ends=True, cap_tris=True, segments=6,
        radius1=r * 0.14, radius2=r * 0.05, depth=h * 0.72,
        matrix=Matrix.Translation((0.0, 0.0, h * 0.36)),
    )
    _make_flat_mesh(f"{name}_BTr", bm_t, m_birch, location=(x, y, 0.0))

    bm_l, bm_a = bmesh.new(), bmesh.new()
    # Airy broad-crown faceted leaf clusters
    for ci in range(18):
        ang = rng.uniform(0.0, math.tau)
        dist = rng.uniform(0.0, r * 0.72)
        cz = h * rng.uniform(0.46, 0.94)
        _add_bough_wedge(
            bm_l if ci % 3 != 0 else bm_a,
            Vector((math.cos(ang) * dist * 0.45, math.sin(ang) * dist * 0.45, cz)),
            ang,
            rng.uniform(-0.18, 0.68),
            r * rng.uniform(0.46, 0.85),
            r * rng.uniform(0.38, 0.62),
            r * rng.uniform(0.28, 0.46),
        )
    _make_flat_mesh(f"{name}_BLf", bm_l, m_leaf, location=(x, y, 0.0))
    _make_flat_mesh(f"{name}_BLa", bm_a, m_alt, location=(x, y, 0.0))


def _add_shrub(name: str, x: float, y: float, radius: float, height: float, m_stem, m_leaf, rng: random.Random) -> None:
    bm_s = bmesh.new()
    for _ in range(3):
        bmesh.ops.create_cone(
            bm_s, cap_ends=True, segments=5, radius1=radius * 0.08, radius2=radius * 0.03,
            depth=height * 0.65,
            matrix=Matrix.Translation((rng.uniform(-0.01, 0.01), rng.uniform(-0.01, 0.01), height * 0.28)) @ Euler((rng.uniform(-0.4, 0.4), rng.uniform(-0.4, 0.4), 0.0)).to_matrix().to_4x4(),
        )
    _make_flat_mesh(f"{name}_St", bm_s, m_stem, location=(x, y, 0.0))
    bm_l = bmesh.new()
    for _ in range(16):
        ang = rng.uniform(0.0, math.tau)
        d = rng.uniform(0.0, radius * 0.52)
        _add_bough_wedge(
            bm_l,
            Vector((math.cos(ang) * d, math.sin(ang) * d, rng.uniform(0.008, height * 0.62))),
            rng.uniform(0.0, math.tau),
            rng.uniform(-0.18, 0.72),
            radius * rng.uniform(0.45, 0.88),
            radius * rng.uniform(0.32, 0.56),
            height * rng.uniform(0.26, 0.48),
        )
    _make_flat_mesh(f"{name}_Lf", bm_l, m_leaf, location=(x, y, 0.0))


def _add_sedge_tuft(name: str, x: float, y: float, radius: float, h: float, mat, rng: random.Random) -> None:
    bm = bmesh.new()
    for _ in range(18):
        ang = rng.uniform(0.0, math.tau)
        d = rng.uniform(0.0, radius)
        _add_bough_wedge(
            bm,
            Vector((math.cos(ang) * d, math.sin(ang) * d, 0.0)),
            rng.uniform(0.0, math.tau),
            rng.uniform(0.82, 1.35),
            h * rng.uniform(0.75, 1.25),
            0.012,
            0.008,
        )
    _make_flat_mesh(name, bm, mat, location=(x, y, 0.0))


def _make_mats(planet: str) -> dict:
    p = PLANET_PALS[planet]
    return {
        "bark": iso.make_metal_material("m_tr_bark", p["bark"], metallic=0.0, roughness=0.92, noise_scale=52.0, bump_strength=0.28, color_var=0.18, dust_factor=0.06),
        "birch": iso.make_metal_material("m_tr_birch", p["birch_bark"], metallic=0.0, roughness=0.80, noise_scale=44.0, bump_strength=0.18, color_var=0.18, dust_factor=0.02),
        "spruce_d": iso.make_metal_material("m_tr_spd", p["spruce_d"], metallic=0.0, roughness=0.86, noise_scale=64.0, bump_strength=0.24, color_var=0.20, dust_factor=0.04),
        "spruce_l": iso.make_metal_material("m_tr_spl", p["spruce_l"], metallic=0.0, roughness=0.80, noise_scale=64.0, bump_strength=0.22, color_var=0.18, dust_factor=0.02),
        "larch_d": iso.make_metal_material("m_tr_lrd", p["larch_d"], metallic=0.0, roughness=0.84, noise_scale=64.0, bump_strength=0.22, color_var=0.20, dust_factor=0.02),
        "larch_l": iso.make_metal_material("m_tr_lrl", p["larch_l"], metallic=0.0, roughness=0.78, noise_scale=64.0, bump_strength=0.20, color_var=0.18, dust_factor=0.02),
        "birch_lf": iso.make_metal_material("m_tr_blf", p["birch_leaf"], metallic=0.0, roughness=0.76, noise_scale=58.0, bump_strength=0.18, color_var=0.20, dust_factor=0.0),
        "willow": iso.make_metal_material("m_tr_wil", p["willow"], metallic=0.0, roughness=0.86, noise_scale=60.0, bump_strength=0.22, color_var=0.20, dust_factor=0.04),
        "rock": iso.make_metal_material("m_tr_rock", p["rock"], metallic=0.04, roughness=0.88, noise_scale=46.0, bump_strength=0.34, color_var=0.24, dust_factor=0.10),
        "rock_wet": iso.make_metal_material("m_tr_rwet", p["rock_wet"], metallic=0.08, roughness=0.46, noise_scale=50.0, bump_strength=0.30, color_var=0.20, dust_factor=0.0),
        "sedge": iso.make_metal_material("m_tr_sdg", p["sedge"], metallic=0.0, roughness=0.82, noise_scale=64.0, bump_strength=0.18, color_var=0.18, dust_factor=0.04),
    }


def _place_points(count: int, min_r: float, max_r: float, rng: random.Random) -> list[tuple[float, float]]:
    pts = []
    for _ in range(count * 30):
        if len(pts) >= count:
            break
        u = rng.uniform(-0.34, 0.34)
        v = rng.uniform(-0.34, 0.34)
        # Keep nicely inside the isometric diamond footprint
        if abs(u) + abs(v) > 0.44:
            continue
        ok = True
        for px, py in pts:
            if math.hypot(u - px, v - py) < min_r:
                ok = False
                break
        if ok:
            pts.append((u, v))
    return pts


def _build_slot(slot: int, planet: str, raw_out: Path) -> None:
    iso.clear_scene()
    iso.verify_projection()
    scene = bpy.context.scene
    iso.setup_iso_studio(scene, render_size=512, samples=CYCLES_SAMPLES)
    mats = _make_mats(planet)
    rng = random.Random(2100 + slot * 97 + (0 if planet == "mars" else (11 if planet == "mercury" else 23)))

    if slot == 0:
        # Pioneer crust & Dwarf Arctic Willow (Salix arctica) + low flat-bedded ironstone boulders
        for i, (x, y) in enumerate(_place_points(3, 0.14, 0.34, rng)):
            _add_rock(f"Rock_{i}", x, y, rng.uniform(0.060, 0.095), rng.uniform(0.050, 0.080), rng.uniform(0.032, 0.054), mats["rock"], rng)
        for i, (x, y) in enumerate(_place_points(5, 0.10, 0.32, rng)):
            _add_shrub(f"Willow_{i}", x, y, rng.uniform(0.060, 0.095), rng.uniform(0.055, 0.105), mats["bark"], mats["willow"], rng)
    elif slot == 1:
        # Dwarf Birch (Betula nana) & Krummholz Bristlecone Pines (Pinus longaeva)
        for i, (x, y) in enumerate(_place_points(2, 0.16, 0.34, rng)):
            _add_rock(f"Rock_{i}", x, y, rng.uniform(0.056, 0.088), rng.uniform(0.048, 0.075), rng.uniform(0.028, 0.048), mats["rock"], rng)
        for i, (x, y) in enumerate(_place_points(5, 0.12, 0.32, rng)):
            if i < 3:
                th = rng.uniform(0.13, 0.20)
                _add_conifer(f"Krumm_{i}", x, y, th, th * 0.44, mats["bark"], mats["spruce_d"], mats["spruce_l"], 5, rng, tilt=rng.uniform(-0.14, 0.14))
            else:
                _add_shrub(f"DBirch_{i}", x, y, rng.uniform(0.070, 0.105), rng.uniform(0.085, 0.130), mats["bark"], mats["larch_l"], rng)
    elif slot == 2:
        # Early treeline stand: Bristlecone Pine & Siberian Larch (h = 0.20-0.30)
        for i, (x, y) in enumerate(_place_points(6, 0.13, 0.34, rng)):
            th = rng.uniform(0.20, 0.30)
            if i % 2 == 0:
                _add_conifer(f"BPine_{i}", x, y, th, th * 0.38, mats["bark"], mats["spruce_d"], mats["spruce_l"], 7, rng)
            else:
                _add_conifer(f"Larch_{i}", x, y, th, th * 0.36, mats["bark"], mats["larch_d"], mats["larch_l"], 7, rng)
        for i, (x, y) in enumerate(_place_points(2, 0.14, 0.30, rng)):
            _add_shrub(f"Und_{i}", x, y, 0.065, 0.070, mats["bark"], mats["willow"], rng)
    elif slot == 3:
        # Mixed sub-arctic woodland: Siberian Larch, Lodgepole Pine & Pioneer Silver Birch (h = 0.24-0.35)
        for i, (x, y) in enumerate(_place_points(8, 0.12, 0.36, rng)):
            th = rng.uniform(0.24, 0.35)
            if i in (1, 4):
                _add_silver_birch(f"Birch_{i}", x, y, th * 0.96, th * 0.38, mats["birch"], mats["birch_lf"], mats["larch_l"], rng)
            elif i % 2 == 0:
                _add_conifer(f"Pine_{i}", x, y, th, th * 0.36, mats["bark"], mats["spruce_d"], mats["spruce_l"], 8, rng)
            else:
                _add_conifer(f"Larch_{i}", x, y, th, th * 0.36, mats["bark"], mats["larch_d"], mats["larch_l"], 8, rng)
    elif slot == 4:
        # Dense boreal taiga: Black/White Boreal Spruce & Siberian Larch (h = 0.28-0.40)
        for i, (x, y) in enumerate(_place_points(11, 0.11, 0.38, rng)):
            th = rng.uniform(0.28, 0.40)
            if i % 3 == 0:
                _add_conifer(f"Larch_{i}", x, y, th, th * 0.36, mats["bark"], mats["larch_d"], mats["larch_l"], 9, rng)
            else:
                _add_conifer(f"Spruce_{i}", x, y, th, th * 0.38, mats["bark"], mats["spruce_d"], mats["spruce_l"], 9, rng)
    elif slot == 5:
        # Mature terraformed boreal forest: Spruce + Larch + Silver Birch canopy (h = 0.30-0.44)
        for i, (x, y) in enumerate(_place_points(14, 0.10, 0.40, rng)):
            th = rng.uniform(0.30, 0.44)
            if i in (2, 7, 11):
                _add_silver_birch(f"Birch_{i}", x, y, th * 0.95, th * 0.38, mats["birch"], mats["birch_lf"], mats["larch_l"], rng)
            elif i % 3 == 0:
                _add_conifer(f"Larch_{i}", x, y, th, th * 0.36, mats["bark"], mats["larch_d"], mats["larch_l"], 9, rng)
            else:
                _add_conifer(f"Spruce_{i}", x, y, th, th * 0.38, mats["bark"], mats["spruce_d"], mats["spruce_l"], 10, rng)
    else:
        # Slots 6-7: Low, weathered flat-bedded coastal basalt/ironstone boulders + cobbles + sedge
        main_pts = _place_points(4, 0.14, 0.32, rng)
        for i, (x, y) in enumerate(main_pts):
            _add_rock(
                f"CoastRock_{i}", x, y,
                rng.uniform(0.085, 0.140), rng.uniform(0.068, 0.118), rng.uniform(0.040, 0.076),
                mats["rock"] if i % 2 == 0 else mats["rock_wet"], rng,
            )
        # Surrounding low shore cobbles & scree stones
        for i, (x, y) in enumerate(_place_points(6, 0.08, 0.34, rng)):
            _add_rock(
                f"Cobble_{i}", x, y,
                rng.uniform(0.036, 0.062), rng.uniform(0.030, 0.052), rng.uniform(0.020, 0.038),
                mats["rock_wet"] if i % 2 == 0 else mats["rock"], rng,
            )
        for i, (x, y) in enumerate(_place_points(4, 0.12, 0.32, rng)):
            _add_sedge_tuft(f"Sedge_{i}", x, y, rng.uniform(0.042, 0.068), rng.uniform(0.048, 0.080), mats["sedge"], rng)

    raw_out.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(raw_out)
    bpy.ops.render.render(write_still=True)


def render_planet(planet: str) -> None:
    sheet = Image.new("RGBA", (8 * 256, 256), (0, 0, 0, 0))
    raw_tmp = TMP_DIR / f"{planet}_raw.png"
    for slot in range(8):
        _build_slot(slot, planet, raw_tmp)
        im = Image.open(raw_tmp).convert("RGBA")
        small = im.convert("RGBa").resize((256, 256), Image.Resampling.LANCZOS).convert("RGBA")
        styled = bc3_style.stylize_bc3_frame(small)
        refined = pss.refine_shadows(styled, shadow_scale=0.68, edge_fade_px=14)
        px = refined.load()
        for y in range(256):
            for x in range(256):
                if px[x, y][3] < 6 or x == 0 or y == 0 or x == 255 or y == 255:
                    px[x, y] = (0, 0, 0, 0)
        sheet.paste(refined, (slot * 256, 0))
    raw_tmp.unlink(missing_ok=True)
    q = sheet.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    out_p = OUT_DIR / f"terraform_props_{planet}.png"
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    q.save(out_p, "PNG", optimize=True)
    print(f"Saved {out_p} ({q.size[0]}x{q.size[1]}, {out_p.stat().st_size // 1024} KiB)", flush=True)


def build_all() -> None:
    for planet in ("mars", "mercury", "ganymede"):
        render_planet(planet)


if __name__ == "__main__":
    build_all()
