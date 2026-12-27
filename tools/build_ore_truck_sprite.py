#!/usr/bin/env python3
"""Render a 3D-projected 8-directional animated isometric Ore Haul Truck spritesheet.

Atlas: assets/robots/ore_truck.png (160x512 = 4 cols x 16 rows of 40x32 px)
  row = (0 if loaded else 8) + dirIndex   (dirIndex 0..7: E, SE, S, SW, W, NW, N, NE)
  col = animFrame                         (0..3: rolling wheels + amber roof beacon + subtle bounce)
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path

from PIL import Image, ImageDraw

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_PNG = REPO_ROOT / "assets" / "robots" / "ore_truck.png"

CELL_W, CELL_H = 40, 32
SS = 4  # 4x supersampling -> 160x128 downscaled via Lanczos to 40x32
RW, RH = CELL_W * SS, CELL_H * SS

# Match OPHD isometric plane (TileSize = 128x55 -> y compression ~0.43)
DIR_NAMES = ["E", "SE", "S", "SW", "W", "NW", "N", "NE"]
# Screen angle of travel in radians for each heading index
DIR_SCREEN_ANGLES = [i * math.pi / 4.0 for i in range(8)]

# Upper-left directional light vector (matching OPHD structures)
LIGHT_X, LIGHT_Y, LIGHT_Z = -0.52, -0.45, 0.72
LIGHT_LEN = math.sqrt(LIGHT_X**2 + LIGHT_Y**2 + LIGHT_Z**2)
LIGHT = (LIGHT_X / LIGHT_LEN, LIGHT_Y / LIGHT_LEN, LIGHT_Z / LIGHT_LEN)

# Ground-plane screen aspect (world y compressed relative to world x)
ISO_Y_SCALE = 0.56
Z_SCALE = 0.92


def v_add(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def v_sub(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def v_cross(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def v_norm(a: tuple[float, float, float]) -> tuple[float, float, float]:
    ln = math.sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2])
    if ln < 1e-8:
        return (0.0, 0.0, 1.0)
    return (a[0] / ln, a[1] / ln, a[2] / ln)


def v_dot(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def world_yaw_for_screen_angle(screen_ang: float) -> float:
    """Compute world yaw such that projected forward vector matches screen_ang."""
    dx = math.cos(screen_ang)
    dy = math.sin(screen_ang) / ISO_Y_SCALE
    return math.atan2(dy, dx)


def rotate_z(p: tuple[float, float, float], yaw: float) -> tuple[float, float, float]:
    c, s = math.cos(yaw), math.sin(yaw)
    return (p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2])


def project(p: tuple[float, float, float], cx: float, cy: float) -> tuple[float, float]:
    return (cx + p[0], cy + p[1] * ISO_Y_SCALE - p[2] * Z_SCALE)


def depth_key(pts_w: list[tuple[float, float, float]]) -> float:
    # Painter's algorithm: larger world y and larger z draw later (closer to camera/top)
    avg_y = sum(p[1] for p in pts_w) / len(pts_w)
    avg_z = sum(p[2] for p in pts_w) / len(pts_w)
    return avg_y + avg_z * 0.65


def shade_color(
    base_rgb: tuple[int, int, int],
    normal: tuple[float, float, float],
    ambient: float = 0.42,
    diffuse: float = 0.68,
    alpha: int = 255,
) -> tuple[int, int, int, int]:
    ndotl = max(0.0, v_dot(v_norm(normal), LIGHT))
    f = ambient + diffuse * ndotl
    return (
        max(0, min(255, int(base_rgb[0] * f))),
        max(0, min(255, int(base_rgb[1] * f))),
        max(0, min(255, int(base_rgb[2] * f))),
        alpha,
    )


def add_box(
    faces: list[tuple[float, list[tuple[float, float, float]], tuple[int, int, int, int], tuple[int, int, int, int] | None]],
    yaw: float,
    x0: float, x1: float,
    y0: float, y1: float,
    z0: float, z1: float,
    colors: tuple[int, int, int] | dict[str, tuple[int, int, int]],
    outline: tuple[int, int, int, int] | None = (18, 24, 32, 180),
    unlit_faces: set[str] | None = None,
    bounce_z: float = 0.0,
) -> None:
    v = [
        rotate_z((x0, y0, z0 + bounce_z), yaw),  # 0
        rotate_z((x1, y0, z0 + bounce_z), yaw),  # 1
        rotate_z((x1, y1, z0 + bounce_z), yaw),  # 2
        rotate_z((x0, y1, z0 + bounce_z), yaw),  # 3
        rotate_z((x0, y0, z1 + bounce_z), yaw),  # 4
        rotate_z((x1, y0, z1 + bounce_z), yaw),  # 5
        rotate_z((x1, y1, z1 + bounce_z), yaw),  # 6
        rotate_z((x0, y1, z1 + bounce_z), yaw),  # 7
    ]
    quads = [
        ("bottom", [v[0], v[3], v[2], v[1]]),
        ("top",    [v[4], v[5], v[6], v[7]]),
        ("front",  [v[1], v[2], v[6], v[5]]),
        ("back",   [v[3], v[0], v[4], v[7]]),
        ("right",  [v[2], v[3], v[7], v[6]]),
        ("left",   [v[0], v[1], v[5], v[4]]),
    ]
    for name, q in quads:
        # Backface cull in projected space (view is from +Y, +Z looking down)
        e1 = v_sub(q[1], q[0])
        e2 = v_sub(q[2], q[0])
        n = v_norm(v_cross(e1, e2))
        view_dot = n[1] * 0.72 + n[2] * 0.69
        if view_dot <= -0.02 and name != "top":
            continue
        c = colors[name] if isinstance(colors, dict) else colors
        if unlit_faces and name in unlit_faces:
            rgba = (c[0], c[1], c[2], 255)
        else:
            rgba = shade_color(c, n)
        faces.append((depth_key(q), q, rgba, outline))


def render_truck_frame(dir_index: int, anim_frame: int, loaded: bool) -> Image.Image:
    im = Image.new("RGBA", (RW, RH), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    yaw = world_yaw_for_screen_angle(DIR_SCREEN_ANGLES[dir_index])
    cx = RW * 0.50
    cy = RH * 0.64

    # Subtle alternating suspension hum on body (wheels stay grounded)
    bounce = (0.35 if anim_frame % 2 == 1 else 0.0) * SS
    s = float(SS)

    # 1. Soft elliptical ground shadow
    sh_pts = []
    for k in range(16):
        a = k * 2.0 * math.pi / 16.0
        lp = (math.cos(a) * 14.5 * s, math.sin(a) * 7.8 * s, 0.0)
        wp = rotate_z(lp, yaw)
        sh_pts.append(project((wp[0] + 1.5 * s, wp[1] + 1.0 * s, 0.0), cx, cy))
    d.polygon(sh_pts, fill=(8, 12, 18, 125))

    # 2. Subtle warm headlight cone ahead of front bumper
    hl_local = [
        (11.5 * s, -3.5 * s, 0.2 * s),
        (11.5 * s, 3.5 * s, 0.2 * s),
        (21.0 * s, 6.2 * s, 0.0),
        (21.0 * s, -6.2 * s, 0.0),
    ]
    hl_proj = [project(rotate_z(p, yaw), cx, cy) for p in hl_local]
    d.polygon(hl_proj, fill=(255, 244, 198, 42))

    faces: list[tuple[float, list[tuple[float, float, float]], tuple[int, int, int, int], tuple[int, int, int, int] | None]] = []

    # 3. 6 rugged rover wheels (3 per side) with rotating tread highlights
    wheel_xs = (-8.2 * s, -1.2 * s, 6.2 * s)
    tread_shift = (anim_frame % 4) / 4.0
    for side in (-1.0, 1.0):
        wy0 = (side * 5.2 - 1.5) * s
        wy1 = (side * 5.2 + 1.5) * s
        for wi, wx in enumerate(wheel_xs):
            tread_bright = (anim_frame + wi) % 2 == 0
            w_col = (54, 60, 68) if tread_bright else (38, 42, 48)
            add_box(faces, yaw, wx - 2.3 * s, wx + 2.3 * s, wy0, wy1, 0.0, 4.4 * s, w_col, outline=(16, 20, 26, 220))
            # Metallic hubcap strip that subtly oscillates across frames
            hub_z = (1.6 + 0.5 * math.sin((tread_shift + wi * 0.25) * 2.0 * math.pi)) * s
            hy0 = (side * 6.75 - 0.15) * s
            hy1 = (side * 6.75 + 0.15) * s
            add_box(faces, yaw, wx - 0.9 * s, wx + 0.9 * s, hy0, hy1, hub_z, hub_z + 1.2 * s, (150, 162, 176), outline=None)

    # 4. Lower armored chassis & yellow-amber safety bumper trim
    add_box(faces, yaw, -11.5 * s, 11.4 * s, -5.0 * s, 5.0 * s, 2.2 * s, 5.2 * s, (68, 78, 92), bounce_z=bounce)
    add_box(faces, yaw, -11.8 * s, 11.8 * s, -5.25 * s, 5.25 * s, 3.0 * s, 4.0 * s, (226, 172, 54), outline=(40, 32, 16, 160), bounce_z=bounce)

    # 5. Forward armored cab + glowing cyan cockpit visor
    cab_cols = {
        "top": (124, 138, 156),
        "front": (108, 122, 140),
        "left": (96, 110, 126),
        "right": (96, 110, 126),
        "back": (82, 94, 110),
        "bottom": (56, 64, 76),
    }
    add_box(faces, yaw, 3.6 * s, 11.0 * s, -4.6 * s, 4.6 * s, 4.8 * s, 10.6 * s, cab_cols, bounce_z=bounce)
    # Glowing cyan visor wrapping front & front corners
    add_box(faces, yaw, 9.8 * s, 11.25 * s, -3.7 * s, 3.7 * s, 7.0 * s, 9.3 * s, (96, 224, 255), outline=(28, 86, 116, 220), unlit_faces={"front"}, bounce_z=bounce)
    # Roof cargo rack / beacon housing
    add_box(faces, yaw, 4.6 * s, 8.6 * s, -3.4 * s, 3.4 * s, 10.4 * s, 11.4 * s, (78, 90, 106), bounce_z=bounce)

    # 6. Cargo bed: Loaded (heaped raw ore chunks) vs Empty (recessed dark steel bed)
    if loaded:
        bed_outer = {
            "top": (140, 112, 68),
            "front": (98, 108, 120),
            "back": (88, 96, 108),
            "left": (104, 114, 126),
            "right": (104, 114, 126),
            "bottom": (58, 66, 76),
        }
        add_box(faces, yaw, -11.4 * s, 3.0 * s, -5.0 * s, 5.0 * s, 4.8 * s, 9.6 * s, bed_outer, bounce_z=bounce)
        # Heaped faceted copper/amber/gold raw ore chunks
        ore_chunks = [
            (-9.2, -3.2, -2.6, 3.2, 8.8, 12.2, (196, 124, 52)),
            (-4.2, 2.2, -3.4, 2.4, 8.6, 13.0, (232, 162, 64)),
            (-6.8, -0.4, -0.2, 4.0, 9.0, 12.5, (176, 106, 44)),
            (-2.0, 2.4, 0.2, 3.8, 8.8, 11.8, (246, 192, 82)),
        ]
        for x0, x1, y0, y1, z0, z1, col in ore_chunks:
            add_box(faces, yaw, x0 * s, x1 * s, y0 * s, y1 * s, z0 * s, z1 * s, col, outline=(54, 34, 16, 160), bounce_z=bounce)
    else:
        # Empty ribbed open bed walls
        wall_col = (94, 106, 120)
        floor_col = (44, 52, 62)
        add_box(faces, yaw, -11.4 * s, 3.0 * s, -5.0 * s, 5.0 * s, 4.8 * s, 6.2 * s, floor_col, bounce_z=bounce)
        add_box(faces, yaw, -11.4 * s, 3.0 * s, -5.0 * s, -3.8 * s, 6.0 * s, 9.4 * s, wall_col, bounce_z=bounce)
        add_box(faces, yaw, -11.4 * s, 3.0 * s, 3.8 * s, 5.0 * s, 6.0 * s, 9.4 * s, wall_col, bounce_z=bounce)
        add_box(faces, yaw, -11.4 * s, -10.2 * s, -4.0 * s, 4.0 * s, 6.0 * s, 9.4 * s, wall_col, bounce_z=bounce)
        add_box(faces, yaw, 1.8 * s, 3.0 * s, -4.0 * s, 4.0 * s, 6.0 * s, 9.4 * s, wall_col, bounce_z=bounce)

    # 7. Tiny red rear brake / marker lights
    add_box(faces, yaw, -11.75 * s, -11.3 * s, -4.2 * s, -2.8 * s, 5.4 * s, 6.6 * s, (238, 72, 64), outline=None, unlit_faces={"back"}, bounce_z=bounce)
    add_box(faces, yaw, -11.75 * s, -11.3 * s, 2.8 * s, 4.2 * s, 5.4 * s, 6.6 * s, (238, 72, 64), outline=None, unlit_faces={"back"}, bounce_z=bounce)

    # Painter's algorithm sort & rasterize
    faces.sort(key=lambda item: item[0])
    for _, q_w, rgba, outline in faces:
        pts_2d = [project(p, cx, cy) for p in q_w]
        d.polygon(pts_2d, fill=rgba, outline=outline)

    # 8. Flashing amber roof beacon strobe
    beacon_pos = project(rotate_z((6.6 * s, 0.0, 12.2 * s + bounce), yaw), cx, cy)
    bx, by = beacon_pos
    pulse = [1.0, 0.45, 0.15, 0.55][anim_frame]
    halo_r = (3.4 + 1.8 * pulse) * s * 0.55
    core_r = (1.6 + 0.5 * pulse) * s * 0.55
    d.ellipse([bx - halo_r, by - halo_r, bx + halo_r, by + halo_r], fill=(255, 168, 48, int(40 + pulse * 105)))
    d.ellipse([bx - core_r, by - core_r, bx + core_r, by + core_r], fill=(255, 226, 130, int(130 + pulse * 120)))

    return im.resize((CELL_W, CELL_H), Image.Resampling.LANCZOS)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview", type=Path, default=None)
    args = parser.parse_args()

    OUT_PNG.parent.mkdir(parents=True, exist_ok=True)
    atlas = Image.new("RGBA", (CELL_W * 4, CELL_H * 16), (0, 0, 0, 0))

    for state_idx, loaded in enumerate((True, False)):
        for dir_idx in range(8):
            row = state_idx * 8 + dir_idx
            for frame_idx in range(4):
                sprite = render_truck_frame(dir_idx, frame_idx, loaded)
                atlas.alpha_composite(sprite, (frame_idx * CELL_W, row * CELL_H))

    atlas.save(OUT_PNG, "PNG", optimize=True)
    print(f"Saved {OUT_PNG} ({atlas.size[0]}x{atlas.size[1]}, {OUT_PNG.stat().st_size // 1024} KiB)")

    if args.preview is not None:
        scale = 3
        pw = 24 + 4 * (CELL_W * scale + 8)
        ph = 32 + 8 * (CELL_H * scale + 6)
        sheet = Image.new("RGBA", (pw * 2 + 12, ph), (22, 26, 34, 255))
        d = ImageDraw.Draw(sheet)

        for state_idx, (loaded, title, title_col) in enumerate((
            (True, "LOADED ORE TRUCK (8 dir x 4 frames, 3x zoom)", (246, 198, 92, 255)),
            (False, "EMPTY ORE TRUCK (8 dir x 4 frames, 3x zoom)", (168, 210, 245, 255)),
        )):
            ox = 8 + state_idx * (pw + 4)
            d.text((ox, 8), title, fill=title_col)
            for dir_idx in range(8):
                row = state_idx * 8 + dir_idx
                y = 28 + dir_idx * (CELL_H * scale + 6)
                d.text((ox, y + 36), DIR_NAMES[dir_idx], fill=(170, 188, 210, 255))
                for f_idx in range(4):
                    tile = atlas.crop((f_idx * CELL_W, row * CELL_H, (f_idx + 1) * CELL_W, (row + 1) * CELL_H))
                    up = tile.resize((CELL_W * scale, CELL_H * scale), Image.Resampling.NEAREST)
                    x = ox + 22 + f_idx * (CELL_W * scale + 8)
                    # Subtle road-tile checker background
                    d.rectangle([x, y, x + CELL_W * scale - 1, y + CELL_H * scale - 1], fill=(56, 46, 36, 255), outline=(44, 58, 76, 255))
                    sheet.alpha_composite(up, (x, y))

        args.preview.parent.mkdir(parents=True, exist_ok=True)
        sheet.convert("RGB").save(args.preview, "PNG", optimize=True)
        print(f"Saved preview: {args.preview}")


if __name__ == "__main__":
    main()
