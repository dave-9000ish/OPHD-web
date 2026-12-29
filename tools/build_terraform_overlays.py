#!/usr/bin/env python3
"""Generate v74 2048x320 (16x5) OPAQUE terraformed biome & bathymetry atlases:
  Row 0: 16 tiles (4x4 toroidal) OPAQUE DEEP WATER (sapphire basin core)
  Row 1: 16 tiles (4x4 toroidal) OPAQUE SHALLOW WATER (turquoise sandbar mottling)
  Row 2: 16 bitmask (N=1, E=2, S=4, W=8) SHORELINE + WAVE FOAM + WET SILT + SANDY BEACH
  Row 3: 16 tiles (4x4 toroidal) OPAQUE LIVING BIOME MEADOW (dark loam + directional grass/moss)
  Row 4: 16 bitmask (N=1, E=2, S=4, W=8) FEATHERED MEADOW / MOSS EDGE TRANSITION

Every cell has a 4px RGB edge-bleed around the isometric diamond for zero GL_LINEAR halos.
Never modifies data/ or nas2d-core/ submodules.
"""

from __future__ import annotations

import math
from pathlib import Path
from typing import Tuple

from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
ASSETS = REPO_ROOT / "assets"

TW, TH = 128, 64


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return lo if v < lo else (hi if v > hi else v)


def smoothstep(t: float) -> float:
    t = clamp(t)
    return t * t * (3.0 - 2.0 * t)


def hash2d(x: int, y: int, seed: int) -> float:
    h = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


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


def in_diamond(x: int, y: int) -> bool:
    dx = abs(x - 63.5) / 64.0
    dy = abs(y - 31.5) / 32.0
    return (dx + dy) <= 1.005


def iso_uv(tx: int, ty: int, px: int, py: int) -> Tuple[float, float]:
    sx = (px - 63.5) / 64.0
    sy = (py - 31.5) / 32.0
    du = 0.5 * (sy + sx)
    dv = 0.5 * (sy - sx)
    return (tx + du) % 4.0, (ty + dv) % 4.0


def apply_edge_bleed(cell: Image.Image, bleed: int = 4) -> Image.Image:
    w, h = cell.size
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


def lerp_rgb(a, b, t):
    t = clamp(t)
    return (
        int(a[0] + (b[0] - a[0]) * t),
        int(a[1] + (b[1] - a[1]) * t),
        int(a[2] + (b[2] - a[2]) * t),
    )


PALETTES = {
    "mars": {
        "deep_dark": (14, 48, 86),
        "deep_mid": (24, 72, 118),
        "deep_crest": (46, 108, 152),
        "shal_dark": (32, 98, 134),
        "shal_mid": (54, 136, 162),
        "shal_sand": (94, 158, 164),
        "foam": (206, 234, 240),
        "wet_silt": (76, 52, 36),
        "beach": (154, 114, 78),
        "beach_pebble": (122, 88, 60),
        "loam": (42, 54, 30),
        "grass_dark": (48, 76, 36),
        "grass_mid": (74, 106, 46),
        "grass_light": (106, 132, 58),
        "moss_gold": (122, 128, 56),
    },
    "mercury": {
        "deep_dark": (18, 54, 92),
        "deep_mid": (28, 82, 122),
        "deep_crest": (56, 118, 156),
        "shal_dark": (38, 108, 138),
        "shal_mid": (62, 146, 166),
        "shal_sand": (106, 168, 174),
        "foam": (212, 238, 244),
        "wet_silt": (64, 64, 70),
        "beach": (132, 130, 126),
        "beach_pebble": (98, 98, 102),
        "loam": (46, 58, 42),
        "grass_dark": (54, 84, 48),
        "grass_mid": (80, 112, 62),
        "grass_light": (112, 138, 76),
        "moss_gold": (128, 136, 78),
    },
    "ganymede": {
        "deep_dark": (16, 52, 96),
        "deep_mid": (28, 82, 136),
        "deep_crest": (62, 124, 172),
        "shal_dark": (42, 112, 154),
        "shal_mid": (70, 154, 184),
        "shal_sand": (118, 182, 198),
        "foam": (222, 244, 250),
        "wet_silt": (76, 84, 94),
        "beach": (152, 158, 164),
        "beach_pebble": (112, 118, 126),
        "loam": (40, 62, 42),
        "grass_dark": (48, 84, 52),
        "grass_mid": (74, 118, 68),
        "grass_light": (106, 146, 84),
        "moss_gold": (116, 142, 82),
    },
}


def deep_water_sample(u: float, v: float, pal: dict, seed: int) -> Tuple[int, int, int, int]:
    swell = tileable_fbm(u * 1.5, v * 1.5, period=6, octaves=3, seed=seed)
    wave_n = tileable_fbm(u * 4.0 + 0.25, v * 2.5 + 0.6, period=16, octaves=2, seed=seed + 19)
    ripple = math.sin((u * 3.0 + v * 2.0 + swell * 1.1) * math.tau) * 0.5 + 0.5
    crest = math.pow(ripple * (0.40 + 0.60 * wave_n), 2.8)
    col = lerp_rgb(pal["deep_dark"], pal["deep_mid"], clamp(0.18 + swell * 0.78))
    col = lerp_rgb(col, pal["deep_crest"], clamp(crest * 0.72))
    return (col[0], col[1], col[2], 255)


def shallow_water_sample(u: float, v: float, pal: dict, seed: int) -> Tuple[int, int, int, int]:
    bar = tileable_fbm(u * 2.0, v * 2.0, period=8, octaves=3, seed=seed + 41)
    wave_n = tileable_fbm(u * 5.0, v * 3.0 + 0.4, period=20, octaves=2, seed=seed + 67)
    ripple = math.sin((u * 4.0 + v * 2.4 + bar * 0.8) * math.tau) * 0.5 + 0.5
    glint = math.pow(ripple * (0.45 + 0.55 * wave_n), 3.0)
    col = lerp_rgb(pal["shal_dark"], pal["shal_mid"], clamp(0.20 + bar * 0.75))
    col = lerp_rgb(col, pal["shal_sand"], clamp(max(0.0, bar - 0.55) * 1.3 + glint * 0.45))
    return (col[0], col[1], col[2], 255)


def meadow_sample(u: float, v: float, pal: dict, seed: int) -> Tuple[int, int, int, int]:
    n_macro = tileable_fbm(u * 1.5, v * 1.5, period=6, octaves=3, seed=seed + 89)
    n_patch = tileable_fbm(u * 4.0, v * 4.0, period=16, octaves=3, seed=seed + 113)
    n_blade = tileable_fbm(u * 10.0, v * 10.0, period=40, octaves=2, seed=seed + 157)
    # Subtle directional hillshade from upper-left to match OutpostHD lighting
    h_l = tileable_fbm((u - 0.03) * 4.0, (v - 0.03) * 4.0, period=16, octaves=2, seed=seed + 113)
    h_r = tileable_fbm((u + 0.03) * 4.0, (v + 0.03) * 4.0, period=16, octaves=2, seed=seed + 113)
    slope = clamp(0.5 + (h_l - h_r) * 2.8)

    col = lerp_rgb(pal["loam"], pal["grass_dark"], clamp(n_patch * 0.95 + 0.10))
    col = lerp_rgb(col, pal["grass_mid"], clamp(n_macro * 0.85 + n_blade * 0.25 - 0.12))
    if n_patch > 0.58:
        col = lerp_rgb(col, pal["grass_light"], clamp((n_patch - 0.58) * 1.9))
    elif n_macro > 0.66:
        col = lerp_rgb(col, pal["moss_gold"], clamp((n_macro - 0.66) * 1.6))

    # Apply subtle upper-left micro-lighting
    light = 0.84 + slope * 0.30
    return (
        int(clamp(col[0] * light, 0, 255)),
        int(clamp(col[1] * light, 0, 255)),
        int(clamp(col[2] * light, 0, 255)),
        248,
    )


def edge_strength(mask: int, lx: float, ly: float, wobble: float) -> float:
    if mask == 0:
        return 0.0
    edge = 0.0
    if mask & 1:  # North (-y)
        edge = max(edge, clamp(1.0 - (ly + 0.5) / 0.62))
    if mask & 2:  # East (+x)
        edge = max(edge, clamp(1.0 - (0.5 - lx) / 0.62))
    if mask & 4:  # South (+y)
        edge = max(edge, clamp(1.0 - (0.5 - ly) / 0.62))
    if mask & 8:  # West (-x)
        edge = max(edge, clamp(1.0 - (lx + 0.5) / 0.62))
    return clamp(edge + (wobble - 0.5) * 0.36)


def build_atlas(planet: str, seed: int) -> Image.Image:
    pal = PALETTES[planet]
    atlas = Image.new("RGBA", (16 * TW, 5 * TH), (0, 0, 0, 0))

    # Row 0: Opaque deep water (4x4 toroidal)
    for ty in range(4):
        for tx in range(4):
            cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if in_diamond(x, y):
                        u, v = iso_uv(tx, ty, x, y)
                        px[x, y] = deep_water_sample(u, v, pal, seed)
            atlas.paste(apply_edge_bleed(cell), ((ty * 4 + tx) * TW, 0))

    # Row 1: Opaque shallow water (4x4 toroidal)
    for ty in range(4):
        for tx in range(4):
            cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if in_diamond(x, y):
                        u, v = iso_uv(tx, ty, x, y)
                        px[x, y] = shallow_water_sample(u, v, pal, seed)
            atlas.paste(apply_edge_bleed(cell), ((ty * 4 + tx) * TW, TH))

    # Row 2: Shoreline + wave foam + wet silt + sandy/pebble beach (16 bitmask)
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
                    nv = tileable_fbm((lx + 0.5) * 2.0, (ly + 0.5) * 2.0, period=2, octaves=2, seed=seed + 131)
                    grit = tileable_fbm((lx + 0.5) * 8.0, (ly + 0.5) * 8.0, period=8, octaves=2, seed=seed + 179)
                    s = edge_strength(mask, lx, ly, nv)
                    if s > 0.68:
                        # Opaque-ish shallow turquoise water tongue lapping onto shore
                        t = smoothstep((s - 0.68) / 0.24)
                        col = lerp_rgb(pal["shal_sand"], pal["shal_mid"], t)
                        px[x, y] = (col[0], col[1], col[2], int(212 + t * 40))
                    elif s > 0.60:
                        # Crisp delicate pale wave foam / surf crest
                        t = 1.0 - abs((s - 0.64) / 0.04)
                        col = lerp_rgb(pal["shal_sand"], pal["foam"], clamp(0.45 + t * 0.55 * grit))
                        px[x, y] = (col[0], col[1], col[2], int(175 + t * 55))
                    elif s > 0.49:
                        # Damp dark wet-silt bank
                        t = smoothstep((s - 0.49) / 0.11)
                        col = lerp_rgb(pal["beach_pebble"], pal["wet_silt"], t * (0.65 + 0.35 * grit))
                        px[x, y] = (col[0], col[1], col[2], int(155 + t * 65))
                    elif s > 0.31:
                        # Warm sandy / pebble beach feathering softly into land
                        t = smoothstep((s - 0.31) / 0.18)
                        col = lerp_rgb(pal["beach"], pal["beach_pebble"], grit * 0.55)
                        px[x, y] = (col[0], col[1], col[2], int(t * 175))
        atlas.paste(apply_edge_bleed(cell), (mask * TW, 2 * TH))

    # Row 3: Opaque living biome meadow (4x4 toroidal)
    for ty in range(4):
        for tx in range(4):
            cell = Image.new("RGBA", (TW, TH), (0, 0, 0, 0))
            px = cell.load()
            for y in range(TH):
                for x in range(TW):
                    if in_diamond(x, y):
                        u, v = iso_uv(tx, ty, x, y)
                        px[x, y] = meadow_sample(u, v, pal, seed)
            atlas.paste(apply_edge_bleed(cell), ((ty * 4 + tx) * TW, 3 * TH))

    # Row 4: Feathered organic meadow / moss edge transition (16 bitmask)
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
                    nv = tileable_fbm((lx + 0.5) * 3.0, (ly + 0.5) * 3.0, period=3, octaves=2, seed=seed + 223)
                    s = edge_strength(mask, lx, ly, nv)
                    if s > 0.30:
                        t = smoothstep((s - 0.30) / 0.44)
                        col = lerp_rgb(pal["grass_dark"], pal["grass_mid"], nv)
                        px[x, y] = (col[0], col[1], col[2], int(t * 218))
        atlas.paste(apply_edge_bleed(cell), (mask * TW, 4 * TH))

    return atlas


def main():
    for planet, seed in (("mars", 17), ("mercury", 31), ("ganymede", 47)):
        atlas = build_atlas(planet, seed)
        out = ASSETS / "tsets_hd" / f"terraform_{planet}.png"
        atlas.save(out, "PNG", optimize=True)
        print(f"Saved {out} ({atlas.size}, {out.stat().st_size // 1024} KiB)")


if __name__ == "__main__":
    main()
