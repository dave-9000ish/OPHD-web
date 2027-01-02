#!/usr/bin/env python3
"""Compact convenience wrappers around iso_studio.py for Batch 1-4 static structure builders."""

from __future__ import annotations

import math

import bpy

import iso_studio as iso


def make_emissive(name: str, color_rgb: tuple[float, float, float], strength: float = 3.2) -> bpy.types.Material:
    mat, _ = iso.make_emissive_material(name, color_rgb, strength=strength)
    return mat


def make_solar(name: str = "m_solar") -> bpy.types.Material:
    return iso.make_metal_material(
        name,
        base_rgb=(0.06, 0.14, 0.42),
        metallic=0.52,
        roughness=0.28,
        noise_scale=95.0,
        bump_strength=0.06,
        color_var=0.14,
        ao_factor=0.65,
        dust_factor=0.06,
    )


def add_cyl(
    name: str,
    radius: float,
    depth: float,
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat: bpy.types.Material | None = None,
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    vertices: int = 24,
    smooth: bool = True,
) -> bpy.types.Object:
    return iso.add_cylinder(
        name=name,
        radius=radius,
        depth=depth,
        location=location,
        rotation=rotation,
        vertices=vertices,
        mat=mat,
        smooth=smooth,
    )


def add_cone(
    name: str,
    radius1: float,
    radius2: float,
    depth: float,
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat: bpy.types.Material | None = None,
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    vertices: int = 24,
    smooth: bool = True,
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_cone_add(
        vertices=vertices,
        radius1=radius1,
        radius2=radius2,
        depth=depth,
        location=location,
        rotation=rotation,
    )
    obj = bpy.context.active_object
    obj.name = name
    if smooth:
        iso.set_smooth(obj)
    if mat:
        obj.data.materials.append(mat)
    return obj


def add_sphere(
    name: str,
    radius: float,
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat: bpy.types.Material | None = None,
    scale: tuple[float, float, float] = (1.0, 1.0, 1.0),
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    segments: int = 18,
    rings: int = 12,
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_uv_sphere_add(
        segments=segments,
        ring_count=rings,
        radius=radius,
        location=location,
        rotation=rotation,
    )
    obj = bpy.context.active_object
    obj.name = name
    if scale != (1.0, 1.0, 1.0):
        obj.scale = scale
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    iso.set_smooth(obj)
    if mat:
        obj.data.materials.append(mat)
    return obj


def add_torus(
    name: str,
    major_radius: float,
    minor_radius: float,
    location: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat: bpy.types.Material | None = None,
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
    major_seg: int = 28,
    minor_seg: int = 10,
) -> bpy.types.Object:
    return iso.add_torus(
        name=name,
        major_radius=major_radius,
        minor_radius=minor_radius,
        location=location,
        rotation=rotation,
        major_segments=major_seg,
        minor_segments=minor_seg,
        mat=mat,
    )


def add_tube_stub(
    name: str,
    direction: str,
    m_dark: bpy.types.Material,
    m_body: bpy.types.Material,
    length: float = 0.14,
) -> None:
    """Single flush standard tube stub pointing E/N/W/S along the ground diamond edge."""
    dv = {"E": (1.0, 0.0, 0.0), "N": (0.0, 1.0, math.pi * 0.5), "W": (-1.0, 0.0, math.pi), "S": (0.0, -1.0, math.pi * 1.5)}
    dx, dy, ang = dv[direction]
    end_r = 0.49
    mid_r = end_r - length * 0.5
    add_cyl(
        f"{name}_Pipe",
        radius=iso.TUBE_RADIUS,
        depth=length,
        location=(dx * mid_r, dy * mid_r, iso.TUBE_CENTER_Z + iso.TUBE_RADIUS * 0.42),
        rotation=(0.0, math.pi * 0.5, ang),
        mat=m_body,
        vertices=18,
    )
    add_cyl(
        f"{name}_Flange",
        radius=iso.TUBE_FLANGE_RADIUS,
        depth=iso.TUBE_FLANGE_DEPTH,
        location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.4), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.4), iso.TUBE_CENTER_Z + iso.TUBE_RADIUS * 0.42),
        rotation=(0.0, math.pi * 0.5, ang),
        mat=m_dark,
        vertices=18,
    )


def add_parabolic_dish(
    name: str,
    radius: float,
    depth: float,
    thickness: float,
    location: tuple[float, float, float],
    rotation: tuple[float, float, float],
    m_dish: bpy.types.Material,
    m_rim: bpy.types.Material,
    m_feed: bpy.types.Material,
    m_tip: bpy.types.Material | None = None,
    segs: int = 24,
    rings: int = 5,
    parent: bpy.types.Object | None = None,
) -> bpy.types.Object:
    """True concave parabolic reflector dish facing +Z in local space, with rim, back hub, and tripod feed."""
    import bmesh

    bm = bmesh.new()
    front_rings = []
    back_rings = []
    for ri in range(1, rings + 1):
        u = ri / float(rings)
        rr = radius * u
        zf = depth * (u * u)
        zb = zf - thickness * (1.0 - 0.35 * u)
        f_ring = []
        b_ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            ca, sa = math.cos(a), math.sin(a)
            f_ring.append(bm.verts.new((ca * rr, sa * rr, zf)))
            b_ring.append(bm.verts.new((ca * rr, sa * rr, zb)))
        front_rings.append(f_ring)
        back_rings.append(b_ring)

    vc_f = bm.verts.new((0.0, 0.0, 0.0))
    vc_b = bm.verts.new((0.0, 0.0, -thickness))
    for s in range(segs):
        sn = (s + 1) % segs
        bm.faces.new((vc_f, front_rings[0][s], front_rings[0][sn]))
        bm.faces.new((vc_b, back_rings[0][sn], back_rings[0][s]))
    for ri in range(rings - 1):
        for s in range(segs):
            sn = (s + 1) % segs
            bm.faces.new((front_rings[ri][s], front_rings[ri + 1][s], front_rings[ri + 1][sn], front_rings[ri][sn]))
            bm.faces.new((back_rings[ri][sn], back_rings[ri + 1][sn], back_rings[ri + 1][s], back_rings[ri][s]))
    # Outer rim wall
    fo, bo = front_rings[-1], back_rings[-1]
    for s in range(segs):
        sn = (s + 1) % segs
        bm.faces.new((fo[s], bo[s], bo[sn], fo[sn]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    dish = bpy.data.objects.new(name, mesh)
    dish.location = location
    dish.rotation_euler = rotation
    iso.link_obj(dish)
    dish.data.materials.append(m_dish)
    iso.set_smooth(dish, 48.0)
    if parent is not None:
        dish.parent = parent

    # Solid rim collar
    rim = add_torus(f"{name}_Rim", radius * 0.99, thickness * 0.52, (0.0, 0.0, depth), m_rim, major_seg=segs, minor_seg=6)
    rim.parent = dish

    # Back mount hub
    hub = add_cyl(f"{name}_Hub", radius * 0.24, thickness * 1.8, (0.0, 0.0, -thickness * 1.4), m_feed, vertices=12)
    hub.parent = dish

    # Central feed mast + optional glowing tip
    feed_h = depth * 1.65 + radius * 0.38
    mast = add_cyl(f"{name}_Feed", max(0.004, radius * 0.065), feed_h, (0.0, 0.0, feed_h * 0.48), m_feed, vertices=8)
    mast.parent = dish
    # 3 thin tripod struts from dish rim to feed horn
    for k in range(3):
        a = math.radians(k * 120.0)
        sx, sy = math.cos(a) * radius * 0.55, math.sin(a) * radius * 0.55
        strut = add_cyl(
            f"{name}_Strut_{k}",
            max(0.0028, radius * 0.032),
            math.hypot(sx, feed_h * 0.72),
            (sx * 0.5, sy * 0.5, (depth * 0.32 + feed_h * 0.85) * 0.5),
            m_feed,
            rotation=(0.0, math.atan2(radius * 0.55, feed_h * 0.55), a + math.pi),
            vertices=6,
        )
        strut.parent = dish
    if m_tip is not None:
        tip = add_sphere(f"{name}_Tip", max(0.008, radius * 0.14), (0.0, 0.0, feed_h * 0.98), m_tip, segments=10, rings=8)
        tip.parent = dish
    return dish


def add_trapezoid_bunker(
    name: str,
    bot_x: float,
    bot_y: float,
    top_x: float,
    top_y: float,
    height: float,
    location: tuple[float, float, float],
    mat: bpy.types.Material,
    bevel: float = 0.010,
) -> bpy.types.Object:
    """True sloped trapezoidal armored bunker mesh via bmesh with clean beveled edges."""
    import bmesh

    bm = bmesh.new()
    hbx, hby = bot_x * 0.5, bot_y * 0.5
    htx, hty = top_x * 0.5, top_y * 0.5
    v0 = bm.verts.new((-hbx, -hby, 0.0))
    v1 = bm.verts.new((hbx, -hby, 0.0))
    v2 = bm.verts.new((hbx, hby, 0.0))
    v3 = bm.verts.new((-hbx, hby, 0.0))
    v4 = bm.verts.new((-htx, -hty, height))
    v5 = bm.verts.new((htx, -hty, height))
    v6 = bm.verts.new((htx, hty, height))
    v7 = bm.verts.new((-htx, hty, height))
    bm.faces.new((v3, v2, v1, v0))
    bm.faces.new((v4, v5, v6, v7))
    bm.faces.new((v0, v1, v5, v4))
    bm.faces.new((v1, v2, v6, v5))
    bm.faces.new((v2, v3, v7, v6))
    bm.faces.new((v3, v0, v4, v7))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = location
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    if bevel > 0.0:
        mod = obj.modifiers.new("Bevel", type="BEVEL")
        mod.width = bevel
        mod.segments = 2
    return obj


def add_louvered_vent(
    name: str,
    width: float,
    depth: float,
    height: float,
    location: tuple[float, float, float],
    rotation: tuple[float, float, float],
    m_frame: bpy.types.Material,
    m_top_glow: bpy.types.Material,
    m_bot_glow: bpy.types.Material,
) -> None:
    """Angled industrial furnace vent housing with dark beveled frame, louvered upper glow & lower blue vent."""
    frame = iso.add_cube(f"{name}_Frame", scale=(width, depth, height), location=location, rotation=rotation, mat=m_frame, bevel=0.004)
    # Place glow panels cleanly proud of frame's front (-Y) face so frame never occludes them!
    up = iso.add_cube(f"{name}_TopGlow", scale=(width * 0.66, depth * 0.22, height * 0.52), location=(0.0, -depth * 0.54, height * 0.16), mat=m_top_glow, bevel=0.001)
    up.parent = frame
    for li, lz in enumerate((-0.02, 0.16, 0.34)):
        rib = iso.add_cube(f"{name}_Louver_{li}", scale=(width * 0.72, depth * 0.16, height * 0.055), location=(0.0, -depth * 0.64, height * lz), mat=m_frame, bevel=0.001)
        rib.parent = frame
    # Lower cyan/blue cooling intake vent
    bot = iso.add_cube(f"{name}_BotGlow", scale=(width * 0.66, depth * 0.22, height * 0.26), location=(0.0, -depth * 0.54, -height * 0.30), mat=m_bot_glow, bevel=0.001)
    bot.parent = frame


def add_seed_armored_legs(
    m_hull: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_rib: bpy.types.Material,
    m_win: bpy.types.Material,
    m_trim: bpy.types.Material | None = None,
) -> None:
    """High-detail shared SEED foundation legs matching guide_structures/seed_{power,factory,smelter}.png:
    flared longitudinal corrugated-rib buttress ramps descending to flush colony tube feet."""
    trim_mat = m_trim or m_dark
    # Dark octagonal armored core plinth under elevated deck
    add_cyl("CorePlinth", 0.265, 0.215, (0, 0, 0.108), m_dark, vertices=16)

    # Diagonal structural gussets between the 4 main legs
    for k in range(4):
        ang = math.radians(k * 90 + 45)
        dx, dy = math.cos(ang), math.sin(ang)
        iso.add_cube(
            f"CoreGusset_{k}",
            scale=(0.12, 0.036, 0.155),
            location=(dx * 0.235, dy * 0.235, 0.088),
            rotation=(0.0, 0.28, ang),
            mat=trim_mat,
            bevel=0.004,
        )

    for d_idx, d_name in enumerate(("E", "N", "W", "S")):
        ang = math.radians(d_idx * 90)
        dx, dy = math.cos(ang), math.sin(ang)
        px, py = -dy, dx

        # Flush standard colony tube end-connector
        add_tube_stub(f"LegStub_{d_name}", direction=d_name, m_dark=m_dark, m_body=m_hull, length=0.14)

        # Solid olive/dark floor base flange beneath the leg
        iso.add_cube(
            f"LegBase_{d_name}",
            scale=(0.30, 0.172, 0.018),
            location=(dx * 0.295, dy * 0.295, 0.009),
            rotation=(0.0, 0.0, ang),
            mat=trim_mat,
            bevel=0.002,
        )

        # Main sloped dark buttress housing connecting core down to tube foot
        iso.add_cube(
            f"LegSlope_{d_name}",
            scale=(0.245, 0.148, 0.108),
            location=(dx * 0.245, dy * 0.245, 0.102),
            rotation=(0.0, 0.54, ang),
            mat=m_dark,
            bevel=0.008,
        )

        # 8 SHARP LONGITUDINAL CORRUGATED RIBS running down the slope (matches guide ref!)
        for r_idx in range(8):
            off = -0.060 + r_idx * (0.120 / 7.0)
            iso.add_cube(
                f"LegLongRib_{d_name}_{r_idx}",
                scale=(0.244, 0.0095, 0.024),
                location=(dx * 0.245 + px * off, dy * 0.245 + py * off, 0.172),
                rotation=(0.0, 0.54, ang),
                mat=m_rib,
                bevel=0.001,
            )

        # Dark collar ring separating ribbed ramp from tube bay foot
        iso.add_cube(
            f"LegCollar_{d_name}",
            scale=(0.036, 0.160, 0.088),
            location=(dx * 0.345, dy * 0.345, 0.044),
            rotation=(0.0, 0.0, ang),
            mat=m_dark,
            bevel=0.006,
        )

        # Low arched colony tube bay foot with glowing warm-yellow segmented side windows
        add_cyl(
            f"LegBay_{d_name}",
            radius=0.066,
            depth=0.145,
            location=(dx * 0.405, dy * 0.405, 0.038),
            rotation=(0.0, math.pi * 0.5, ang),
            mat=m_hull,
            vertices=18,
        )
        for side in (-1.0, 1.0):
            for w_idx, w_off in enumerate((0.378, 0.408, 0.438)):
                iso.add_cube(
                    f"LegWin_{d_name}_{int(side)}_{w_idx}",
                    scale=(0.022, 0.012, 0.022),
                    location=(dx * w_off + px * side * 0.065, dy * w_off + py * side * 0.065, 0.038),
                    rotation=(0.0, 0.0, ang),
                    mat=m_win,
                    bevel=0.001,
                )


def add_flush_colony_tube_arm(
    name: str,
    direction: str,
    start_r: float,
    end_r: float,
    m_steel: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_win: bpy.types.Material,
    m_apron: bpy.types.Material | None = None,
    m_dot: bpy.types.Material | None = None,
    add_sleeve: bool = False,
    add_window: bool = True,
    add_end_cap: bool = True,
    win_r_offset: float = 0.105,
) -> None:
    """Ground-clipped colony tube arm matched pixel-for-pixel to build_tubes_hd.py
    (TUBE_CENTER_Z=0.008, TUBE_RADIUS=0.072, bottom clipped flat at z=0.0)."""
    dv = {
        "E": (1.0, 0.0, 0.0),
        "N": (0.0, 1.0, math.pi * 0.5),
        "W": (-1.0, 0.0, math.pi),
        "S": (0.0, -1.0, math.pi * 1.5),
    }
    dx, dy, ang = dv[direction]
    px, py = -dy, dx
    length = max(0.05, end_r - start_r)
    mid_r = 0.5 * (start_r + end_r)

    # Low concrete/steel apron flange under tube
    if m_apron is not None:
        iso.add_cube(
            f"{name}_Apron",
            scale=(length + 0.01, iso.TUBE_RADIUS * 2.28, 0.012),
            location=(dx * mid_r, dy * mid_r, 0.006),
            rotation=(0.0, 0.0, ang),
            mat=m_apron,
            bevel=0.002,
        )

    # Dark ground contact skirt
    iso.add_cube(
        f"{name}_Skirt",
        scale=(length, iso.TUBE_RADIUS * 1.94, 0.014),
        location=(dx * mid_r, dy * mid_r, 0.007),
        rotation=(0.0, 0.0, ang),
        mat=m_dark,
        bevel=0.002,
    )

    # Main steel tunnel barrel clipped flush at z = 0
    bay = add_cyl(
        f"{name}_Barrel",
        radius=iso.TUBE_RADIUS,
        depth=length,
        location=(dx * mid_r, dy * mid_r, iso.TUBE_CENTER_Z),
        rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
        vertices=28,
        mat=m_steel,
    )
    iso._clip_mesh_above_ground(bay, 0.0)

    # Optional mid-span dark armored sleeve with light-grey top vent plates (matches smelter.png SW arm)
    if add_sleeve and length >= 0.24:
        sleeve_r = start_r + min(0.115, length * 0.36)
        sleeve = add_cyl(
            f"{name}_Sleeve",
            radius=iso.TUBE_RADIUS + 0.0065,
            depth=0.145,
            location=(dx * sleeve_r, dy * sleeve_r, iso.TUBE_CENTER_Z),
            rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
            vertices=28,
            mat=m_dark,
        )
        iso._clip_mesh_above_ground(sleeve, 0.0)
        for off in (-0.072, 0.0, 0.072):
            rib = add_cyl(
                f"{name}_SleeveRib_{off:.2f}",
                radius=iso.TUBE_RADIUS + 0.0085,
                depth=0.012,
                location=(dx * (sleeve_r + off), dy * (sleeve_r + off), iso.TUBE_CENTER_Z),
                rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
                vertices=28,
                mat=m_steel,
            )
            iso._clip_mesh_above_ground(rib, 0.0)
        # Dual light-grey vent/hatch plates along the top of the sleeve
        for v_off in (-0.036, 0.036):
            iso.add_cube(
                f"{name}_TopPlate_{v_off:.2f}",
                scale=(0.056, 0.036, 0.010),
                location=(dx * (sleeve_r + v_off), dy * (sleeve_r + v_off), iso.TUBE_CENTER_Z + iso.TUBE_RADIUS + 0.007),
                rotation=(0.0, 0.0, ang),
                mat=m_steel,
                bevel=0.001,
            )

    # Junction collar at start_r (against bunker face)
    collar = add_cyl(
        f"{name}_StartCollar",
        radius=iso.TUBE_FLANGE_RADIUS,
        depth=0.022,
        location=(dx * (start_r + 0.011), dy * (start_r + 0.011), iso.TUBE_CENTER_Z),
        rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
        vertices=24,
        mat=m_dark,
    )
    iso._clip_mesh_above_ground(collar, 0.0)

    # End airlock flange right at tile edge seam (end_r)
    flange = add_cyl(
        f"{name}_Flange",
        radius=iso.TUBE_FLANGE_RADIUS,
        depth=iso.TUBE_FLANGE_DEPTH,
        location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), iso.TUBE_CENTER_Z),
        rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
        vertices=28,
        mat=m_dark,
    )
    iso._clip_mesh_above_ground(flange, 0.0)

    if add_end_cap:
        cap = add_cyl(
            f"{name}_Cap",
            radius=iso.TUBE_RADIUS - 0.004,
            depth=0.010,
            location=(dx * (end_r - 0.002), dy * (end_r - 0.002), iso.TUBE_CENTER_Z),
            rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
            vertices=22,
            mat=m_dark,
        )
        iso._clip_mesh_above_ground(cap, 0.0)
        # Corner airlock bolts on end face
        for side in (-1.0, 1.0):
            iso.add_cube(
                f"{name}_EndBolt_{int(side)}",
                scale=(0.012, 0.012, 0.012),
                location=(dx * (end_r - 0.004) + px * side * 0.058, dy * (end_r - 0.004) + py * side * 0.058, 0.014),
                rotation=(0.0, 0.0, ang),
                mat=m_steel,
                bevel=0.001,
            )
        if m_dot is not None:
            iso.add_cube(
                f"{name}_EndDot",
                scale=(0.012, 0.018, 0.016),
                location=(dx * (end_r - 0.001), dy * (end_r - 0.001), 0.028),
                rotation=(0.0, 0.0, ang),
                mat=m_dot,
                bevel=0.001,
            )

    if add_window:
        win_r = end_r - win_r_offset
        for side in (-1.0, 1.0):
            wx = dx * win_r + px * (side * (iso.TUBE_RADIUS - 0.008))
            wy = dy * win_r + py * (side * (iso.TUBE_RADIUS - 0.008))
            iso.add_cube(
                f"{name}_Win_{'L' if side < 0 else 'R'}",
                scale=(0.095, 0.020, 0.028),
                location=(wx, wy, iso.TUBE_CENTER_Z + 0.036),
                rotation=(0.0, 0.0, ang),
                mat=m_win,
                bevel=0.002,
            )


def add_rigid_pipe_segment(
    name: str,
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    radius: float,
    mat: bpy.types.Material,
    vertices: int = 12,
) -> bpy.types.Object:
    from mathutils import Vector

    v0 = Vector(p0)
    v1 = Vector(p1)
    diff = v1 - v0
    length = diff.length
    mid = (v0 + v1) * 0.5
    rot = diff.normalized().to_track_quat("Z", "Y").to_euler()
    return add_cyl(name, radius, length, (mid.x, mid.y, mid.z), mat, rotation=(rot.x, rot.y, rot.z), vertices=vertices)


def make_smoke_material(
    name: str,
    color_rgb: tuple[float, float, float] = (0.14, 0.13, 0.12),
    alpha: float = 0.0,
) -> tuple[bpy.types.Material, bpy.types.Node]:
    """Translucent warm charcoal exhaust smoke shader with animated MixShader factor."""
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    mix = nt.nodes.new("ShaderNodeMixShader")
    transp = nt.nodes.new("ShaderNodeBsdfTransparent")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    iso.set_input(bsdf, ("Base Color",), color_rgb + (1.0,))
    iso.set_input(bsdf, ("Roughness",), 0.92)
    iso.set_input(bsdf, ("Specular IOR Level", "Specular"), 0.0)
    mix.inputs["Fac"].default_value = alpha
    nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    return mat, mix


def add_flush_ug_tube_arm(
    name: str,
    direction: str,
    start_r: float,
    end_r: float,
    m_ug_dark: bpy.types.Material,
    m_ug_silver: bpy.types.Material,
    add_end_cap: bool = True,
) -> None:
    """Ground-clipped corrugated underground bellows tunnel arm matched pixel-for-pixel
    to build_tubes_hd.py's add_ug_arm (TUBE_CENTER_Z=0.008, TUBE_RADIUS=0.072)."""
    dv = {
        "E": (1.0, 0.0, 0.0),
        "N": (0.0, 1.0, math.pi * 0.5),
        "W": (-1.0, 0.0, math.pi),
        "S": (0.0, -1.0, math.pi * 1.5),
    }
    dx, dy, ang = dv[direction]
    length = max(0.04, end_r - start_r)
    mid_r = 0.5 * (start_r + end_r)

    core = add_cyl(
        f"{name}_Core",
        radius=iso.TUBE_RADIUS - 0.004,
        depth=length,
        location=(dx * mid_r, dy * mid_r, iso.TUBE_CENTER_Z),
        rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
        vertices=26,
        mat=m_ug_dark,
    )
    iso._clip_mesh_above_ground(core, 0.0)

    r = start_r + 0.024
    idx = 0
    while r <= end_r - 0.032:
        ring = add_cyl(
            f"{name}_Ring_{idx}",
            radius=iso.TUBE_RADIUS + 0.005,
            depth=0.022,
            location=(dx * r, dy * r, iso.TUBE_CENTER_Z),
            rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
            vertices=26,
            mat=m_ug_silver,
        )
        iso._clip_mesh_above_ground(ring, 0.0)
        r += 0.048
        idx += 1

    flange = add_cyl(
        f"{name}_Flange",
        radius=iso.TUBE_FLANGE_RADIUS,
        depth=iso.TUBE_FLANGE_DEPTH,
        location=(dx * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), dy * (end_r - iso.TUBE_FLANGE_DEPTH * 0.5), iso.TUBE_CENTER_Z),
        rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
        vertices=26,
        mat=m_ug_dark,
    )
    iso._clip_mesh_above_ground(flange, 0.0)

    if add_end_cap:
        trim = add_cyl(
            f"{name}_Trim",
            radius=iso.TUBE_RADIUS - 0.002,
            depth=0.008,
            location=(dx * (end_r - 0.004), dy * (end_r - 0.004), iso.TUBE_CENTER_Z),
            rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
            vertices=22,
            mat=m_ug_silver,
        )
        iso._clip_mesh_above_ground(trim, 0.0)
        cap = add_cyl(
            f"{name}_Cap",
            radius=iso.TUBE_RADIUS - 0.014,
            depth=0.010,
            location=(dx * (end_r - 0.001), dy * (end_r - 0.001), iso.TUBE_CENTER_Z),
            rotation=(math.pi * 0.5, 0.0, ang + math.pi * 0.5),
            vertices=20,
            mat=m_ug_dark,
        )
        iso._clip_mesh_above_ground(cap, 0.0)


# ---------------------------------------------------------------------------
# Hero-tier reusable mechanical & architectural detail helpers (44-sample std)
# ---------------------------------------------------------------------------

def add_ladder(
    name: str,
    p_bot: tuple[float, float, float],
    p_top: tuple[float, float, float],
    side_dir: tuple[float, float, float],
    width: float,
    rungs: int,
    mat: bpy.types.Material,
    rail_r: float = 0.0034,
    rung_r: float = 0.0024,
) -> None:
    """Twin side rails + evenly spaced rungs between p_bot and p_top along side_dir."""
    hw = width * 0.5
    sx, sy, sz = side_dir
    for si, sign in enumerate((-1.0, 1.0)):
        b0 = (p_bot[0] + sx * hw * sign, p_bot[1] + sy * hw * sign, p_bot[2] + sz * hw * sign)
        t0 = (p_top[0] + sx * hw * sign, p_top[1] + sy * hw * sign, p_top[2] + sz * hw * sign)
        add_rigid_pipe_segment(f"{name}_Rail_{si}", b0, t0, rail_r, mat, vertices=8)
    for ri in range(max(1, rungs)):
        f = (ri + 0.5) / float(max(1, rungs))
        cx = p_bot[0] + (p_top[0] - p_bot[0]) * f
        cy = p_bot[1] + (p_top[1] - p_bot[1]) * f
        cz = p_bot[2] + (p_top[2] - p_bot[2]) * f
        l_p = (cx - sx * hw, cy - sy * hw, cz - sz * hw)
        r_p = (cx + sx * hw, cy + sy * hw, cz + sz * hw)
        add_rigid_pipe_segment(f"{name}_Rung_{ri}", l_p, r_p, rung_r, mat, vertices=6)


def add_bolted_flange(
    name: str,
    radius: float,
    height: float,
    location: tuple[float, float, float],
    mat_flange: bpy.types.Material,
    mat_bolt: bpy.types.Material,
    bolts: int = 8,
    rotation: tuple[float, float, float] = (0.0, 0.0, 0.0),
) -> bpy.types.Object:
    """Cylindrical flange collar studded with evenly spaced hex bolts."""
    fl = add_cyl(name, radius, height, location, mat_flange, rotation=rotation, vertices=max(12, bolts * 2))
    bolt_r = max(0.0020, radius * 0.08)
    ring_r = radius * 0.84
    for bi in range(bolts):
        a = 2.0 * math.pi * bi / float(bolts)
        b = add_cyl(
            f"{name}_Bolt_{bi}",
            bolt_r,
            height * 1.45,
            (math.cos(a) * ring_r, math.sin(a) * ring_r, 0.0),
            mat_bolt,
            vertices=6,
        )
        b.parent = fl
    return fl


def add_lattice_tower(
    name: str,
    base_xy: tuple[float, float],
    z0: float,
    height: float,
    r_bot: float,
    r_top: float,
    tiers: int,
    mat_a: bpy.types.Material,
    mat_b: bpy.types.Material | None = None,
    leg_r: float = 0.006,
    brace_r: float = 0.0028,
    phase_deg: float = 45.0,
) -> tuple[list[tuple[float, float, float]], list[tuple[float, float, float]]]:
    """4-leg tapered open steel truss with alternating horizontal rings and X-bracing."""
    cx, cy = base_xy
    alt = mat_b or mat_a
    corners_bot, corners_top = [], []
    for k in range(4):
        ang = math.radians(k * 90.0 + phase_deg)
        ca, sa = math.cos(ang), math.sin(ang)
        pb = (cx + ca * r_bot, cy + sa * r_bot, z0)
        pt = (cx + ca * r_top, cy + sa * r_top, z0 + height)
        corners_bot.append(pb)
        corners_top.append(pt)
        add_rigid_pipe_segment(f"{name}_Leg_{k}", pb, pt, leg_r, mat_a if k % 2 == 0 else alt, vertices=6)

    for ti in range(tiers):
        u0 = ti / float(tiers)
        u1 = (ti + 1) / float(tiers)
        t_mat = alt if ti % 2 == 0 else mat_a
        for k in range(4):
            kn = (k + 1) % 4
            a0 = tuple(corners_bot[k][c] + (corners_top[k][c] - corners_bot[k][c]) * u0 for c in range(3))
            b0 = tuple(corners_bot[kn][c] + (corners_top[kn][c] - corners_bot[kn][c]) * u0 for c in range(3))
            a1 = tuple(corners_bot[k][c] + (corners_top[k][c] - corners_bot[k][c]) * u1 for c in range(3))
            b1 = tuple(corners_bot[kn][c] + (corners_top[kn][c] - corners_bot[kn][c]) * u1 for c in range(3))
            if ti > 0:
                add_rigid_pipe_segment(f"{name}_H_{ti}_{k}", a0, b0, brace_r * 1.25, t_mat, vertices=6)
            add_rigid_pipe_segment(f"{name}_X1_{ti}_{k}", a0, b1, brace_r, t_mat, vertices=6)
            add_rigid_pipe_segment(f"{name}_X2_{ti}_{k}", b0, a1, brace_r, t_mat, vertices=6)
    # Top cap ring
    for k in range(4):
        kn = (k + 1) % 4
        add_rigid_pipe_segment(f"{name}_Top_{k}", corners_top[k], corners_top[kn], brace_r * 1.35, mat_a, vertices=6)
    return corners_bot, corners_top


def add_industrial_drum(
    name: str,
    x: float,
    y: float,
    r: float,
    h: float,
    m_body: bpy.types.Material,
    m_band: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_steel: bpy.types.Material,
    z_base: float = 0.006,
) -> None:
    """Detailed industrial cargo drum with chime rims, rolling hoops, painted band, and bung cap."""
    add_cyl(f"{name}_Body", r, h, (x, y, h * 0.5 + z_base), m_body, vertices=18)
    for bi, bz in enumerate((z_base + 0.002, z_base + h - 0.002)):
        add_torus(f"{name}_Chime_{bi}", r * 1.03, max(0.0018, r * 0.11), (x, y, bz), m_dark, major_seg=18, minor_seg=6)
    for hi, hf in enumerate((0.34, 0.68)):
        add_torus(f"{name}_Hoop_{hi}", r * 1.04, max(0.0016, r * 0.10), (x, y, z_base + h * hf), m_dark, major_seg=18, minor_seg=6)
    add_cyl(f"{name}_Band", r * 1.025, h * 0.19, (x, y, z_base + h * 0.52), m_band, vertices=18)
    add_cyl(f"{name}_Bung", r * 0.22, 0.008, (x + r * 0.38, y, z_base + h + 0.003), m_steel, vertices=8)


def add_curved_meridian_rib(
    name: str,
    cx: float,
    cy: float,
    r: float,
    z0: float,
    z_scale: float,
    theta: float,
    phi_start: float,
    phi_end: float,
    width: float,
    thick: float,
    mat: bpy.types.Material,
    steps: int = 12,
) -> bpy.types.Object:
    """Solid bmesh curved armor rib hugging the exact contour of an ellipsoid dome."""
    import bmesh

    def _pt(rad: float, phi: float) -> tuple[float, float, float]:
        cp, sp = math.cos(phi), math.sin(phi)
        return (cx + math.cos(theta) * rad * cp, cy + math.sin(theta) * rad * cp, z0 + rad * sp * z_scale)

    bm = bmesh.new()
    tx, ty = -math.sin(theta), math.cos(theta)
    hw = width * 0.5
    rings = []
    for i in range(steps + 1):
        u = i / float(steps)
        phi = phi_start + (phi_end - phi_start) * u
        px, py, pz = _pt(r - 0.002, phi)
        ox, oy, oz = _pt(r + thick, phi)
        rings.append([
            bm.verts.new((px - tx * hw, py - ty * hw, pz)),
            bm.verts.new((px + tx * hw, py + ty * hw, pz)),
            bm.verts.new((ox + tx * hw, oy + ty * hw, oz)),
            bm.verts.new((ox - tx * hw, oy - ty * hw, oz)),
        ])
    for i in range(steps):
        a, b = rings[i], rings[i + 1]
        for k in range(4):
            kn = (k + 1) % 4
            bm.faces.new((a[k], a[kn], b[kn], b[k]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(f"{name}_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    iso.link_obj(obj)
    obj.data.materials.append(mat)
    iso.set_smooth(obj, 36.0)
    return obj


def add_catwalk(
    name: str,
    center: tuple[float, float, float],
    length: float,
    width: float,
    rail_sides: tuple[str, ...],
    m_grate: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_rail: bpy.types.Material,
    rotation_z: float = 0.0,
) -> bpy.types.Object:
    """Grated steel catwalk with crossbars, posts, and double handrails."""
    root = bpy.data.objects.new(name, None)
    root.location = center
    root.rotation_euler = (0.0, 0.0, rotation_z)
    iso.link_obj(root)

    deck = iso.add_cube(f"{name}_Deck", scale=(length, width, 0.006), location=(0.0, 0.0, 0.0), mat=m_grate, bevel=0.001)
    deck.parent = root
    n_bars = max(3, int(round(length / 0.022)))
    for gi in range(n_bars):
        bx = -length * 0.45 + (length * 0.90) * (gi / float(max(1, n_bars - 1)))
        bar = iso.add_cube(f"{name}_Bar_{gi}", scale=(0.003, width * 0.94, 0.008), location=(bx, 0.0, 0.001), mat=m_dark, bevel=0.0005)
        bar.parent = root

    for side_tag in rail_sides:
        sy = -width * 0.46 if side_tag in ("S", "F", "-") else width * 0.46
        n_posts = max(2, int(round(length / 0.044)) + 1)
        for pi in range(n_posts):
            px = -length * 0.48 + (length * 0.96) * (pi / float(max(1, n_posts - 1)))
            post = add_cyl(f"{name}_Post_{side_tag}_{pi}", 0.0024, 0.028, (px, sy, 0.014), m_rail, vertices=6)
            post.parent = root
        for rz, rr, rm, rtag in ((0.028, 0.0026, m_rail, "Top"), (0.014, 0.0018, m_dark, "Mid")):
            rail = add_cyl(f"{name}_Rail_{side_tag}_{rtag}", rr, length * 0.96, (0.0, sy, rz), rm, rotation=(0.0, math.pi * 0.5, 0.0), vertices=6)
            rail.parent = root
    return root


def add_glass_window_band(
    name: str,
    center: tuple[float, float, float],
    radius: float,
    height: float,
    mullions: int,
    m_glass: bpy.types.Material,
    m_mullion: bpy.types.Material,
    m_interior_glow: bpy.types.Material,
    light_color: tuple[float, float, float] | None = None,
    light_energy: float = 0.0,
    core_ratio: float = 0.78,
) -> bpy.types.Object:
    """Recessed glowing interior core + optional point light + shadowless Fresnel glass + mullions."""
    cx, cy, cz = center
    add_cyl(f"{name}_Core", radius * core_ratio, height * 0.86, (cx, cy, cz), m_interior_glow, vertices=max(18, mullions * 2))
    glass = add_cyl(f"{name}_Glass", radius, height, (cx, cy, cz), m_glass, vertices=max(24, mullions * 2))
    glass.visible_shadow = False
    for k in range(mullions):
        a = 2.0 * math.pi * k / float(mullions)
        iso.add_cube(
            f"{name}_Mull_{k}",
            scale=(max(0.006, radius * 0.095), max(0.006, radius * 0.095), height * 1.06),
            location=(cx + math.cos(a) * radius, cy + math.sin(a) * radius, cz),
            rotation=(0.0, 0.0, a),
            mat=m_mullion,
            bevel=0.001,
        )
    if light_color is not None and light_energy > 0.0:
        ld = bpy.data.lights.new(f"{name}_Light", type="POINT")
        ld.color = light_color
        ld.energy = light_energy
        ld.shadow_soft_size = max(0.02, radius * 0.40)
        lo = bpy.data.objects.new(f"{name}_Light", ld)
        lo.location = (cx, cy, cz + height * 0.15)
        iso.link_obj(lo)
    return glass


def add_hero_seed_legs(
    m_hull: bpy.types.Material,
    m_dark: bpy.types.Material,
    m_rib: bpy.types.Material,
    m_win: bpy.types.Material,
    m_trim: bpy.types.Material | None = None,
    m_apron: bpy.types.Material | None = None,
    m_tube_steel: bpy.types.Material | None = None,
    m_tube_dark: bpy.types.Material | None = None,
) -> None:
    """Hero-tier SEED foundation legs using pixel-flush ground-clipped colony tube arms
    (replacing add_tube_stub), concrete footing pads, bolted gussets, and sharp corrugated ribs."""
    trim_mat = m_trim or m_dark
    apron_mat = m_apron or m_trim or m_dark
    t_steel = m_tube_steel or m_hull
    t_dark = m_tube_dark or m_dark

    add_cyl("CorePlinth", 0.268, 0.215, (0, 0, 0.108), m_dark, vertices=16)
    add_cyl("CorePlinthFoot", 0.285, 0.018, (0, 0, 0.009), apron_mat, vertices=16)
    for k in range(4):
        ang = math.radians(k * 90 + 45)
        dx, dy = math.cos(ang), math.sin(ang)
        iso.add_cube(
            f"CoreGusset_{k}",
            scale=(0.125, 0.038, 0.155),
            location=(dx * 0.236, dy * 0.236, 0.088),
            rotation=(0.0, 0.28, ang),
            mat=trim_mat,
            bevel=0.004,
        )
        # Rivet bolt bosses along gusset face
        for bi, bz in enumerate((0.045, 0.092, 0.135)):
            add_cyl(
                f"GussetBolt_{k}_{bi}",
                0.0045, 0.010,
                (dx * (0.275 - bz * 0.24), dy * (0.275 - bz * 0.24), bz),
                m_rib, rotation=(0.0, math.pi * 0.5 + 0.28, ang), vertices=6,
            )

    for d_idx, d_name in enumerate(("E", "N", "W", "S")):
        ang = math.radians(d_idx * 90)
        dx, dy = math.cos(ang), math.sin(ang)
        px, py = -dy, dx

        # Pixel-flush ground-clipped colony tube arm matching build_tubes_hd.py
        add_flush_colony_tube_arm(
            f"SeedLegArm_{d_name}", d_name, start_r=0.335, end_r=0.495,
            m_steel=t_steel, m_dark=t_dark, m_win=m_win,
            m_apron=apron_mat, add_sleeve=False, add_window=True, add_end_cap=True, win_r_offset=0.082,
        )

        # Concrete base pad flange under buttress leg
        iso.add_cube(
            f"LegBase_{d_name}",
            scale=(0.24, 0.180, 0.018),
            location=(dx * 0.255, dy * 0.255, 0.009),
            rotation=(0.0, 0.0, ang),
            mat=apron_mat,
            bevel=0.002,
        )

        # Main sloped dark buttress housing connecting core down to tube collar
        iso.add_cube(
            f"LegSlope_{d_name}",
            scale=(0.248, 0.150, 0.110),
            location=(dx * 0.244, dy * 0.244, 0.102),
            rotation=(0.0, 0.54, ang),
            mat=m_dark,
            bevel=0.008,
        )

        # 8 crisp longitudinal corrugated ribs running down the slope
        for r_idx in range(8):
            off = -0.061 + r_idx * (0.122 / 7.0)
            iso.add_cube(
                f"LegLongRib_{d_name}_{r_idx}",
                scale=(0.246, 0.0098, 0.025),
                location=(dx * 0.244 + px * off, dy * 0.244 + py * off, 0.172),
                rotation=(0.0, 0.54, ang),
                mat=m_rib,
                bevel=0.001,
            )

        # Heavy bolted collar separating ribbed ramp from flush tube arm
        iso.add_cube(
            f"LegCollar_{d_name}",
            scale=(0.036, 0.164, 0.090),
            location=(dx * 0.340, dy * 0.340, 0.045),
            rotation=(0.0, 0.0, ang),
            mat=m_dark,
            bevel=0.005,
        )
        for side in (-1.0, 1.0):
            for bz in (0.026, 0.062):
                add_cyl(
                    f"LegBolt_{d_name}_{int(side)}_{bz:.2f}",
                    0.0042, 0.012,
                    (dx * 0.354 + px * side * 0.068, dy * 0.354 + py * side * 0.068, bz),
                    m_rib, rotation=(0.0, math.pi * 0.5, ang), vertices=6,
                )


