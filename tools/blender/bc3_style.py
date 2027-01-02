#!/usr/bin/env python3
"""Shared BC-3 ("Retro-Factorio Chunky") sprite stylizer for OutpostHD HD assets.

Applies:
  - 0.75x crisp hull pixel-art cadence (LANCZOS -> NEAREST) on opaque body pixels only,
    preserving smooth translucent Cycles ground shadows (a < 145).
  - UnsharpMask + rich saturation (0.96) + crisp contrast (1.14).
  - Gentle warm amber softening for bright neon-yellow tube lights.
  - Steep base-anchored Mars dust wash (lowness ** 2.2) so upper roofs/colors stay vivid.
  - 2x2-clumped + 1x1 matte micro-grit + 2x2 ordered Bayer dither.
  - Bold 1px dark exterior contact/silhouette rim (rim_dark = 0.52).
  - Opaque-only FASTOCTREE quantization (128 opaque colors so transparent black and shadows
    never steal palette slots), saved into a compact 256-entry indexed PNG.
"""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageEnhance, ImageFilter

BAYER_2X2 = (
    (-1.0, 0.33),
    (0.67, -0.67),
)


def _pixel_hash(x: int, y: int) -> float:
    """Deterministic zero-dependency hash in [-1, 1] for tactile matte micro-grit."""
    h = (x * 374761393 + y * 668265263) ^ ((x + 17) * 1274126177)
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h & 0xFFFF) / 32767.5) - 1.0


def stylize_bc3_frame(im: Image.Image) -> Image.Image:
    """Apply the approved BC-3 Retro-Factorio Chunky style to a single RGBA frame.

    Strictly preserves transparent outer border pixels (border_a == 0 stays 0) and
    keeps soft translucent ground shadows smooth.
    """
    w, h = im.size
    src = im.convert("RGBA")
    orig_alpha = src.getchannel("A")

    pw_c = max(1, int(round(w * 0.75)))
    ph_c = max(1, int(round(h * 0.75)))
    hull_small = src.resize((pw_c, ph_c), Image.Resampling.LANCZOS)
    hull_crunchy = hull_small.resize((w, h), Image.Resampling.NEAREST)

    rgb = hull_crunchy.convert("RGB")
    rgb = rgb.filter(ImageFilter.UnsharpMask(radius=1.0, percent=100, threshold=3))
    rgb = ImageEnhance.Color(rgb).enhance(0.96)
    rgb = ImageEnhance.Contrast(rgb).enhance(1.14)

    hull_a = hull_crunchy.getchannel("A")
    spx = src.load()
    apx_o = orig_alpha.load()
    apx_h = hull_a.load()
    comb_a = Image.new("L", (w, h), 0)
    cpx = comb_a.load()
    is_shadow = [[False] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            ao = apx_o[x, y]
            # Never turn a previously fully-transparent pixel opaque (preserves border_a == 0)
            if ao == 0:
                continue
            sr, sg, sb, _ = spx[x, y]
            if ao < 235 and sr < 12 and sg < 12 and sb < 12:
                # Cycles ShadowCatcher ground shadow — preserve smooth translucent alpha
                is_shadow[y][x] = True
                cpx[x, y] = ao
                continue
            if apx_h[x, y] >= 145:
                cpx[x, y] = 255
            elif ao < 145:
                cpx[x, y] = ao
            else:
                cpx[x, y] = min(115, ao)

    work = rgb.convert("RGBA")
    work.putalpha(comb_a)

    px = work.load()
    apx = comb_a.load()
    solid = [[(not is_shadow[y][x]) and apx[x, y] >= 150 for x in range(w)] for y in range(h)]

    bottom_y = [0] * w
    top_y = [h] * w
    for y in range(h):
        row_s = solid[y]
        for x in range(w):
            if row_s[x]:
                if y < top_y[x]:
                    top_y[x] = y
                bottom_y[x] = y

    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    opx = out.load()

    grit_amp = 13.5
    clump = 0.60
    dither_amp = 7.5
    dust_base = 0.11
    rim_dark = 0.52

    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            if is_shadow[y][x]:
                opx[x, y] = (0, 0, 0, a)
                continue
            if a < 145:
                # Keep soft translucent non-shadow pixels smooth and clean
                opx[x, y] = (0, 0, 0, a) if (r < 28 and g < 28 and b < 28) else (r, g, b, a)
                continue

            # Gentle warm amber softening for bright neon-yellow tube lights
            if r > 175 and g > 165 and b < 120 and (r - b) > 75:
                r = int(r * 0.91 + 16)
                g = int(g * 0.85 + 14)
                b = int(b * 0.88 + 20)

            # Base-anchored Mars dust wash (steep falloff so roofs & upper colors stay vivid)
            span = max(12, bottom_y[x] - top_y[x])
            lowness = max(0.0, min(1.0, (y - top_y[x]) / span))
            dust_w = dust_base * (0.18 + 0.82 * (lowness ** 2.2))
            lum = 0.299 * r + 0.587 * g + 0.114 * b
            if lum > 195:
                dust_w *= 0.25
            r = r * (1.0 - dust_w) + 128.0 * dust_w
            g = g * (1.0 - dust_w) + 68.0 * dust_w
            b = b * (1.0 - dust_w) + 40.0 * dust_w

            # 2x2-clumped matte grit + 2x2 ordered Bayer dither
            g_val = (clump * _pixel_hash(x // 2, y // 2) + (1.0 - clump) * _pixel_hash(x, y)) * grit_amp
            g_val += BAYER_2X2[y & 1][x & 1] * dither_amp

            g_scale = 0.55 if lum < 35 else (0.65 if lum > 210 else 1.0)
            r += g_val * g_scale
            g += g_val * g_scale * 0.96
            b += g_val * g_scale * 0.92

            # Bold 1px dark exterior contact/silhouette rim
            is_edge = (
                x == 0 or y == 0 or x == w - 1 or y == h - 1
                or not solid[y][x - 1] or not solid[y][x + 1]
                or not solid[y - 1][x] or not solid[y + 1][x]
            )
            if is_edge:
                r *= rim_dark
                g *= rim_dark
                b *= rim_dark

            opx[x, y] = (
                max(0, min(255, int(round(r)))),
                max(0, min(255, int(round(g)))),
                max(0, min(255, int(round(b)))),
                a,
            )

    return out


def quantize_opaque_only(img_rgba: Image.Image, n_colors: int = 128) -> Image.Image:
    """Quantize ONLY opaque pixels (a >= 150) using FASTOCTREE so transparent black and
    soft ground shadows never steal palette slots, preserving small chromatic accents."""
    w, h = img_rgba.size
    out = img_rgba.convert("RGBA").copy()
    px = out.load()

    coords: list[tuple[int, int]] = []
    rgb_bytes = bytearray()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a >= 150:
                coords.append((x, y))
                rgb_bytes.extend((r, g, b))

    if not coords:
        return out

    count = len(coords)
    pw = min(256, count)
    ph = (count + pw - 1) // pw
    padded = bytearray(rgb_bytes)
    pad_needed = pw * ph - count
    if pad_needed > 0:
        padded.extend(rgb_bytes[-3:] * pad_needed)

    packed = Image.frombytes("RGB", (pw, ph), bytes(padded))
    q_packed = packed.quantize(
        colors=n_colors,
        method=Image.Quantize.FASTOCTREE,
        dither=Image.Dither.NONE,
    ).convert("RGB")
    q_bytes = q_packed.tobytes()

    for idx, (x, y) in enumerate(coords):
        off = idx * 3
        _, _, _, a = px[x, y]
        px[x, y] = (q_bytes[off], q_bytes[off + 1], q_bytes[off + 2], a)

    return out


def save_bc3_indexed_png(strip_rgba: Image.Image, out_path: Path, opaque_colors: int = 128) -> int:
    """Quantize opaque body pixels to opaque_colors via FASTOCTREE, then pack into a compact
    256-entry indexed PNG preserving smooth shadow alpha ramps."""
    strip_q = quantize_opaque_only(strip_rgba, n_colors=opaque_colors)
    out_im = strip_q.quantize(
        colors=256,
        method=Image.Quantize.FASTOCTREE,
        dither=Image.Dither.NONE,
    )
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_im.save(out_path, "PNG", optimize=True)
    return out_path.stat().st_size
