#!/usr/bin/env python3
"""Generate a crisp 16-frame looping Command Center animation directly on top of
the untouched data/structures/command_center.png base sprite.

Animates:
  - 3D-projected, 4x supersampled parabolic radar dish rotating a full 360 deg
    with z-buffered feedhorn boom and cyan receiver tip.
  - Subtle pulsing red spire beacon (core highlight + tight 1px glow).
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path

from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
BASE_PNG = REPO_ROOT / "data" / "structures" / "command_center.png"
OUT_PNG = REPO_ROOT / "assets" / "structures" / "command_center_anim.png"
OUT_SPRITE = REPO_ROOT / "assets" / "structures" / "command_center.sprite"

NUM_FRAMES = 16
FRAME_DELAY_MS = 105
TILE_W = 128
TILE_H = 128

# Patch coordinates around the right-side radar tower dish
PATCH_X0 = 92
PATCH_Y0 = 56
PATCH_W = 28
PATCH_H = 26
SS = 4  # 4x supersampling

PIVOT_X = 104.5
PIVOT_Y = 72.5


def normalize(v: tuple[float, float, float]) -> tuple[float, float, float]:
    l = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    if l < 1e-9:
        return (0.0, 0.0, 1.0)
    return (v[0] / l, v[1] / l, v[2] / l)


def dot(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def clamp_byte(v: float) -> int:
    iv = round(v)
    return 0 if iv < 0 else (255 if iv > 255 else iv)


def premultiply_rgba(im: Image.Image) -> Image.Image:
    r, g, b, a = im.convert("RGBA").split()
    ab = a.tobytes()

    def pm(band: Image.Image) -> Image.Image:
        sb = band.tobytes()
        out = bytearray(len(sb))
        for i, av in enumerate(ab):
            if av == 255:
                out[i] = sb[i]
            elif av > 0:
                out[i] = (sb[i] * av + 127) // 255
        return Image.frombytes("L", im.size, bytes(out))

    return Image.merge("RGBA", (pm(r), pm(g), pm(b), a))


def unpremultiply_rgba(im: Image.Image, alpha_floor: int = 8) -> Image.Image:
    r, g, b, a = im.convert("RGBA").split()
    ab, rb, gb, bb = a.tobytes(), r.tobytes(), g.tobytes(), b.tobytes()
    n = len(ab)
    ro, go, bo, ao = bytearray(n), bytearray(n), bytearray(n), bytearray(n)
    for i in range(n):
        av = ab[i]
        if av < alpha_floor:
            continue
        ao[i] = av
        if av == 255:
            ro[i], go[i], bo[i] = rb[i], gb[i], bb[i]
        else:
            ro[i] = min(255, (rb[i] * 255 + av // 2) // av)
            go[i] = min(255, (gb[i] * 255 + av // 2) // av)
            bo[i] = min(255, (bb[i] * 255 + av // 2) // av)
    return Image.merge(
        "RGBA",
        (
            Image.frombytes("L", im.size, bytes(ro)),
            Image.frombytes("L", im.size, bytes(go)),
            Image.frombytes("L", im.size, bytes(bo)),
            Image.frombytes("L", im.size, bytes(ao)),
        ),
    )


def prepare_clean_base(src: Image.Image) -> Image.Image:
    """Erase only the static radar dish and restore the dark dome cap curve."""
    base = src.copy().convert("RGBA")
    px = base.load()

    # Clear the upper static dish + boom pixels cleanly
    for y in range(62, 73):
        for x in range(97, 114):
            px[x, y] = (0, 0, 0, 0)

    # Clear the small bright dish lip overlapping the dark pedestal dome at y=73..74
    for x in range(104, 110):
        px[x, 73] = (0, 0, 0, 0)
    for x in range(106, 110):
        px[x, 74] = (0, 0, 0, 0)

    # Smoothly reconstruct the pedestal dome cap at y=73..74 from left-side symmetry
    # Center of pedestal dome cap is roughly x=104.5
    dome_fill = {
        73: {104: (64, 70, 76, 255), 105: (52, 58, 64, 255), 106: (40, 46, 52, 255), 107: (28, 32, 38, 255)},
        74: {106: (56, 62, 68, 255), 107: (44, 50, 56, 255), 108: (30, 34, 40, 255), 109: (22, 26, 30, 255)},
    }
    for y, cols in dome_fill.items():
        for x, col in cols.items():
            px[x, y] = col

    # Also soften the adjacent dark dome pixels at y=75 x=106..109 where dish shadow sat
    for x in (106, 107, 108, 109):
        r, g, b, a = px[x, 75]
        if a > 200 and (r + g + b) // 3 > 110:
            factor = 0.62 if x < 108 else 0.50
            px[x, 75] = (round(r * factor), round(g * factor), round(b * factor), a)

    return base


def render_dish_patch(azim_rad: float) -> Image.Image:
    """Render a 4x supersampled 3D parabolic dish, pedestal collar, boom & cyan tip."""
    sw = PATCH_W * SS
    sh = PATCH_H * SS
    img = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
    px = img.load()
    zbuf = [-1e9] * (sw * sh)

    # Dish orientation: azimuth rotates full 360 deg; elevation tilted 34 deg upward
    elev = math.radians(34.0)
    ca, sa = math.cos(azim_rad), math.sin(azim_rad)
    ce, se = math.cos(elev), math.sin(elev)

    # Dish forward normal in world coords (x right, y toward viewer, z up)
    fwd = normalize((ce * ca, ce * sa, se))
    # Horizontal tangent perpendicular to fwd
    right = normalize((-sa, ca, 0.0))
    up = normalize(cross(fwd, right))

    # Isometric camera tilt matching 2:1 view (~28 deg pitch)
    cam_pitch = math.radians(28.0)
    cp, sp = math.cos(cam_pitch), math.sin(cam_pitch)

    # Dish center offset slightly above the pedestal collar pivot
    pivot_wx, pivot_wy, pivot_wz = 0.0, 0.0, 0.0
    dish_cx = pivot_wx + fwd[0] * 0.6
    dish_cy = pivot_wy + fwd[1] * 0.6
    dish_cz = pivot_wz + 3.0

    # Upper-left directional lighting matching OutpostHD sprite palette
    light = normalize((-0.55, 0.45, 0.70))
    view_dir = normalize((0.0, cp, sp))

    def project(wx: float, wy: float, wz: float) -> tuple[float, float, float]:
        sx = (PIVOT_X - PATCH_X0 + wx) * SS
        sy = (PIVOT_Y - PATCH_Y0 - wz * cp + wy * sp) * SS
        sz = wy * cp + wz * sp  # higher = closer to viewer
        return sx, sy, sz

    def plot(sx: float, sy: float, sz: float, col: tuple[int, int, int, int]) -> None:
        ix, iy = int(round(sx)), int(round(sy))
        if 0 <= ix < sw and 0 <= iy < sh:
            idx = iy * sw + ix
            if sz >= zbuf[idx]:
                zbuf[idx] = sz
                px[ix, iy] = col

    def draw_capsule_3d(
        p0: tuple[float, float, float],
        p1: tuple[float, float, float],
        radius: float,
        base_rgb: tuple[int, int, int],
        highlight_rgb: tuple[int, int, int],
    ) -> None:
        s0 = project(*p0)
        s1 = project(*p1)
        dist = math.hypot(s1[0] - s0[0], s1[1] - s0[1])
        steps = max(4, int(dist * 2.0) + 1)
        rr = radius * SS
        ri = int(math.ceil(rr))
        for k in range(steps + 1):
            t = k / steps
            cx = s0[0] + (s1[0] - s0[0]) * t
            cy = s0[1] + (s1[1] - s0[1]) * t
            cz = s0[2] + (s1[2] - s0[2]) * t
            for dy in range(-ri, ri + 1):
                for dx in range(-ri, ri + 1):
                    d2 = dx * dx + dy * dy
                    if d2 <= rr * rr:
                        d_norm = math.sqrt(d2) / max(0.5, rr)
                        shade = 1.0 - 0.35 * d_norm
                        spec = max(0.0, 1.0 - math.hypot(dx / max(1.0, rr) + 0.35, dy / max(1.0, rr) + 0.35))
                        r_c = base_rgb[0] * shade + (highlight_rgb[0] - base_rgb[0]) * spec * 0.6
                        g_c = base_rgb[1] * shade + (highlight_rgb[1] - base_rgb[1]) * spec * 0.6
                        b_c = base_rgb[2] * shade + (highlight_rgb[2] - base_rgb[2]) * spec * 0.6
                        plot(cx + dx, cy + dy, cz + 0.08 * (1.0 - d_norm), (clamp_byte(r_c), clamp_byte(g_c), clamp_byte(b_c), 255))

    # 1. Pedestal turret collar / yoke from pivot up to dish rear hub
    draw_capsule_3d((0.0, 0.0, -0.3), (dish_cx - fwd[0] * 1.1, dish_cy - fwd[1] * 1.1, dish_cz - fwd[2] * 1.1), 0.72, (46, 52, 58), (112, 118, 126))

    # 2. Parabolic dish (constant 3D radius across all 16 angles)
    R = 5.4
    depth = 1.55
    radial_steps = 38
    for ir in range(radial_steps + 1):
        rn = ir / radial_steps
        rad = rn * R
        ang_steps = max(12, int(2.0 * math.pi * max(1.0, rad) * SS * 1.8))
        parab = depth * rn * rn
        for ia in range(ang_steps):
            theta = (2.0 * math.pi * ia) / ang_steps
            ct, st = math.cos(theta), math.sin(theta)
            u = rad * ct
            v = rad * st
            wx = dish_cx + right[0] * u + up[0] * v + fwd[0] * parab
            wy = dish_cy + right[1] * u + up[1] * v + fwd[1] * parab
            wz = dish_cz + right[2] * u + up[2] * v + fwd[2] * parab
            sx, sy, sz = project(wx, wy, wz)

            # Parabolic surface normal pointing toward concave front
            slope = (2.0 * depth * rn) / R
            n_front = normalize((
                fwd[0] - right[0] * slope * ct - up[0] * slope * st,
                fwd[1] - right[1] * slope * ct - up[1] * slope * st,
                fwd[2] - right[2] * slope * ct - up[2] * slope * st,
            ))
            facing_front = dot(n_front, view_dir) >= 0.0
            n = n_front if facing_front else (-n_front[0], -n_front[1], -n_front[2])
            ndotl = max(0.0, dot(n, light))

            # Subtle specular highlight on front concave bowl
            half_v = normalize((light[0] + view_dir[0], light[1] + view_dir[1], light[2] + view_dir[2]))
            spec = max(0.0, dot(n, half_v)) ** 10

            # Crisp rim & faint radial panel seams
            is_rim = rn > 0.90
            is_hub = rn < 0.16
            seam = (abs(math.sin(theta * 3.0)) < 0.07) and rn > 0.22 and rn < 0.90

            if is_rim:
                # Metallic beveled rim visible from all angles
                base_r, base_g, base_b = 70.0 + 135.0 * ndotl, 76.0 + 135.0 * ndotl, 82.0 + 135.0 * ndotl
            elif is_hub:
                base_r, base_g, base_b = 34.0 + 52.0 * ndotl, 38.0 + 54.0 * ndotl, 44.0 + 58.0 * ndotl
            elif facing_front:
                # Concave steel grey dish face matching original sprite
                base_r = 78.0 + 124.0 * ndotl + 34.0 * spec
                base_g = 84.0 + 126.0 * ndotl + 34.0 * spec
                base_b = 90.0 + 128.0 * ndotl + 36.0 * spec
                if seam:
                    base_r *= 0.80
                    base_g *= 0.80
                    base_b *= 0.80
            else:
                # Darker convex gunmetal shell so rear angles read clearly
                base_r = 38.0 + 72.0 * ndotl + 14.0 * spec
                base_g = 43.0 + 74.0 * ndotl + 14.0 * spec
                base_b = 49.0 + 78.0 * ndotl + 16.0 * spec
                if seam:
                    base_r *= 0.78
                    base_g *= 0.78
                    base_b *= 0.78

            # Slight ambient occlusion deep in the concave center
            if facing_front and not is_rim:
                ao = 0.84 + 0.16 * rn
                base_r *= ao
                base_g *= ao
                base_b *= ao

            col = (clamp_byte(base_r), clamp_byte(base_g), clamp_byte(base_b), 255)
            plot(sx, sy, sz, col)
            # Small thickness offset behind dish so shell looks solid at edge-on angles
            if is_rim:
                bx, by, bz = project(wx - fwd[0] * 0.45, wy - fwd[1] * 0.45, wz - fwd[2] * 0.45)
                plot(bx, by, bz, (clamp_byte(base_r * 0.65), clamp_byte(base_g * 0.65), clamp_byte(base_b * 0.65), 255))

    # 3. Feedhorn boom + cyan receiver tip along dish forward normal
    tip_len = 5.4
    tip_pos = (dish_cx + fwd[0] * tip_len, dish_cy + fwd[1] * tip_len, dish_cz + fwd[2] * tip_len)
    draw_capsule_3d((dish_cx, dish_cy, dish_cz), tip_pos, 0.34, (40, 44, 50), (118, 126, 134))
    draw_capsule_3d(
        (dish_cx + fwd[0] * (tip_len - 0.55), dish_cy + fwd[1] * (tip_len - 0.55), dish_cz + fwd[2] * (tip_len - 0.55)),
        (dish_cx + fwd[0] * (tip_len + 0.35), dish_cy + fwd[1] * (tip_len + 0.35), dish_cz + fwd[2] * (tip_len + 0.35)),
        0.58,
        (28, 165, 190),
        (165, 250, 255),
    )

    pm = premultiply_rgba(img)
    down = pm.resize((PATCH_W, PATCH_H), Image.Resampling.LANCZOS)
    return unpremultiply_rgba(down, alpha_floor=10)


def apply_beacon_pulse(frame: Image.Image, phase: float) -> None:
    """Subtle, crisp sinusoidal pulse on the existing red spire beacon (x=63..65, y=49..52)."""
    pulse = 0.5 + 0.5 * math.sin(phase)  # 0..1
    glow = Image.new("RGBA", frame.size, (0, 0, 0, 0))
    gp = glow.load()
    fp = frame.load()

    # Core boost on the red beacon cap pixels
    core_gain = pulse * 0.55
    for y in range(49, 54):
        for x in range(62, 67):
            r, g, b, a = fp[x, y]
            if a > 120 and r > 150 and g < 110:
                nr = clamp_byte(r + (255 - r) * core_gain)
                ng = clamp_byte(g + (135 - g) * core_gain * 0.6)
                nb = clamp_byte(b + (70 - b) * core_gain * 0.4)
                fp[x, y] = (nr, ng, nb, a)

    # Very tight 1px warm halo around the top tip only
    halo_alpha = round(pulse * 78)
    if halo_alpha > 4:
        for dy in range(-2, 3):
            for dx in range(-2, 3):
                d = math.hypot(dx, dy)
                if 0.6 <= d <= 2.3:
                    fall = (1.0 - (d - 0.6) / 1.7)
                    a_val = round(halo_alpha * fall * fall)
                    if a_val > 0:
                        gp[64 + dx, 50 + dy] = (255, 68, 42, a_val)
        frame.alpha_composite(glow)


def build_sprite_xml() -> str:
    lines = [
        '<sprite version="0.99">',
        '\t<imagesheet id="construction" src="construction_01.png" />',
        '\t<imagesheet id="main" src="command_center_anim.png" />',
        '\t<imagesheet id="destroyed" src="destroyed.png" />',
        "",
        '\t<action name="construction">',
        '\t\t<frame sheetid="construction" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />',
        "\t</action>",
        "",
        '\t<action name="operational">',
    ]
    for i in range(NUM_FRAMES):
        lines.append(
            f'\t\t<frame sheetid="main" delay="{FRAME_DELAY_MS}" x="{i * TILE_W}" y="0" '
            f'width="{TILE_W}" height="{TILE_H}" anchorx="0" anchory="64" />'
        )
    lines.extend([
        "\t</action>",
        "",
        '\t<action name="destroyed">',
        '\t\t<frame sheetid="destroyed" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />',
        "\t</action>",
        "</sprite>",
        "",
    ])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate procedural 16-frame Command Center radar animation.")
    parser.add_argument("--preview", type=Path, default=None, help="Optional path to save a 4x zoomed 4x4 inspection grid.")
    args = parser.parse_args()

    raw = Image.open(BASE_PNG).convert("RGBA")
    base = prepare_clean_base(raw)

    # Start azimuth near the original sprite's upper-right facing (~35 deg)
    azim_start = math.radians(35.0)
    frames: list[Image.Image] = []
    strip = Image.new("RGBA", (TILE_W * NUM_FRAMES, TILE_H), (0, 0, 0, 0))

    for i in range(NUM_FRAMES):
        azim = azim_start + (2.0 * math.pi * i) / NUM_FRAMES
        phase = (2.0 * math.pi * i) / NUM_FRAMES
        frame = base.copy()
        dish = render_dish_patch(azim)
        frame.alpha_composite(dish, dest=(PATCH_X0, PATCH_Y0))
        apply_beacon_pulse(frame, phase)
        frames.append(frame)
        strip.paste(frame, (i * TILE_W, 0))

    OUT_PNG.parent.mkdir(parents=True, exist_ok=True)
    quant = strip.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    quant.save(OUT_PNG, "PNG", optimize=True)
    OUT_SPRITE.write_text(build_sprite_xml(), encoding="utf-8")

    print(f"Wrote {OUT_PNG} ({strip.width}x{strip.height}, {OUT_PNG.stat().st_size / 1024:.1f} KiB)")
    print(f"Wrote {OUT_SPRITE}")

    if args.preview is not None:
        cw, ch = 64, 48
        zoom = 4
        preview = Image.new("RGBA", (cw * zoom * 4, ch * zoom * 4), (36, 40, 46, 255))
        for i, f in enumerate(frames):
            crop = f.crop((54, 44, 54 + cw, 44 + ch)).resize((cw * zoom, ch * zoom), Image.Resampling.NEAREST)
            r, c = divmod(i, 4)
            preview.alpha_composite(crop, dest=(c * cw * zoom, r * ch * zoom))
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        preview.convert("RGB").save(args.preview, "PNG", optimize=True)
        print(f"Wrote {args.preview}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
