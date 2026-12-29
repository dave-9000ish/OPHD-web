#!/usr/bin/env python3
"""Generate v71 2048x256 (16x4) seamless terraforming overlay atlases:
  Row 0: 16 tiles (4x4 toroidal) full-tile standing lake/river water
  Row 1: 16 bitmask (N=1, E=2, S=4, W=8) organic shoreline + wet-bank transitions
  Row 2: 16 tiles (4x4 toroidal) full-tile mossy olive-emerald valley flora
  Row 3: 16 bitmask (N=1, E=2, S=4, W=8) organic feathered flora edge transitions

Every cell has a 4px RGB edge-bleed around the isometric diamond for zero GL_LINEAR halos.
Also generates scratch/v71_mars_crater_lake_check.png simulating data/maps/mars_04_a.png!
"""

from __future__ import annotations

import math
import sys
from pathlib import Path
from typing import Tuple

from PIL import Image, ImageDraw

REPO_ROOT = Path(__file__).resolve().parent.parent
ASSETS = REPO_ROOT / "assets"
DATA = REPO_ROOT / "data"
SCRATCH = Path("/home/dave-bekker/.gemini/antigravity/brain/2e0876ab-3e3e-4104-958c-c7bea843ae44/scratch")

sys.path.insert(0, str(REPO_ROOT / "tools"))
import build_terrain_tilesets as bt  # noqa: E402

TW, TH = 128, 64


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return lo if v < lo else (hi if v > hi else v)


def smoothstep(t: float) -> float:
    t = clamp(t)
    return t * t * (3.0 - 2.0 * t)


def hash2d(x: int, y: int, seed: int) -> float:
    h = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = (h ^ (h >> 16)) & 0xFFFF
    return h / 65535.0


def vnoise(x: float, y: float, seed: int) -> float:
    xi, yi = math.floor(x), math.floor(y)
    fx, fy = smoothstep(x - xi), smoothstep(y - yi)
    n00 = hash2d(xi, yi, seed)
    n10 = hash2d(xi + 1, yi, seed)
    n01 = hash2d(xi, yi + 1, seed)
    n11 = hash2d(xi + 1, yi + 1, seed)
    nx0 = n00 + (n10 - n00) * fx
    nx1 = n01 + (n11 - n01) * fx
    return nx0 + (nx1 - nx0) * fy


def fbm_py(x: float, y: float, seed: int) -> float:
    return (
        vnoise(x, y, seed) * 0.62
        + vnoise(x * 2.0 + 7.3, y * 2.0 - 4.1, seed + 17) * 0.28
        + vnoise(x * 4.0 - 2.7, y * 4.0 + 11.9, seed + 43) * 0.10
    )


def in_diamond(x: int, y: int) -> bool:
    dx = abs(x - 63.5) / 64.0
    dy = abs(y - 31.5) / 32.0
    return (dx + dy) <= 1.005


def iso_uv(tx: int, ty: int, px: int, py: int) -> Tuple[float, float]:
    """Map cell-local diamond pixel (px, py) to continuous toroidal tile coordinates (u, v) in [0, 4)."""
    # Diamond center (63.5, 31.5); screen dx = (u - v) * 64, screen dy = (u + v) * 32
    sx = (px - 63.5) / 64.0
    sy = (py - 31.5) / 32.0
    du = 0.5 * (sy + sx)
    dv = 0.5 * (sy - sx)
    return (tx + du) % 4.0, (ty + dv) % 4.0


def apply_edge_bleed(cell: Image.Image, bleed: int = 4) -> Image.Image:
    w, h = cell.size
    src = cell.load()
    out = cell.copy()
    dst = out.load()
    for _ in range(bleed):
        prev = out.copy()
        ppx = prev.load()
        for y in range(h):
            for x in range(w):
                if ppx[x, y][3] > 0:
                    continue
                r = g = b = cnt = 0
                for dy in (-1, 0, 1):
                    ny = y + dy
                    if 0 <= ny < h:
                        for dx in (-1, 0, 1):
                            nx = x + dx
                            if 0 <= nx < w and ppx[nx, ny][3] > 0:
                                pr, pg, pb, _ = ppx[nx, ny]
                                r += pr
                                g += pg
                                b += pb
                                cnt += 1
                if cnt > 0:
                    dst[x, y] = (r // cnt, g // cnt, b // cnt, 0)
    return out


PALETTES = {
    "mars": {
        "water_deep": (22, 68, 108),
        "water_mid": (38, 108, 146),
        "water_shallow": (72, 152, 174),
        "wet_bank": (64, 42, 30),
        "flora_deep": (52, 86, 44),
        "flora_mid": (78, 114, 52),
        "flora_tip": (110, 134, 62),
    },
    "mercury": {
        "water_deep": (26, 74, 114),
        "water_mid": (44, 122, 148),
        "water_shallow": (86, 166, 178),
        "wet_bank": (56, 56, 62),
        "flora_deep": (58, 92, 58),
        "flora_mid": (82, 116, 66),
        "flora_tip": (114, 136, 78),
    },
    "ganymede": {
        "water_deep": (24, 78, 122),
        "water_mid": (48, 126, 168),
        "water_shallow": (98, 176, 198),
        "wet_bank": (72, 80, 92),
        "flora_deep": (54, 96, 62),
        "flora_mid": (78, 122, 74),
        "flora_tip": (108, 144, 90),
    },
}


def lerp_rgb(a, b, t):
    t = clamp(t)
    return (
        int(a[0] + (b[0] - a[0]) * t),
        int(a[1] + (b[1] - a[1]) * t),
        int(a[2] + (b[2] - a[2]) * t),
    )


def periodic_vnoise(x: float, y: float, period: int, seed: int) -> float:
    xi, yi = math.floor(x), math.floor(y)
    fx, fy = smoothstep(x - xi), smoothstep(y - yi)
    x0, x1 = xi % period, (xi + 1) % period
    y0, y1 = yi % period, (yi + 1) % period
    n00 = hash2d(x0, y0, seed)
    n10 = hash2d(x1, y0, seed)
    n01 = hash2d(x0, y1, seed)
    n11 = hash2d(x1, y1, seed)
    nx0 = n00 + (n10 - n00) * fx
    nx1 = n01 + (n11 - n01) * fx
    return nx0 + (nx1 - nx0) * fy


def tileable_fbm(x: float, y: float, period: int, octaves: int, seed: int) -> float:
    val = 0.0
    amp = 0.5
    norm = 0.0
    freq = 1
    for o in range(octaves):
        val += amp * periodic_vnoise(x * freq, y * freq, period * freq, seed + o * 31)
        norm += amp
        amp *= 0.5
        freq *= 2
    return val / norm if norm > 0.0 else 0.0


def water_sample(u: float, v: float, pal: dict, seed: int) -> Tuple[int, int, int, int]:
    n1 = tileable_fbm(u * 2.0, v * 2.0, period=8, octaves=3, seed=seed)
    n2 = tileable_fbm(u * 4.0 + 0.3, v * 2.0 + 0.7, period=16, octaves=2, seed=seed + 19)
    ripple = math.sin((u * 3.0 + v * 2.2 + n1 * 0.9) * math.tau) * 0.5 + 0.5
    spec = math.pow(ripple * (0.45 + 0.55 * n2), 3.0)
    base = lerp_rgb(pal["water_deep"], pal["water_mid"], clamp(0.25 + n1 * 0.65))
    col = lerp_rgb(base, pal["water_shallow"], clamp(spec * 0.65))
    return (col[0], col[1], col[2], 228)


def flora_sample(u: float, v: float, pal: dict, seed: int) -> Tuple[int, int, int, int]:
    n_macro = tileable_fbm(u * 2.0, v * 2.0, period=8, octaves=3, seed=seed + 53)
    n_clump = tileable_fbm(u * 6.0, v * 6.0, period=24, octaves=3, seed=seed + 97)
    t1 = clamp(n_macro * 0.7 + n_clump * 0.3)
    base = lerp_rgb(pal["flora_deep"], pal["flora_mid"], t1)
    if n_clump > 0.62:
        base = lerp_rgb(base, pal["flora_tip"], (n_clump - 0.62) * 1.9)
    # Alpha varies gently so Mars micro-relief shows softly through early tundra
    alpha = int(170 + clamp(n_macro) * 58)
    return (base[0], base[1], base[2], alpha)


def edge_strength_from_mask(mask: int, lx: float, ly: float, noise_val: float) -> float:
    """Distance-weighted organic edge intrusion from active neighbor edges (N=1, E=2, S=4, W=8).
    lx, ly in [-0.5, +0.5] in isometric tile space:
      N edge is ly = -0.5, S edge is ly = +0.5, W edge is lx = -0.5, E edge is lx = +0.5
    """
    if mask == 0:
        return 0.0
    edge = 0.0
    if mask & 1:  # North (-y)
        edge = max(edge, clamp(1.0 - (ly + 0.5) / 0.58))
    if mask & 2:  # East (+x)
        edge = max(edge, clamp(1.0 - (0.5 - lx) / 0.58))
    if mask & 4:  # South (+y)
        edge = max(edge, clamp(1.0 - (0.5 - ly) / 0.58))
    if mask & 8:  # West (-x)
        edge = max(edge, clamp(1.0 - (lx + 0.5) / 0.58))
    # Organic curved shoreline wobble
    return clamp(edge + (noise_val - 0.5) * 0.38)


def build_atlas(planet: str, seed: int) -> Image.Image:
    pal = PALETTES[planet]
    atlas = Image.new("RGBA", (16 * TW, 4 * TH), (0, 0, 0, 0))

    # Row 0: full-tile water (4x4 toroidal)
    for ty in range(4):
        for tx in range(4):
            cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if in_diamond(x, y):
                        u, v = iso_uv(tx, ty, x, y)
                        px[x, y] = water_sample(u, v, pal, seed)
            atlas.paste(apply_edge_bleed(cell), ((ty * 4 + tx) * TW, 0))

    # Row 1: shoreline water bank bitmask (N=1, E=2, S=4, W=8)
    for mask in range(16):
        cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
        if mask != 0:
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if not in_diamond(x, y):
                        continue
                    sx = (x - 63.5) / 64.0
                    sy = (y - 31.5) / 32.0
                    lx = 0.5 * (sy + sx)  # [-0.5, 0.5]
                    ly = 0.5 * (sy - sx)
                    nv = tileable_fbm((lx + 0.5) * 2.0, (ly + 0.5) * 2.0, period=2, octaves=2, seed=seed + 131)
                    s = edge_strength_from_mask(mask, lx, ly, nv)
                    if s > 0.62:
                        # Deep water lapping onto bank edge
                        t = smoothstep((s - 0.62) / 0.25)
                        col = lerp_rgb(pal["water_shallow"], pal["water_mid"], t)
                        px[x, y] = (col[0], col[1], col[2], int(145 + t * 80))
                    elif s > 0.42:
                        # Damp wet silt / shoreline halo
                        t = smoothstep((s - 0.42) / 0.20)
                        col = lerp_rgb(pal["wet_bank"], pal["water_shallow"], t * 0.45)
                        px[x, y] = (col[0], col[1], col[2], int(t * 145))
        atlas.paste(apply_edge_bleed(cell), (mask * TW, TH))

    # Row 2: full-tile mossy valley flora (4x4 toroidal)
    for ty in range(4):
        for tx in range(4):
            cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if in_diamond(x, y):
                        u, v = iso_uv(tx, ty, x, y)
                        px[x, y] = flora_sample(u, v, pal, seed)
            atlas.paste(apply_edge_bleed(cell), ((ty * 4 + tx) * TW, 2 * TH))

    # Row 3: feathered organic flora edge-blend bitmask (N=1, E=2, S=4, W=8)
    for mask in range(16):
        cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
        if mask != 0:
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if not in_diamond(x, y):
                        continue
                    sx = (x - 63.5) / 64.0
                    sy = (y - 31.5) / 32.0
                    lx = 0.5 * (sy + sx)
                    ly = 0.5 * (sy - sx)
                    nv = tileable_fbm((lx + 0.5) * 3.0, (ly + 0.5) * 3.0, period=3, octaves=2, seed=seed + 211)
                    s = edge_strength_from_mask(mask, lx, ly, nv)
                    if s > 0.36:
                        t = smoothstep((s - 0.36) / 0.42)
                        col = lerp_rgb(pal["flora_deep"], pal["flora_mid"], nv)
                        px[x, y] = (col[0], col[1], col[2], int(t * 175))
        atlas.paste(apply_edge_bleed(cell), (mask * TW, 3 * TH))

    return atlas


def render_crater_lake_preview():
    """Simulate PlanetaryHydrology on actual data/maps/mars_04_a.png and render minimap checks."""
    hmap = Image.open(DATA / "maps" / "mars_04_a.png").convert("RGB")
    sat = Image.open(DATA / "maps" / "mars_04_b.png").convert("RGB")
    w, h = hmap.size
    hpx = hmap.load()

    terrain = [max(1, min(4, hpx[x, y][0] // 50)) for y in range(h) for x in range(w)]
    elev = [0.10 if t <= 1 else (0.45 if t == 2 else (0.78 if t == 3 else 1.0)) for t in terrain]

    def blur_sep(src, rad):
        tmp = [0.0] * (w * h)
        dst = [0.0] * (w * h)
        for y in range(h):
            r = y * w
            for x in range(w):
                x0, x1 = max(0, x - rad), min(w - 1, x + rad)
                tmp[r + x] = sum(src[r + ix] for ix in range(x0, x1 + 1)) / (x1 - x0 + 1)
        for y in range(h):
            y0, y1 = max(0, y - rad), min(h - 1, y + rad)
            inv = 1.0 / (y1 - y0 + 1)
            for x in range(w):
                dst[y * w + x] = sum(tmp[iy * w + x] for iy in range(y0, y1 + 1)) * inv
        return dst

    loc = blur_sep(elev, 2)
    mac = blur_sep(elev, 10)
    wt = [2.0] * (w * h)
    for y in range(h):
        for x in range(w):
            i = y * w + x
            t = terrain[i]
            if t >= 3:
                continue
            basin = clamp((mac[i] - loc[i]) * 2.6)
            wx = fbm_py(x / 42.0, y / 42.0, 101) * 18.0
            wy = fbm_py(x / 42.0 + 13.7, y / 42.0 - 8.3, 211) * 18.0
            mn = fbm_py(x / 34.0, y / 34.0, 307) * 0.70 + fbm_py(x / 17.0, y / 17.0, 409) * 0.30
            rs = fbm_py((x + wx) / 48.0, (y + wy) / 48.0, 521) * 2.0 - 1.0
            riv = math.pow(clamp(1.0 - abs(rs)), 7.5)
            base = 0.56 if t == 2 else 0.36
            wt[i] = clamp(base + (mn - 0.50) * 0.62 - basin * 0.52 - riv * 0.44, 0.04, 0.98)

    for _ in range(2):
        nxt = list(wt)
        for y in range(1, h - 1):
            for x in range(1, w - 1):
                i = y * w + x
                if terrain[i] >= 3:
                    continue
                s = wt[i] * 2.0
                c = 2.0
                for d in (-1, 1, -w, w):
                    if terrain[i + d] < 3:
                        s += wt[i + d]
                        c += 1.0
                nxt[i] = s / c
        wt = nxt

    from collections import deque
    dist = [99] * (w * h)
    dq = deque()
    for i in range(w * h):
        if wt[i] <= 0.46:
            dist[i] = 0
            dq.append(i)
    while dq:
        cur = dq.popleft()
        cd = dist[cur]
        if cd >= 16:
            continue
        cx, cy = cur % w, cur // w
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = cx + dx, cy + dy
            if 0 <= nx < w and 0 <= ny < h:
                ni = ny * w + nx
                if dist[ni] > cd + 1:
                    dist[ni] = cd + 1
                    dq.append(ni)

    ft = [2.0] * (w * h)
    for y in range(h):
        for x in range(w):
            i = y * w + x
            t = terrain[i]
            if t >= 4:
                continue
            dn = min(1.0, dist[i] / 12.0)
            fn = fbm_py(x / 28.0, y / 28.0, 733)
            ep = 0.34 if t == 3 else (0.14 if t == 2 else 0.0)
            ft[i] = clamp(0.06 + dn * 0.56 + (fn - 0.5) * 0.34 + ep, 0.04, 0.99)

    def make_map(water_pct: float, bio_pct: float) -> Image.Image:
        im = sat.copy().convert("RGBA")
        px = im.load()
        wl = ((water_pct - 8.0) / 92.0) * 0.60 if water_pct > 8.0 else -1.0
        bl = ((bio_pct - 5.0) / 95.0) * 0.88 if bio_pct > 5.0 else -1.0
        for y in range(h):
            for x in range(w):
                i = y * w + x
                if wt[i] <= wl:
                    d = clamp((wl - wt[i]) * 5.0)
                    col = lerp_rgb((54, 134, 168), (22, 68, 110), d)
                    px[x, y] = (col[0], col[1], col[2], 255)
                elif ft[i] <= bl:
                    d = clamp((bl - ft[i]) * 3.8)
                    r, g, b, _ = px[x, y]
                    fr, fg, fb = lerp_rgb((72, 108, 48), (48, 86, 42), d)
                    a = 0.35 + d * 0.45
                    px[x, y] = (int(r * (1 - a) + fr * a), int(g * (1 - a) + fg * a), int(b * (1 - a) + fb * a), 255)
        return im

    p1 = make_map(45.0, 40.0)
    p2 = make_map(85.0, 85.0)
    canvas = Image.new("RGB", (620, 350), (14, 19, 27))
    canvas.paste(p1.convert("RGB"), (10, 30))
    canvas.paste(p2.convert("RGB"), (315, 30))
    # 2x crop of crater lake region
    crop1 = p1.crop((35, 0, 185, 110)).resize((300, 155), Image.Resampling.NEAREST)
    crop2 = p2.crop((35, 0, 185, 110)).resize((300, 155), Image.Resampling.NEAREST)
    canvas.paste(crop1.convert("RGB"), (10, 190))
    canvas.paste(crop2.convert("RGB"), (315, 190))
    d = ImageDraw.Draw(canvas)
    d.text((12, 10), "Mars 04 Hydrology: 45% Water / 40% Biomass (Crater Lake + Rivulets)", fill=(220, 238, 255))
    d.text((317, 10), "Mars 04 Hydrology: 85% Water / 85% Biomass (High Ridges Stay Dry)", fill=(220, 238, 255))
    out_path = SCRATCH / "v71_mars_crater_lake_check.png"
    canvas.save(out_path)
    print(f"Saved preview {out_path}")


def main():
    for planet, seed in (("mars", 17), ("mercury", 31), ("ganymede", 47)):
        atlas = build_atlas(planet, seed)
        out = ASSETS / "tsets_hd" / f"terraform_{planet}.png"
        atlas.save(out, "PNG", optimize=True)
        print(f"Saved {out} ({atlas.size}, {out.stat().st_size // 1024} KiB)")
    render_crater_lake_preview()


if __name__ == "__main__":
    main()
