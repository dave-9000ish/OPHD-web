#!/usr/bin/env python3
"""Reusable calibrated 128x55 isometric Blender 4.0 studio rig for OutpostHD.

Locks camera elevation, orthographic scale, ground-diamond anchor, upper-right
directional sunlight, matte gritty 90s sci-fi materials, and pixel-flush
standard tube stubs to OutpostHD's exact DetailMap.cpp geometry:
  TileSize       = {128, 55}
  TileDrawSize   = {128, 64}
  TileDrawOffset = {64, 9}
  Structure tile = 128x128 with anchorx=0, anchory=64
"""

from __future__ import annotations

import math
import os

import bpy
from mathutils import Vector

TILE_W = 128.0
TILE_H = 55.0
SPRITE_H = 128.0

ORTHO_SCALE = math.sqrt(2.0)
AZIMUTH_RAD = math.radians(-45.0)
ELEVATION_RAD = math.asin(TILE_H / TILE_W)  # ~25.4478 deg
# Ground diamond center (0, 0, 0) maps to (64.0, 100.5) inside 128x128:
# top=(64, 73), bottom=(64, 128), left=(0, 100.5), right=(128, 100.5)
GROUND_CENTER_Y_128 = 100.5
TARGET_Z = (((GROUND_CENTER_Y_128 - 64.0) / SPRITE_H) * ORTHO_SCALE) / math.cos(ELEVATION_RAD)

# Standard tube stub cross-section calibrated against data/structures/tubes.png
TUBE_RADIUS = 0.072
TUBE_CENTER_Z = 0.008
TUBE_FLANGE_RADIUS = 0.080
TUBE_FLANGE_DEPTH = 0.024


def camera_basis() -> tuple[Vector, Vector, Vector, Vector]:
    """Return (target, right, up, forward) vectors for the calibrated iso camera."""
    ca, sa = math.cos(AZIMUTH_RAD), math.sin(AZIMUTH_RAD)
    ce, se = math.cos(ELEVATION_RAD), math.sin(ELEVATION_RAD)
    target = Vector((0.0, 0.0, TARGET_Z))
    forward = Vector((-ce * ca, -ce * sa, -se))
    right = Vector((-sa, ca, 0.0))
    up = Vector((-se * ca, -se * sa, ce))
    return target, right, up, forward


def world_to_pixel(x: float, y: float, z: float = 0.0, size: int = 256) -> tuple[float, float]:
    """Project a 3D world point in the 1x1 tile space to exact size x size sprite pixels."""
    target, right, up, _ = camera_basis()
    rel = Vector((x, y, z)) - target
    half = size * 0.5
    px_per_unit = float(size) / ORTHO_SCALE
    px = half + rel.dot(right) * px_per_unit
    py = half - rel.dot(up) * px_per_unit
    return px, py


def world_to_pixel_128(x: float, y: float, z: float = 0.0) -> tuple[float, float]:
    """Project a 3D world point in the 1x1 tile space to exact 128x128 sprite pixels."""
    return world_to_pixel(x, y, z, size=128)


def verify_projection(tol: float = 0.02) -> None:
    """Assert that the 1x1 world tile matches OutpostHD's exact 128x55 diamond."""
    checks = [
        ((0.0, 0.0, 0.0), (64.0, 100.5)),
        ((-0.5, 0.0, 0.0), (32.0, 86.75)),   # NW edge midpoint
        ((0.0, 0.5, 0.0), (96.0, 86.75)),    # NE edge midpoint
        ((0.0, -0.5, 0.0), (32.0, 114.25)),  # SW edge midpoint
        ((0.5, 0.0, 0.0), (96.0, 114.25)),   # SE edge midpoint
    ]
    for world_pt, (ex, ey) in checks:
        px, py = world_to_pixel_128(*world_pt)
        if abs(px - ex) > tol or abs(py - ey) > tol:
            raise AssertionError(
                f"Iso projection mismatch for {world_pt}: got ({px:.3f}, {py:.3f}), "
                f"expected ({ex:.3f}, {ey:.3f})"
            )


def clear_scene() -> None:
    """Reset Blender scene for deterministic headless builds."""
    bpy.ops.wm.read_factory_settings(use_empty=True)


def set_input(node: bpy.types.Node, names: tuple[str, ...], value) -> None:
    for name in names:
        if name in node.inputs:
            node.inputs[name].default_value = value
            return


def link_obj(obj: bpy.types.Object, col: bpy.types.Collection | None = None) -> bpy.types.Object:
    target = col or bpy.context.scene.collection
    if obj.name not in target.objects:
        target.objects.link(obj)
    return obj


def set_smooth(obj: bpy.types.Object, split_angle_deg: float = 38.0) -> None:
    if obj.type != "MESH":
        return
    for poly in obj.data.polygons:
        poly.use_smooth = True
    if split_angle_deg > 0.0 and "IsoEdgeSplit" not in obj.modifiers:
        mod = obj.modifiers.new(name="IsoEdgeSplit", type="EDGE_SPLIT")
        mod.use_edge_angle = True
        mod.split_angle = math.radians(split_angle_deg)


def make_metal_material(
    name: str,
    base_rgb: tuple[float, float, float],
    metallic: float = 0.46,
    roughness: float = 0.56,
    noise_scale: float = 42.0,
    bump_strength: float = 0.14,
    color_var: float = 0.18,
    ao_factor: float = 0.80,
    dust_factor: float = 0.22,
) -> bpy.types.Material:
    """Create a gritty, tactile weathered industrial metal shader with AO crevices and subtle Mars base dust."""
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tex_coord = nt.nodes.new("ShaderNodeTexCoord")
    geom = nt.nodes.new("ShaderNodeNewGeometry")
    sep_xyz = nt.nodes.new("ShaderNodeSeparateXYZ")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    micro = nt.nodes.new("ShaderNodeTexNoise")
    noise_mix = nt.nodes.new("ShaderNodeMix")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    bump = nt.nodes.new("ShaderNodeBump")

    noise.inputs["Scale"].default_value = noise_scale
    noise.inputs["Detail"].default_value = 9.0
    noise.inputs["Roughness"].default_value = 0.76

    # High-frequency Factorio-style metallic micro-grit so surfaces stay tactile at 2x zoom
    micro.inputs["Scale"].default_value = noise_scale * 3.6
    micro.inputs["Detail"].default_value = 6.0
    micro.inputs["Roughness"].default_value = 0.68

    noise_mix.data_type = "FLOAT"
    noise_mix.inputs["Factor"].default_value = 0.34
    f_in = [inp for inp in noise_mix.inputs if inp.type == "VALUE"]
    f_out = [outp for outp in noise_mix.outputs if outp.type == "VALUE"][0]

    c_lo = tuple(max(0.0, c * (1.0 - color_var)) for c in base_rgb) + (1.0,)
    c_hi = tuple(min(1.0, c * (1.0 + color_var)) for c in base_rgb) + (1.0,)
    ramp.color_ramp.elements[0].position = 0.26
    ramp.color_ramp.elements[0].color = c_lo
    ramp.color_ramp.elements[1].position = 0.74
    ramp.color_ramp.elements[1].color = c_hi

    # Ambient occlusion crevice darkening for crisp mechanical seam separation
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 8
    ao.only_local = True
    ao.inputs["Distance"].default_value = 0.085
    ao_ramp = nt.nodes.new("ShaderNodeValToRGB")
    ao_ramp.color_ramp.elements[0].position = 0.22
    ao_ramp.color_ramp.elements[0].color = (0.20, 0.20, 0.20, 1.0)
    ao_ramp.color_ramp.elements[1].position = 0.84
    ao_ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)

    mix_ao = nt.nodes.new("ShaderNodeMix")
    mix_ao.data_type = "RGBA"
    mix_ao.blend_type = "MULTIPLY"
    mix_ao.clamp_result = True
    mix_ao.inputs["Factor"].default_value = ao_factor
    ao_rgba_in = [inp for inp in mix_ao.inputs if inp.type == "RGBA"]
    ao_rgba_out = [outp for outp in mix_ao.outputs if outp.type == "RGBA"][0]

    # Ground-level Mars dust/grime skirt (world z in [0.0, 0.085]) to visually weld bases into terrain
    dust_map = nt.nodes.new("ShaderNodeMapRange")
    dust_map.clamp = True
    dust_map.inputs["From Min"].default_value = 0.0
    dust_map.inputs["From Max"].default_value = 0.085
    dust_map.inputs["To Min"].default_value = min(0.55, dust_factor * 1.45)
    dust_map.inputs["To Max"].default_value = 0.0

    mix_dust = nt.nodes.new("ShaderNodeMix")
    mix_dust.data_type = "RGBA"
    mix_dust.blend_type = "MIX"
    mix_dust.clamp_result = True
    dust_rgba_in = [inp for inp in mix_dust.inputs if inp.type == "RGBA"]
    dust_rgba_out = [outp for outp in mix_dust.outputs if outp.type == "RGBA"][0]
    dust_rgba_in[1].default_value = (0.19, 0.085, 0.045, 1.0)

    bump.inputs["Strength"].default_value = min(0.32, bump_strength * 1.18)
    bump.inputs["Distance"].default_value = 0.012

    set_input(bsdf, ("Metallic",), metallic)
    set_input(bsdf, ("Roughness",), roughness)
    set_input(bsdf, ("Specular IOR Level", "Specular"), 0.42)

    nt.links.new(tex_coord.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(tex_coord.outputs["Object"], micro.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], f_in[1])
    nt.links.new(micro.outputs["Fac"], f_in[2])
    nt.links.new(f_out, ramp.inputs["Fac"])
    nt.links.new(ao.outputs["AO"], ao_ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], ao_rgba_in[0])
    nt.links.new(ao_ramp.outputs["Color"], ao_rgba_in[1])

    nt.links.new(geom.outputs["Position"], sep_xyz.inputs["Vector"])
    nt.links.new(sep_xyz.outputs["Z"], dust_map.inputs["Value"])
    nt.links.new(dust_map.outputs["Result"], mix_dust.inputs["Factor"])
    nt.links.new(ao_rgba_out, dust_rgba_in[0])
    nt.links.new(dust_rgba_out, bsdf.inputs["Base Color"])

    nt.links.new(f_out, bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def make_glass_material(
    name: str = "mat_arch_glass",
    tint_rgb: tuple[float, float, float] = (0.86, 0.92, 0.94),
    refl_lo: float = 0.06,
    refl_hi: float = 0.42,
    roughness: float = 0.06,
) -> bpy.types.Material:
    """Thin architectural glass mixing transparent tint with subtle facing Fresnel reflection."""
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    mix = nt.nodes.new("ShaderNodeMixShader")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    glossy = nt.nodes.new("ShaderNodeBsdfGlossy")
    lw = nt.nodes.new("ShaderNodeLayerWeight")
    ramp = nt.nodes.new("ShaderNodeValToRGB")

    transp.inputs["Color"].default_value = tint_rgb + (1.0,)
    glossy.inputs["Color"].default_value = (0.96, 0.99, 1.0, 1.0)
    glossy.inputs["Roughness"].default_value = roughness
    lw.inputs["Blend"].default_value = 0.20

    ramp.color_ramp.elements[0].position = 0.0
    ramp.color_ramp.elements[0].color = (refl_lo, refl_lo, refl_lo, 1.0)
    ramp.color_ramp.elements[1].position = 1.0
    ramp.color_ramp.elements[1].color = (refl_hi, refl_hi, refl_hi, 1.0)

    nt.links.new(lw.outputs["Facing"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mix.inputs["Fac"])
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(glossy.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat


def make_emissive_material(
    name: str,
    color_rgb: tuple[float, float, float],
    strength: float = 2.0,
) -> tuple[bpy.types.Material, bpy.types.Node]:
    """Create a controlled emissive shader that stays saturated under Standard view."""
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    rgba = color_rgb + (1.0,)
    set_input(bsdf, ("Base Color",), rgba)
    set_input(bsdf, ("Roughness",), 0.30)
    set_input(bsdf, ("Emission Color", "Emission"), rgba)
    set_input(bsdf, ("Emission Strength",), strength)

    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat, bsdf


def add_cylinder(
    name: str,
    radius: float,
    depth: float,
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    vertices: int = 28,
    mat: bpy.types.Material | None = None,
    smooth: bool = True,
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=vertices,
        radius=radius,
        depth=depth,
        location=location,
        rotation=rotation,
    )
    obj = bpy.context.active_object
    obj.name = name
    if smooth:
        set_smooth(obj)
    if mat:
        obj.data.materials.append(mat)
    return obj


def add_cube(
    name: str,
    scale: tuple[float, float, float],
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat: bpy.types.Material | None = None,
    bevel: float = 0.003,
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=location, rotation=rotation)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel > 0.0:
        mod = obj.modifiers.new(name="Bevel", type="BEVEL")
        mod.width = bevel
        mod.segments = 1
    if mat:
        obj.data.materials.append(mat)
    return obj


def add_torus(
    name: str,
    major_radius: float,
    minor_radius: float,
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    major_segments: int = 36,
    minor_segments: int = 16,
    mat: bpy.types.Material | None = None,
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_torus_add(
        major_radius=major_radius,
        minor_radius=minor_radius,
        major_segments=major_segments,
        minor_segments=minor_segments,
        location=location,
        rotation=rotation,
    )
    obj = bpy.context.active_object
    obj.name = name
    set_smooth(obj)
    if mat:
        obj.data.materials.append(mat)
    return obj


def add_tube_curve(
    name: str,
    points: list[tuple[float, float, float]],
    bevel_depth: float,
    mat: bpy.types.Material,
    resolution: int = 6,
) -> bpy.types.Object:
    curve_data = bpy.data.curves.new(name=f"{name}_curve", type="CURVE")
    curve_data.dimensions = "3D"
    curve_data.resolution_u = 12
    curve_data.bevel_depth = bevel_depth
    curve_data.bevel_resolution = resolution
    spline = curve_data.splines.new("BEZIER")
    spline.bezier_points.add(len(points) - 1)
    for i, pt in enumerate(points):
        bp = spline.bezier_points[i]
        bp.co = pt
        bp.handle_left_type = "AUTO"
        bp.handle_right_type = "AUTO"
    obj = bpy.data.objects.new(name, curve_data)
    link_obj(obj)
    obj.data.materials.append(mat)
    return obj


def _clip_mesh_above_ground(obj: bpy.types.Object, z_min: float = 0.0) -> None:
    """Clamp vertices below z_min cleanly onto the ground plane so tubes sit flush."""
    for v in obj.data.vertices:
        world_co = obj.matrix_world @ v.co
        if world_co.z < z_min:
            world_co.z = z_min
            v.co = obj.matrix_world.inverted() @ world_co


def add_standard_tube_stubs(
    mat_steel: bpy.types.Material,
    mat_dark: bpy.types.Material,
    mat_win: bpy.types.Material,
    axes: tuple[str, ...] = ("NW", "NE", "SW", "SE"),
    start_r: float = 0.22,
    end_r: float = 0.495,
) -> list[bpy.types.Object]:
    """Add pixel-flush OutpostHD tube connector stubs along tile axes.

    Axes mapping in the calibrated camera (azimuth -45 deg):
      NW -> -X (180 deg)
      NE -> +Y (90 deg)
      SW -> -Y (270 deg)
      SE -> +X (0 deg)
    """
    axis_angles = {
        "SE": 0.0,
        "NE": 90.0,
        "NW": 180.0,
        "SW": 270.0,
    }
    objs: list[bpy.types.Object] = []
    length = max(0.05, end_r - start_r)
    mid_r = 0.5 * (start_r + end_r)
    for axis_name in axes:
        ang_deg = axis_angles[axis_name]
        ang = math.radians(ang_deg)
        ca, sa = math.cos(ang), math.sin(ang)

        # Ground skirt pad so contact reads flush along tile seam
        skirt = add_cube(
            f"TubeSkirt_{axis_name}",
            scale=(length, TUBE_RADIUS * 1.92, 0.012),
            location=(ca * mid_r, sa * mid_r, 0.006),
            rotation=(0.0, 0.0, ang),
            mat=mat_dark,
            bevel=0.002,
        )
        objs.append(skirt)

        # Main half-arch tunnel barrel (bottom flattened cleanly onto z=0)
        bay = add_cylinder(
            f"TubeBay_{axis_name}",
            radius=TUBE_RADIUS,
            depth=length,
            location=(ca * mid_r, sa * mid_r, TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=24,
            mat=mat_steel,
        )
        _clip_mesh_above_ground(bay, 0.0)
        objs.append(bay)

        # Dark collar flange right at the tile edge seam
        flange = add_cylinder(
            f"TubeFlange_{axis_name}",
            radius=TUBE_FLANGE_RADIUS,
            depth=TUBE_FLANGE_DEPTH,
            location=(ca * (end_r - TUBE_FLANGE_DEPTH * 0.5), sa * (end_r - TUBE_FLANGE_DEPTH * 0.5), TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=24,
            mat=mat_dark,
        )
        _clip_mesh_above_ground(flange, 0.0)
        objs.append(flange)

        # Recessed dark end-cap airlock face
        cap = add_cylinder(
            f"TubeCap_{axis_name}",
            radius=0.070,
            depth=0.012,
            location=(ca * (end_r - 0.002), sa * (end_r - 0.002), TUBE_CENTER_Z),
            rotation=(math.pi / 2.0, 0.0, ang + math.pi / 2.0),
            vertices=20,
            mat=mat_dark,
        )
        _clip_mesh_above_ground(cap, 0.0)
        objs.append(cap)

        # Yellow viewport strips on both sides of the stub
        win_r = max(start_r + 0.08, end_r - 0.115)
        for side in (-1.0, 1.0):
            px = ca * win_r - sa * (side * (TUBE_RADIUS - 0.010))
            py = sa * win_r + ca * (side * (TUBE_RADIUS - 0.010))
            win = add_cube(
                f"TubeWin_{axis_name}_{'L' if side < 0 else 'R'}",
                scale=(0.095, 0.020, 0.028),
                location=(px, py, TUBE_CENTER_Z + 0.036),
                rotation=(0.0, 0.0, ang),
                mat=mat_win,
                bevel=0.002,
            )
            objs.append(win)

    return objs


def enable_cycles_gpu(scene: bpy.types.Scene) -> str:
    """Enable discrete GPU Cycles rendering (HIP/OPTIX/CUDA/ONEAPI) with CPU fallback."""
    if os.environ.get("OPHD_FORCE_CPU") == "1":
        scene.cycles.device = "CPU"
        return "CPU"

    igpu_tokens = ("780M", "680M", "890M", "Vega", "Radeon Graphics")
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dt in ("HIP", "OPTIX", "CUDA", "ONEAPI"):
            try:
                prefs.compute_device_type = dt
                prefs.get_devices()
                gpu_devs = [d for d in prefs.devices if d.type != "CPU"]
                if not gpu_devs:
                    continue
                discrete = [d for d in gpu_devs if not any(tok in d.name for tok in igpu_tokens)]
                chosen = discrete if discrete else gpu_devs
                chosen_set = set(chosen)
                for d in prefs.devices:
                    d.use = (d in chosen_set)
                scene.cycles.device = "GPU"
                return f"GPU:{dt} ({[d.name for d in chosen]})"
            except Exception:
                continue
    except Exception:
        pass
    scene.cycles.device = "CPU"
    return "CPU"


def setup_iso_studio(
    scene: bpy.types.Scene,
    render_size: int = 512,
    samples: int = 36,
) -> bpy.types.Object:
    """Configure Cycles (GPU if available, else CPU), transparent film, exact 128x55 iso camera, and lighting.

    Default render_size=512 provides 2x supersampling for crisp 256x256 HD sprites.
    """
    verify_projection()

    scene.render.engine = "CYCLES"
    enable_cycles_gpu(scene)
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.02
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    # Tight pixel filter keeps Factorio-crisp edges on 256px isometric sprites (zero softness)
    scene.cycles.pixel_filter_type = "GAUSSIAN"
    scene.cycles.filter_width = 0.68

    scene.render.resolution_x = render_size
    scene.render.resolution_y = render_size
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.image_settings.color_depth = "8"

    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = -0.38

    # Balanced ambient + oblique KeySun produces ~60% translucent grounded Mars shadows (alpha ~145-175)
    world = bpy.data.worlds.new("IsoWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.06, 0.065, 0.085, 1.0)
        bg.inputs["Strength"].default_value = 0.26

    # Exact 128x55 orthographic isometric camera
    cam_data = bpy.data.cameras.new("IsoCamera")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = ORTHO_SCALE
    cam_data.clip_start = 0.1
    cam_data.clip_end = 100.0
    cam = bpy.data.objects.new("IsoCamera", cam_data)
    link_obj(cam)

    dist = 10.0
    target, _, _, forward = camera_basis()
    cam.location = target - forward * dist
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam

    # Oblique ~44 deg upper-right warm Mars KeySun casting grounded Factorio/legacy shadows down-left
    sun_data = bpy.data.lights.new("KeySun", type="SUN")
    sun_data.energy = 3.90
    sun_data.color = (1.0, 0.92, 0.82)
    sun_data.angle = math.radians(2.8)
    sun = bpy.data.objects.new("KeySun", sun_data)
    link_obj(sun)
    sun.rotation_euler = Vector((-0.46, -0.82, -0.94)).to_track_quat("-Z", "Y").to_euler()

    # Soft cool sky fill from upper-left
    fill_data = bpy.data.lights.new("CoolFill", type="SUN")
    fill_data.energy = 0.34
    fill_data.color = (0.64, 0.76, 0.98)
    fill_data.angle = math.radians(38.0)
    fill = bpy.data.objects.new("CoolFill", fill_data)
    link_obj(fill)
    fill.rotation_euler = Vector((0.9, 0.6, -0.8)).to_track_quat("-Z", "Y").to_euler()

    # Warm Mars ground bounce from below (tints undersides with terracotta reflection so buildings sit IN Mars)
    bounce_data = bpy.data.lights.new("MarsBounce", type="SUN")
    bounce_data.energy = 0.28
    bounce_data.color = (0.74, 0.32, 0.16)
    bounce_data.angle = math.radians(60.0)
    bounce = bpy.data.objects.new("MarsBounce", bounce_data)
    link_obj(bounce)
    bounce.rotation_euler = Vector((0.1, 0.1, 1.0)).to_track_quat("-Z", "Y").to_euler()

    # Ground shadow catcher plane at z = 0
    bpy.ops.mesh.primitive_plane_add(size=6.0, location=(0.0, 0.0, 0.0))
    ground = bpy.context.active_object
    ground.name = "ShadowCatcher"
    ground.is_shadow_catcher = True

    return cam
