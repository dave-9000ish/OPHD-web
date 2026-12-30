"""Render 10 hard sci-fi isometric terraforming micro-props in Blender 4.0.2 Cycles.

Outputs:
  OPHD/assets/tsets_hd/terraform_props.png (640x64 RGBA = 10 sprites of 64x64)
  Slots:
    0-1: Shoreline dark olive sedge & wet basalt cobbles
    2-3: Fractured Mars iron-sienna basalt outcrops & lichen scrub
    4-5: Stunted boreal conifer shelterbelt (spiky flat-shaded needle shards)
    6-7: Dense mature taiga stand (jagged dark spruce cluster + undergrowth + rocks)
    8-9: Industrial floating ocean hydro-telemetry buoys
"""

import math
import random
import tempfile
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector
from PIL import Image, ImageFilter

REPO = Path(__file__).resolve().parent.parent


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def make_mat(name, color, roughness=0.84, metallic=0.0, bump_strength=0.28):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic

    tex = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 32.0
    noise.inputs["Detail"].default_value = 8.0
    noise.inputs["Roughness"].default_value = 0.72
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = bump_strength
    bump.inputs["Distance"].default_value = 0.04

    nt.links.new(tex.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def setup_cam_and_lights(scene, ortho_scale=2.3, target_z=0.18):
    cam_data = bpy.data.cameras.new("Cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = ortho_scale
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    rot_e = Euler((math.radians(60.0), 0.0, math.radians(45.0)), "XYZ")
    cam.rotation_euler = rot_e
    fwd = rot_e.to_matrix() @ Vector((0.0, 0.0, -1.0))
    cam.location = Vector((0.0, 0.0, target_z)) - fwd * 10.0
    scene.camera = cam

    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        # Low cool ambient so shadows stay deep and crisp like OPHD structures
        bg.inputs["Color"].default_value = (0.10, 0.13, 0.17, 1.0)
        bg.inputs["Strength"].default_value = 0.42

    # Crisp oblique top-right key sun matching build_terrain_tilesets.py
    key = bpy.data.lights.new("Key", type="SUN")
    key.energy = 4.2
    key.angle = math.radians(3.5)
    key.color = (1.0, 0.94, 0.85)
    kobj = bpy.data.objects.new("Key", key)
    kobj.rotation_euler = Euler((math.radians(46.0), math.radians(-16.0), math.radians(-58.0)), "XYZ")
    scene.collection.objects.link(kobj)

    fill = bpy.data.lights.new("Fill", type="SUN")
    fill.energy = 0.38
    fill.angle = math.radians(28.0)
    fill.color = (0.58, 0.72, 0.90)
    fobj = bpy.data.objects.new("Fill", fill)
    fobj.rotation_euler = Euler((math.radians(62.0), math.radians(10.0), math.radians(135.0)), "XYZ")
    scene.collection.objects.link(fobj)

    bpy.ops.mesh.primitive_plane_add(size=6.0, location=(0, 0, 0))
    plane = bpy.context.active_object
    plane.is_shadow_catcher = True

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = False
    scene.render.resolution_x = 256
    scene.render.resolution_y = 256
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "High Contrast"


def make_flat_mesh(name, bm, mat, location=(0, 0, 0), rotation=(0, 0, 0)):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = False
    obj = bpy.data.objects.new(name, mesh)
    obj.location = location
    obj.rotation_euler = rotation
    obj.data.materials.append(mat)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def add_jagged_rock(name, x, y, rx, ry, rz, mat, rng):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=1.0)
    for v in bm.verts:
        jitter = 0.62 + rng.random() * 0.68
        v.co.x *= rx * jitter
        v.co.y *= ry * jitter
        v.co.z = max(-0.04, v.co.z * rz * (0.68 + rng.random() * 0.60))
    return make_flat_mesh(name, bm, mat, location=(x, y, 0.0))


def add_spiky_bough_shard(bm, origin, yaw, pitch, length, width, thick):
    """Add a sharp flat-shaded irregular conifer bough wedge into bmesh."""
    rot = Euler((pitch, 0.0, yaw), "XYZ").to_matrix().to_4x4()
    xform = Matrix.Translation(origin) @ rot
    pts = [
        Vector((0.0, 0.0, thick * 0.45)),
        Vector((-width * 0.5, length * 0.25, 0.0)),
        Vector((width * 0.5, length * 0.25, 0.0)),
        Vector((0.0, length, -thick * 0.35)),
        Vector((0.0, length * 0.20, -thick * 0.55)),
    ]
    vs = [bm.verts.new(xform @ p) for p in pts]
    bm.faces.new((vs[0], vs[1], vs[3]))
    bm.faces.new((vs[0], vs[3], vs[2]))
    bm.faces.new((vs[0], vs[2], vs[1]))
    bm.faces.new((vs[4], vs[3], vs[1]))
    bm.faces.new((vs[4], vs[2], vs[3]))
    bm.faces.new((vs[4], vs[1], vs[2]))


def add_boreal_conifer(name, x, y, h, r, m_trunk, m_needle_dark, m_needle_lit, rng):
    # Rugged dark trunk
    bm_t = bmesh.new()
    bmesh.ops.create_cone(
        bm_t,
        cap_ends=True,
        cap_tris=True,
        segments=5,
        radius1=r * 0.20,
        radius2=r * 0.05,
        depth=h * 0.78,
        matrix=Matrix.Translation((0, 0, h * 0.39)),
    )
    make_flat_mesh(f"{name}_trunk", bm_t, m_trunk, location=(x, y, 0.0))

    bm_d = bmesh.new()
    bm_l = bmesh.new()
    # 36-44 irregular tilted jagged needle-bough shards in ragged spiral whorls
    tiers = 8
    for ti in range(tiers):
        zf = 0.20 + (ti / (tiers - 1)) * 0.78
        tier_r = r * (1.12 - (zf - 0.16) * 0.96)
        count = 6 if ti < 4 else (5 if ti < 6 else 4)
        base_yaw = rng.uniform(0.0, math.tau)
        for bi in range(count):
            yaw = base_yaw + (bi / count) * math.tau + rng.uniform(-0.28, 0.28)
            pitch = rng.uniform(-0.34, -0.05) + (ti * 0.04)
            blen = max(0.05, tier_r * rng.uniform(0.75, 1.28))
            bw = blen * rng.uniform(0.45, 0.72)
            bt = blen * rng.uniform(0.24, 0.38)
            orig = Vector((0.0, 0.0, h * (zf + rng.uniform(-0.04, 0.04))))
            target_bm = bm_l if (bi % 3 == 0 and ti >= 2) else bm_d
            add_spiky_bough_shard(target_bm, orig, yaw, pitch, blen, bw, bt)

    # Sharp jagged apical tip
    add_spiky_bough_shard(bm_l, Vector((0, 0, h * 0.88)), rng.uniform(0, math.tau), 1.38, h * 0.22, r * 0.24, r * 0.20)
    make_flat_mesh(f"{name}_needles_d", bm_d, m_needle_dark, location=(x, y, 0.0))
    make_flat_mesh(f"{name}_needles_l", bm_l, m_needle_lit, location=(x, y, 0.0))


def add_scrub_cluster(name, x, y, radius, height, mat, rng):
    bm = bmesh.new()
    for _ in range(18):
        ang = rng.uniform(0.0, math.tau)
        dist = rng.uniform(0.0, radius * 0.75)
        ox, oy = math.cos(ang) * dist, math.sin(ang) * dist
        oz = rng.uniform(0.0, height * 0.45)
        add_spiky_bough_shard(
            bm,
            Vector((ox, oy, oz)),
            rng.uniform(0.0, math.tau),
            rng.uniform(-0.15, 0.70),
            rng.uniform(radius * 0.35, radius * 0.75),
            rng.uniform(radius * 0.25, radius * 0.45),
            rng.uniform(height * 0.22, height * 0.42),
        )
    make_flat_mesh(name, bm, mat, location=(x, y, 0.0))


def add_buoy(slot, rng):
    m_ring = make_mat("BuoyRing", (0.12, 0.14, 0.16), roughness=0.58, metallic=0.65, bump_strength=0.14)
    m_steel = make_mat("BuoySteel", (0.38, 0.42, 0.46), roughness=0.45, metallic=0.72, bump_strength=0.08)
    m_accent = make_mat(
        "BuoyAccent",
        (0.58, 0.28, 0.07) if slot == 8 else (0.58, 0.62, 0.64),
        roughness=0.52,
        metallic=0.22,
        bump_strength=0.06,
    )
    m_mast = make_mat("BuoyMast", (0.20, 0.22, 0.24), roughness=0.42, metallic=0.85, bump_strength=0.04)

    # Octagonal industrial float hull
    bm_r = bmesh.new()
    bmesh.ops.create_cone(bm_r, cap_ends=True, segments=8, radius1=0.22, radius2=0.19, depth=0.10, matrix=Matrix.Translation((0, 0, 0.05)))
    make_flat_mesh("FloatRing", bm_r, m_ring)

    # Hazard collar / sensor base
    bm_a = bmesh.new()
    bmesh.ops.create_cone(bm_a, cap_ends=True, segments=8, radius1=0.15, radius2=0.12, depth=0.09, matrix=Matrix.Translation((0, 0, 0.14)))
    make_flat_mesh("Collar", bm_a, m_accent)

    # Lattice/sensor housing tower
    bm_s = bmesh.new()
    bmesh.ops.create_cone(bm_s, cap_ends=True, segments=6, radius1=0.09, radius2=0.07, depth=0.18, matrix=Matrix.Translation((0, 0, 0.27)))
    make_flat_mesh("Housing", bm_s, m_steel)

    # Tiny upper telemetry mast + strobe cap
    bm_m = bmesh.new()
    bmesh.ops.create_cone(bm_m, cap_ends=True, segments=5, radius1=0.018, radius2=0.010, depth=0.22, matrix=Matrix.Translation((0, 0, 0.45)))
    make_flat_mesh("Mast", bm_m, m_mast)
    setup_cam_and_lights(bpy.context.scene, ortho_scale=1.95, target_z=0.22)


def build_variant(slot, out_tmp: Path):
    clear_scene()
    scene = bpy.context.scene
    rng = random.Random(760 + slot * 53)

    m_trunk = make_mat("Trunk", (0.14, 0.09, 0.06), roughness=0.92, bump_strength=0.35)
    m_sedge_a = make_mat("SedgeA", (0.10, 0.13, 0.05), roughness=0.80, bump_strength=0.20)
    m_sedge_b = make_mat("SedgeB", (0.17, 0.15, 0.08), roughness=0.84, bump_strength=0.22)
    m_wet_rock = make_mat("WetRock", (0.09, 0.07, 0.06), roughness=0.45, metallic=0.05, bump_strength=0.36)
    m_mars_rock = make_mat("MarsRock", (0.24, 0.13, 0.08), roughness=0.88, bump_strength=0.38)
    m_lichen = make_mat("Lichen", (0.06, 0.10, 0.04), roughness=0.86, bump_strength=0.30)
    m_pine_d = make_mat("PineDark", (0.03, 0.07, 0.03), roughness=0.84, bump_strength=0.30)
    m_pine_l = make_mat("PineLit", (0.08, 0.13, 0.05), roughness=0.78, bump_strength=0.26)
    m_pine_alt = make_mat("PineAlt", (0.05, 0.09, 0.04), roughness=0.82, bump_strength=0.28)

    if slot in (0, 1):
        # Compact shoreline sedge & dark wet basalt cobbles (~7-10px tall)
        for i in range(4):
            ang = rng.uniform(0.0, math.tau)
            dist = rng.uniform(0.05, 0.34)
            add_jagged_rock(f"Cobble_{i}", math.cos(ang) * dist, math.sin(ang) * dist, rng.uniform(0.09, 0.16), rng.uniform(0.08, 0.14), rng.uniform(0.06, 0.11), m_wet_rock, rng)
        bm_a, bm_b = bmesh.new(), bmesh.new()
        for i in range(48):
            ang = rng.uniform(0.0, math.tau)
            dist = rng.uniform(0.02, 0.42)
            ox, oy = math.cos(ang) * dist, math.sin(ang) * dist
            blen = rng.uniform(0.16, 0.32)
            add_spiky_bough_shard(
                bm_a if i % 3 != 0 else bm_b,
                Vector((ox, oy, 0.0)),
                rng.uniform(0.0, math.tau),
                rng.uniform(0.78, 1.32),
                blen,
                0.026,
                0.018,
            )
        make_flat_mesh("SedgeA", bm_a, m_sedge_a)
        make_flat_mesh("SedgeB", bm_b, m_sedge_b)
        setup_cam_and_lights(scene, ortho_scale=2.05, target_z=0.12)
    elif slot in (2, 3):
        # Fractured Mars basalt outcrops & low dark tundra lichen
        for i in range(5 + slot % 2):
            ox = rng.uniform(-0.42, 0.42)
            oy = rng.uniform(-0.36, 0.36)
            add_jagged_rock(
                f"Rock_{i}",
                ox,
                oy,
                rng.uniform(0.10, 0.22),
                rng.uniform(0.08, 0.18),
                rng.uniform(0.10, 0.24),
                m_mars_rock,
                rng,
            )
        for i in range(4):
            ox = rng.uniform(-0.44, 0.44)
            oy = rng.uniform(-0.40, 0.40)
            add_scrub_cluster(f"Lichen_{i}", ox, oy, rng.uniform(0.14, 0.22), rng.uniform(0.08, 0.14), m_lichen, rng)
        setup_cam_and_lights(scene, ortho_scale=2.15, target_z=0.12)
    elif slot in (4, 5):
        # Stunted boreal conifer shelterbelt (7-9 small jagged pines, ~1/4 Agridome height)
        count = 7 if slot == 4 else 9
        for i in range(count):
            ang = (i / count) * math.tau + rng.uniform(-0.35, 0.35)
            dist = rng.uniform(0.08, 0.56) if i > 0 else rng.uniform(0.0, 0.14)
            tx, ty = math.cos(ang) * dist, math.sin(ang) * dist
            th = rng.uniform(0.32, 0.52)
            tr = th * rng.uniform(0.32, 0.42)
            add_boreal_conifer(f"Pine_{i}", tx, ty, th, tr, m_trunk, m_pine_d if i % 2 == 0 else m_pine_alt, m_pine_l, rng)
        add_jagged_rock("BaseRock", rng.uniform(-0.45, 0.45), rng.uniform(-0.40, 0.40), 0.12, 0.10, 0.08, m_mars_rock, rng)
        setup_cam_and_lights(scene, ortho_scale=2.45, target_z=0.20)
    elif slot in (6, 7):
        # Dense mature taiga stand (11-14 varied spiky conifers + undergrowth + rocks)
        count = 11 if slot == 6 else 14
        for i in range(count):
            ang = (i / count) * math.tau + rng.uniform(-0.32, 0.32)
            dist = rng.uniform(0.06, 0.68) if i > 1 else rng.uniform(0.0, 0.20)
            tx, ty = math.cos(ang) * dist, math.sin(ang) * dist
            th = rng.uniform(0.34, 0.62)
            tr = th * rng.uniform(0.32, 0.44)
            add_boreal_conifer(f"Taiga_{i}", tx, ty, th, tr, m_trunk, m_pine_d if i % 2 == 0 else m_pine_alt, m_pine_l, rng)
        for i in range(3):
            add_scrub_cluster(f"Under_{i}", rng.uniform(-0.48, 0.48), rng.uniform(-0.44, 0.44), 0.20, 0.12, m_lichen, rng)
        for i in range(2):
            add_jagged_rock(f"Rock_{i}", rng.uniform(-0.52, 0.52), rng.uniform(-0.48, 0.48), 0.12, 0.10, 0.09, m_mars_rock, rng)
        setup_cam_and_lights(scene, ortho_scale=2.55, target_z=0.22)
    else:
        add_buoy(slot, rng)

    out_path = out_tmp / f"prop_{slot}.png"
    scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    return out_path


def main():
    sheet = Image.new("RGBA", (10 * 64, 64), (0, 0, 0, 0))
    with tempfile.TemporaryDirectory(prefix="ophd_props_") as tmp:
        out_tmp = Path(tmp)
        for slot in range(10):
            p = build_variant(slot, out_tmp)
            im = Image.open(p).convert("RGBA").resize((64, 64), Image.Resampling.LANCZOS)
            # Subtle crispness pass matching OPHD pre-rendered sprite sharpness
            r, g, b, a = im.split()
            rgb = Image.merge("RGB", (r, g, b)).filter(ImageFilter.UnsharpMask(radius=0.8, percent=115, threshold=2))
            r2, g2, b2 = rgb.split()
            im = Image.merge("RGBA", (r2, g2, b2, a))
            sheet.alpha_composite(im, (slot * 64, 0))
    out_sheet = REPO / "assets/tsets_hd/terraform_props.png"
    sheet.save(out_sheet, "PNG", optimize=True)
    print(f"Saved {out_sheet} ({sheet.size}, {out_sheet.stat().st_size // 1024} KiB)")


if __name__ == "__main__":
    main()
