#!/usr/bin/env python3
"""Generate Factorio-style 4096x2048 (16x16 @ 256x128 HD) procedural terrain tilesets
inspired by real ESA/DLR Mars HRSC Iani Chaos / Margaritifer Terra topographic maps.

Atlas Layout (4096 x 2048 indexed-RGBA, 16 cols x 16 rows of 256x128 isometric tiles):
  Rows 0..4:   Surface 4x4 toroidal base landscapes (col = (y & 3) * 4 + (x & 3))
                 0 = Dozed      (fine compacted regolith, crushed gravel grit, subtle grader lines)
                 1 = Clear      (wind-swept plains, braided channels, shallow craters)
                 2 = Rough      (Iani Chaos fractured apron, cellular knobs, talus)
                 3 = Difficult  (deep chaotic flat-topped stratified mesas & canyons)
                 4 = Impassable (towering fractured massifs, seam-safe 40px interior lift)
  Rows 5..9:   Underground 4x4 toroidal base landscapes (same 5 tiers)
  Rows 10..12: Surface soft organic edge-blend overlays (16-bitmask cols 0..15)
                 10 = Clear dust-drift tongues onto adjacent non-Clear tiles
                 11 = Rough talus/scree apron spilling onto Clear & cliff skirts
                 12 = Dozed compacted soil feathering onto neighboring terrain
  Rows 13..15: Underground soft organic edge-blend overlays (same 3 blends)

Bitmask convention (SET bit = neighbor terrain we are blending FROM):
  bit 0 (1): (+1, 0) shares u = 1 edge
  bit 1 (2): (-1, 0) shares u = 0 edge
  bit 2 (4): (0, +1) shares v = 1 edge
  bit 3 (8): (0, -1) shares v = 0 edge

Every single one of the 256 cells gets a 2px RGB edge-bleed ((r, g, b, 0)) so
OpenGL/WebGL GL_LINEAR filtering never creates dark diagonal halos.

Pure Python + Pillow (no numpy required). Writes to assets/tsets_hd/*.png so
the data/ submodule remains completely untouched.
"""

from __future__ import annotations

import argparse
import math
import multiprocessing as mp
import os
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image, ImageDraw

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = REPO_ROOT / "assets" / "tsets_hd"

SCALE = 2
CELL_W = 128 * SCALE
CELL_H = 64 * SCALE
TILE_W = 128 * SCALE
TILE_H = 55 * SCALE
TILE_OFFSET_Y = CELL_H - TILE_H  # 18px at 2x (matches TileDrawOffset.y * 2)
COLS = 16
ROWS = 16

# Oblique HRSC-style top-right sun lighting for sharp 3D mesa/canyon relief
_LX, _LY, _LZ = 0.74, -0.38, 0.55
_LLEN = math.sqrt(_LX * _LX + _LY * _LY + _LZ * _LZ)
SUN_X, SUN_Y, SUN_Z = _LX / _LLEN, _LY / _LLEN, _LZ / _LLEN

_SU = SUN_X + SUN_Y
_SV = SUN_Y - SUN_X
_SLEN = math.sqrt(_SU * _SU + _SV * _SV)
SUN_DU, SUN_DV = _SU / _SLEN, _SV / _SLEN


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    if v < lo:
        return lo
    if v > hi:
        return hi
    return v


def smoothstep(edge0: float, edge1: float, x: float) -> float:
    t = clamp((x - edge0) / (edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def quintic(t: float) -> float:
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def lerp_rgb(c0: Tuple[float, float, float], c1: Tuple[float, float, float], t: float) -> Tuple[float, float, float]:
    return (c0[0] + (c1[0] - c0[0]) * t, c0[1] + (c1[1] - c0[1]) * t, c0[2] + (c1[2] - c0[2]) * t)


def hash2(ix: int, iy: int, seed: int) -> float:
    n = (ix * 374761393 + iy * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    n = (n ^ (n >> 16)) & 0xFFFFFFFF
    return n / 4294967295.0


def periodic_value_noise(x: float, y: float, px: int, py: int, seed: int) -> float:
    ix0 = math.floor(x)
    iy0 = math.floor(y)
    fx = quintic(x - ix0)
    fy = quintic(y - iy0)

    x0 = ix0 % px
    x1 = (ix0 + 1) % px
    y0 = iy0 % py
    y1 = (iy0 + 1) % py

    v00 = hash2(x0, y0, seed)
    v10 = hash2(x1, y0, seed)
    v01 = hash2(x0, y1, seed)
    v11 = hash2(x1, y1, seed)

    vx0 = v00 + (v10 - v00) * fx
    vx1 = v01 + (v11 - v01) * fx
    return vx0 + (vx1 - vx0) * fy


def periodic_fbm(u: float, v: float, base_period: int, octaves: int, seed: int, domain_scale: float = 4.0) -> float:
    total = 0.0
    amp = 0.5
    norm = 0.0
    for o in range(octaves):
        p = base_period * (1 << o)
        x = (u / domain_scale) * p
        y = (v / domain_scale) * p
        total += amp * periodic_value_noise(x, y, p, p, seed + o * 97)
        norm += amp
        amp *= 0.5
    return total / norm


def periodic_ridged_fbm(u: float, v: float, base_period: int, octaves: int, seed: int, domain_scale: float = 4.0) -> float:
    total = 0.0
    amp = 0.55
    weight = 1.0
    norm = 0.0
    for o in range(octaves):
        p = base_period * (1 << o)
        x = (u / domain_scale) * p
        y = (v / domain_scale) * p
        n = periodic_value_noise(x, y, p, p, seed + o * 131)
        r = 1.0 - abs(2.0 * n - 1.0)
        r = r * r * weight
        weight = clamp(r * 1.5, 0.35, 1.0)
        total += amp * r
        norm += amp
        amp *= 0.5
    return clamp(total / max(norm, 1e-6))


def periodic_worley_table(cells: int, seed: int) -> List[List[Tuple[float, float]]]:
    """Precompute jittered feature points on a toroidal cells x cells grid."""
    pts = [[(0.0, 0.0)] * cells for _ in range(cells)]
    for cy in range(cells):
        for cx in range(cells):
            jx = 0.14 + 0.72 * hash2(cx, cy, seed + 17)
            jy = 0.14 + 0.72 * hash2(cx, cy, seed + 53)
            pts[cy][cx] = (cx + jx, cy + jy)
    return pts


def periodic_worley(u: float, v: float, cells: int, pts: List[List[Tuple[float, float]]], domain_scale: float = 4.0) -> Tuple[float, float]:
    """Strictly toroidal Worley noise returning (F1, F2 - F1) in roughly [0, 1]."""
    x = (u / domain_scale) * cells
    y = (v / domain_scale) * cells
    ix = math.floor(x)
    iy = math.floor(y)
    d1 = 99.0
    d2 = 99.0
    for oy in (-1, 0, 1):
        ny = (iy + oy) % cells
        wrap_y = (iy + oy) - ny
        for ox in (-1, 0, 1):
            nx = (ix + ox) % cells
            wrap_x = (ix + ox) - nx
            px, py = pts[ny][nx]
            dx = (px + wrap_x) - x
            dy = (py + wrap_y) - y
            d = math.sqrt(dx * dx + dy * dy)
            if d < d1:
                d2 = d1
                d1 = d
            elif d < d2:
                d2 = d
    return d1, d2 - d1


def periodic_craters(
    u: float,
    v: float,
    domain_scale: float,
    craters: List[Tuple[float, float, float, float]],
) -> Tuple[float, float]:
    h = 0.0
    rim_out = 0.0
    half = domain_scale * 0.5
    for cx, cy, rad, depth in craters:
        du = u - cx
        dv = v - cy
        if du > half:
            du -= domain_scale
        elif du < -half:
            du += domain_scale
        if dv > half:
            dv -= domain_scale
        elif dv < -half:
            dv += domain_scale
        d = math.sqrt(du * du + dv * dv) / rad
        if d < 1.38:
            if d < 0.80:
                t = d / 0.80
                h += (t * t - 1.0) * depth
            elif d < 1.02:
                t = (d - 0.80) / 0.22
                rim = math.sin(t * math.pi * 0.5) * depth * 0.46
                h += rim
                rim_out = max(rim_out, math.sin(t * math.pi * 0.5))
            else:
                t = (d - 1.02) / 0.36
                e = ((1.0 - t) ** 2) * depth * 0.46
                h += e
                rim_out = max(rim_out, (1.0 - t) ** 2 * 0.70)
    return h, rim_out


def make_crater_list(seed: int, count: int, domain_scale: float, r_min: float, r_max: float, d_min: float, d_max: float) -> List[Tuple[float, float, float, float]]:
    craters = []
    for i in range(count):
        cx = hash2(i, 1, seed) * domain_scale
        cy = hash2(i, 2, seed) * domain_scale
        rad = lerp(r_min, r_max, hash2(i, 3, seed))
        dep = lerp(d_min, d_max, hash2(i, 4, seed))
        craters.append((cx, cy, rad, dep))
    return craters


def extract_diamond_mask() -> List[List[bool]]:
    """Exact full-coverage isometric diamond mask matching OPHD's 128x55 projection at SCALE."""
    mask = [[False] * CELL_W for _ in range(CELL_H)]
    cx = (CELL_W - 1) * 0.5
    cy = TILE_OFFSET_Y + (TILE_H - 1) * 0.5
    hw = TILE_W * 0.5
    hh = TILE_H * 0.5
    pad = 1.022 if SCALE >= 2 else 1.032
    for y in range(TILE_OFFSET_Y, CELL_H):
        dy = abs(y - cy) / hh
        for x in range(CELL_W):
            dx = abs(x - cx) / hw
            if dx + dy <= pad:
                mask[y][x] = True
    return mask


def screen_to_uv(px: int, py: int) -> Tuple[float, float]:
    cx = (CELL_W - 1) * 0.5
    cy = TILE_OFFSET_Y + (TILE_H - 1) * 0.5
    a = (px - cx) / (TILE_W * 0.5)
    b = (py - cy) / (TILE_H * 0.5)
    u = 0.5 + 0.5 * (a + b)
    v = 0.5 + 0.5 * (b - a)
    return u, v


def apply_rgb_edge_bleed(sheet: Image.Image, col_idx: int, row_idx: int, radius: int = 4) -> None:
    """Propagate RGB from alpha>0 edge pixels into transparent neighbors with alpha=0."""
    px = sheet.load()
    x0 = col_idx * CELL_W
    y0 = row_idx * CELL_H

    for _ in range(radius):
        updates: List[Tuple[int, int, Tuple[int, int, int, int]]] = []
        for y in range(CELL_H):
            gy = y0 + y
            for x in range(CELL_W):
                gx = x0 + x
                r, g, b, a = px[gx, gy]
                if a > 0 or (r != 0 or g != 0 or b != 0):
                    continue
                sr = sg = sb = cnt = 0
                for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    ny = y + dy
                    nx = x + dx
                    if 0 <= nx < CELL_W and 0 <= ny < CELL_H:
                        nr, ng, nb, na = px[x0 + nx, y0 + ny]
                        if na > 0 or (nr != 0 or ng != 0 or nb != 0):
                            sr += nr
                            sg += ng
                            sb += nb
                            cnt += 1
                if cnt > 0:
                    updates.append((gx, gy, (sr // cnt, sg // cnt, sb // cnt, 0)))
        if not updates:
            break
        for gx, gy, rgba in updates:
            px[gx, gy] = rgba


PLANETS: Dict[str, Dict] = {
    "mars": {
        "seed": 101,
        # Authentic ESA/DLR HRSC Iani Chaos / Margaritifer Terra warm terracotta-apricot palette
        "surface": {
            "dozed_dark": (76.0, 51.0, 38.0),
            "dozed_light": (122.0, 88.0, 66.0),
            "clear_dark": (96.0, 58.0, 38.0),
            "clear_mid": (132.0, 84.0, 56.0),
            "clear_light": (162.0, 108.0, 72.0),
            "rough_dark": (92.0, 54.0, 36.0),
            "rough_mid": (138.0, 88.0, 58.0),
            "rough_light": (176.0, 120.0, 80.0),
            "diff_dark": (56.0, 30.0, 20.0),
            "diff_mid": (128.0, 80.0, 52.0),
            "diff_light": (182.0, 126.0, 86.0),
            "imp_dark": (48.0, 24.0, 16.0),
            "imp_mid": (124.0, 76.0, 48.0),
            "imp_light": (190.0, 134.0, 92.0),
            "strata_hi": (204.0, 152.0, 108.0),
            "shadow_tint": (0.86, 0.68, 0.56),
            "craters": 6,
            "grooves": 0.0,
            "channels": 1.0,
            "ambient": 0.30,
            "diffuse": 0.94,
            "shadow_min": 0.24,
        },
        "underground": {
            "dozed_dark": (36.0, 22.0, 16.0),
            "dozed_light": (82.0, 54.0, 38.0),
            "clear_dark": (48.0, 30.0, 20.0),
            "clear_mid": (74.0, 46.0, 32.0),
            "clear_light": (98.0, 64.0, 44.0),
            "rough_dark": (40.0, 24.0, 16.0),
            "rough_mid": (78.0, 50.0, 34.0),
            "rough_light": (110.0, 72.0, 48.0),
            "diff_dark": (34.0, 20.0, 14.0),
            "diff_mid": (74.0, 46.0, 32.0),
            "diff_light": (116.0, 76.0, 52.0),
            "imp_dark": (28.0, 16.0, 12.0),
            "imp_mid": (70.0, 44.0, 30.0),
            "imp_light": (122.0, 82.0, 56.0),
            "strata_hi": (138.0, 96.0, 66.0),
            "shadow_tint": (0.82, 0.68, 0.62),
            "craters": 0,
            "grooves": 0.20,
            "channels": 0.0,
            "ambient": 0.30,
            "diffuse": 0.92,
            "shadow_min": 0.24,
        },
    },
    "mercury": {
        "seed": 202,
        "geology": "mercury_craters",
        # Matched directly to MESSENGER ray-crater minimap (data/maps/merc_01_b.png)
        "surface": {
            "dozed_dark": (56.0, 55.0, 58.0),
            "dozed_light": (96.0, 94.0, 99.0),
            "clear_dark": (68.0, 65.0, 68.0),
            "clear_mid": (88.0, 84.0, 86.0),
            "clear_light": (118.0, 114.0, 118.0),
            "rough_dark": (72.0, 70.0, 74.0),
            "rough_mid": (106.0, 103.0, 107.0),
            "rough_light": (146.0, 146.0, 152.0),
            "diff_dark": (60.0, 60.0, 66.0),
            "diff_mid": (122.0, 123.0, 130.0),
            "diff_light": (166.0, 168.0, 178.0),
            "imp_dark": (48.0, 48.0, 56.0),
            "imp_mid": (132.0, 134.0, 144.0),
            "imp_light": (184.0, 188.0, 200.0),
            "strata_hi": (200.0, 204.0, 214.0),
            "shadow_tint": (0.72, 0.72, 0.78),
            "craters": 12,
            "grooves": 0.0,
            "channels": 0.0,
            "ambient": 0.28,
            "diffuse": 1.00,
            "shadow_min": 0.16,
        },
        "underground": {
            "dozed_dark": (34.0, 34.0, 38.0),
            "dozed_light": (78.0, 76.0, 82.0),
            "clear_dark": (42.0, 42.0, 46.0),
            "clear_mid": (66.0, 65.0, 70.0),
            "clear_light": (92.0, 90.0, 96.0),
            "rough_dark": (36.0, 36.0, 40.0),
            "rough_mid": (74.0, 72.0, 78.0),
            "rough_light": (108.0, 108.0, 114.0),
            "diff_dark": (30.0, 30.0, 35.0),
            "diff_mid": (70.0, 70.0, 76.0),
            "diff_light": (116.0, 116.0, 124.0),
            "imp_dark": (24.0, 24.0, 28.0),
            "imp_mid": (66.0, 66.0, 72.0),
            "imp_light": (122.0, 122.0, 130.0),
            "strata_hi": (140.0, 140.0, 148.0),
            "shadow_tint": (0.74, 0.74, 0.80),
            "craters": 0,
            "grooves": 0.15,
            "channels": 0.0,
            "ambient": 0.28,
            "diffuse": 0.94,
            "shadow_min": 0.22,
        },
    },
    "ganymede": {
        "seed": 303,
        "geology": "ganymede_sulci",
        # Matched directly to Uruk Sulcus / Galileo Regio minimap (data/maps/ganymede_01_b.png)
        "surface": {
            "dozed_dark": (84.0, 78.0, 74.0),
            "dozed_light": (128.0, 121.0, 115.0),
            "clear_dark": (102.0, 96.0, 90.0),
            "clear_mid": (132.0, 125.0, 119.0),
            "clear_light": (166.0, 158.0, 150.0),
            "rough_dark": (48.0, 43.0, 44.0),
            "rough_mid": (82.0, 76.0, 76.0),
            "rough_light": (114.0, 106.0, 104.0),
            "diff_dark": (34.0, 30.0, 32.0),
            "diff_mid": (64.0, 58.0, 59.0),
            "diff_light": (104.0, 96.0, 93.0),
            "imp_dark": (24.0, 21.0, 23.0),
            "imp_mid": (48.0, 44.0, 46.0),
            "imp_light": (118.0, 112.0, 106.0),
            "strata_hi": (146.0, 140.0, 132.0),
            "shadow_tint": (0.80, 0.76, 0.80),
            "craters": 10,
            "grooves": 1.0,
            "channels": 0.0,
            "ambient": 0.30,
            "diffuse": 0.94,
            "shadow_min": 0.22,
        },
        "underground": {
            "dozed_dark": (32.0, 29.0, 30.0),
            "dozed_light": (76.0, 70.0, 72.0),
            "clear_dark": (40.0, 36.0, 38.0),
            "clear_mid": (62.0, 57.0, 59.0),
            "clear_light": (86.0, 80.0, 82.0),
            "rough_dark": (32.0, 29.0, 31.0),
            "rough_mid": (64.0, 58.0, 60.0),
            "rough_light": (96.0, 90.0, 90.0),
            "diff_dark": (26.0, 23.0, 25.0),
            "diff_mid": (58.0, 52.0, 54.0),
            "diff_light": (98.0, 92.0, 92.0),
            "imp_dark": (20.0, 18.0, 20.0),
            "imp_mid": (50.0, 46.0, 48.0),
            "imp_light": (102.0, 96.0, 96.0),
            "strata_hi": (124.0, 118.0, 116.0),
            "shadow_tint": (0.80, 0.76, 0.82),
            "craters": 0,
            "grooves": 0.45,
            "channels": 0.0,
            "ambient": 0.28,
            "diffuse": 0.92,
            "shadow_min": 0.24,
        },
    },
}


def shade_pixel(
    rgb: Tuple[float, float, float],
    nx: float,
    ny: float,
    nz: float,
    pal: Dict,
    cast_shadow: float = 1.0,
    ao: float = 1.0,
    alpha: int = 255,
) -> Tuple[int, int, int, int]:
    nlen = math.sqrt(nx * nx + ny * ny + nz * nz)
    if nlen > 1e-6:
        nx, ny, nz = nx / nlen, ny / nlen, nz / nlen
    ndotl = max(0.0, nx * SUN_X + ny * SUN_Y + nz * SUN_Z)
    direct = pal["diffuse"] * ndotl * cast_shadow
    lum = (pal["ambient"] + direct) * ao
    st = pal["shadow_tint"]
    sh = 1.0 - clamp(ndotl * cast_shadow)
    r = int(clamp(rgb[0] * lum * (1.0 - sh * (1.0 - st[0])) + 12.0 * ndotl * cast_shadow, 0.0, 255.0))
    g = int(clamp(rgb[1] * lum * (1.0 - sh * (1.0 - st[1])) + 7.0 * ndotl * cast_shadow, 0.0, 255.0))
    b = int(clamp(rgb[2] * lum * (1.0 - sh * (1.0 - st[2])), 0.0, 255.0))
    return (r, g, b, alpha)


def ray_shadow_toroidal(
    hgrid: List[List[float]],
    ix: int,
    iy: int,
    n: int,
    steps: int,
    step_scale: float,
    sun_slope: float,
    shadow_min: float,
) -> float:
    h0 = hgrid[iy][ix]
    max_occ = 0.0
    for s in range(1, steps + 1):
        dist = s * step_scale
        sx = int(ix + SUN_DU * dist) % n
        sy = int(iy + SUN_DV * dist) % n
        diff = hgrid[sy][sx] - (h0 + s * sun_slope)
        if diff > max_occ:
            max_occ = diff
    occ = clamp(max_occ * 6.0, 0.0, 1.0)
    return 1.0 - occ * (1.0 - shadow_min)


def slice_toroidal_row(
    sheet: Image.Image,
    row_idx: int,
    rgba_grid: List[List[Tuple[int, int, int, int]]],
    n: int,
    dmask: List[List[bool]],
    hgrid: List[List[float]] | None = None,
    max_lift: float = 0.0,
) -> None:
    px_out = sheet.load()
    y_off = row_idx * CELL_H
    for ty in range(4):
        for tx in range(4):
            col_idx = ty * 4 + tx
            x_off = col_idx * CELL_W
            for py in range(CELL_H):
                for px in range(CELL_W):
                    if not dmask[py][px]:
                        continue
                    u, v = screen_to_uv(px, py)
                    sx = int(((tx + u) % 4.0) / 4.0 * n) % n
                    sy = int(((ty + v) % 4.0) / 4.0 * n) % n
                    rgba = rgba_grid[sy][sx]
                    if max_lift > 0.0 and hgrid is not None:
                        # Strictly seam-safe interior vertical lift (zero displacement on all tile edges)
                        edge_dist = min(u, 1.0 - u, v, 1.0 - v)
                        seam_safe = smoothstep(0.0, 0.22, edge_dist)
                        lift = int(round(clamp(hgrid[sy][sx], 0.0, 1.1) * max_lift * seam_safe))
                        top_y = max(0, py - lift)
                        if lift <= 0:
                            px_out[x_off + px, y_off + py] = rgba
                        else:
                            for fy in range(top_y, py + 1):
                                if fy == top_y:
                                    px_out[x_off + px, y_off + fy] = rgba
                                else:
                                    frac = (fy - top_y) / max(1, lift)
                                    band = 0.94 + 0.06 * math.sin((fy + sx) * 0.55)
                                    cliff_dim = (0.82 + 0.16 * (1.0 - frac)) * band
                                    px_out[x_off + px, y_off + fy] = (
                                        int(rgba[0] * cliff_dim),
                                        int(rgba[1] * cliff_dim),
                                        int(rgba[2] * cliff_dim),
                                        255,
                                    )
                    else:
                        px_out[x_off + px, y_off + py] = rgba
            apply_rgb_edge_bleed(sheet, col_idx, row_idx, radius=2)


def edge_blend_alpha(u: float, v: float, mask: int, fade: float, warp: float, grit: float = 0.5) -> float:
    """SET bit means blend FROM that neighboring terrain with organic wind-drift warp and
    high-frequency grain erosion so borders never read as hard diamond stripes."""
    if mask == 0:
        return 0.0
    d = 1.0
    if mask & 1:
        d = min(d, 1.0 - u)
    if mask & 2:
        d = min(d, u)
    if mask & 4:
        d = min(d, 1.0 - v)
    if mask & 8:
        d = min(d, v)
    # Continuous smooth-inward irregular tongue warp (zero flat cliff collar at d=0)
    edge_w = smoothstep(0.0, 0.22, d)
    shifted = d + (warp - 0.5) * 0.42 * edge_w + (grit - 0.5) * 0.18 * edge_w
    return 1.0 - smoothstep(0.0, fade, shifted)


def mean_rgb_of_grid(rgba_grid: List[List[Tuple[int, int, int, int]]], step: int = 8) -> Tuple[float, float, float]:
    sr = sg = sb = cnt = 0
    n = len(rgba_grid)
    for y in range(0, n, step):
        row = rgba_grid[y]
        for x in range(0, n, step):
            r, g, b, a = row[x]
            if a > 0:
                sr += r
                sg += g
                sb += b
                cnt += 1
    if cnt == 0:
        return (128.0, 96.0, 72.0)
    return (sr / cnt, sg / cnt, sb / cnt)


def build_apron_texture(
    tier_kind: str,
    ref_rgba: List[List[Tuple[int, int, int, int]]],
    pal: Dict,
    seed: int,
    is_ug: bool,
    apron_n: int = 256,
) -> List[List[Tuple[int, int, int, int]]]:
    """Build a strictly 1-tile-periodic apron texture matched in BOTH mean RGB and
    micro-grain/fracture contrast to ref_rgba so edge blends dissolve seamlessly."""
    target_r, target_g, target_b = mean_rgb_of_grid(ref_rgba, step=8)
    hgrid = [[0.0] * apron_n for _ in range(apron_n)]
    cgrid = [[(0.0, 0.0, 0.0)] * apron_n for _ in range(apron_n)]
    pts_w1 = periodic_worley_table(4, seed + 401) if tier_kind in ("rough", "difficult") else None
    pts_w2 = periodic_worley_table(7, seed + 457) if tier_kind in ("rough", "difficult") else None

    for iy in range(apron_n):
        v = iy / float(apron_n)
        hrow = hgrid[iy]
        crow = cgrid[iy]
        for ix in range(apron_n):
            u = ix / float(apron_n)
            f_lo = periodic_fbm(u, v, base_period=3, octaves=3, seed=seed + 19, domain_scale=1.0)
            f_mid = periodic_fbm(u, v, base_period=9, octaves=3, seed=seed + 61, domain_scale=1.0)
            f_hi = periodic_fbm(u, v, base_period=24, octaves=2, seed=seed + 113, domain_scale=1.0)
            f_grit = periodic_fbm(u, v, base_period=48, octaves=2, seed=seed + 251, domain_scale=1.0)
            if tier_kind == "clear":
                h = f_lo * 0.28 + f_mid * 0.34 + f_hi * 0.24 + f_grit * 0.14
                var = (f_lo - 0.5) * 0.22 + (f_mid - 0.5) * 0.18 + (f_hi - 0.5) * 0.16 + (f_grit - 0.5) * 0.10
            elif tier_kind == "rough":
                wu = (u + (f_lo - 0.5) * 0.12) % 1.0
                wv = (v + (f_mid - 0.5) * 0.12) % 1.0
                _, e1 = periodic_worley(wu, wv, 4, pts_w1, 1.0)
                _, e2 = periodic_worley(wu, wv, 7, pts_w2, 1.0)
                blk = smoothstep(0.03, 0.36, e1) * 0.58 + smoothstep(0.03, 0.32, e2) * 0.42
                h = blk * 0.56 + f_mid * 0.20 + f_hi * 0.14 + f_grit * 0.10
                var = (blk - 0.5) * 0.34 + (f_mid - 0.5) * 0.18 + (f_grit - 0.5) * 0.14
            elif tier_kind == "difficult":
                wu = (u + (f_lo - 0.5) * 0.14) % 1.0
                wv = (v + (f_mid - 0.5) * 0.14) % 1.0
                _, e1 = periodic_worley(wu, wv, 4, pts_w1, 1.0)
                _, e2 = periodic_worley(wu, wv, 7, pts_w2, 1.0)
                blk = smoothstep(0.04, 0.24, e1) * 0.68 + smoothstep(0.03, 0.22, e2) * 0.32
                h = blk * 0.68 + f_mid * 0.14 + f_hi * 0.10 + f_grit * 0.08
                var = (blk - 0.5) * 0.48 + (f_mid - 0.5) * 0.16 + (f_grit - 0.5) * 0.12
            else:  # dozed graded berm
                h = f_lo * 0.16 + f_mid * 0.28 + f_hi * 0.30 + f_grit * 0.26
                var = (f_mid - 0.5) * 0.16 + (f_hi - 0.5) * 0.18 + (f_grit - 0.5) * 0.16
            hrow[ix] = h
            tone = 1.0 + var
            crow[ix] = (
                clamp(target_r * tone, 0.0, 255.0),
                clamp(target_g * tone, 0.0, 255.0),
                clamp(target_b * tone, 0.0, 255.0),
            )

    strength = 7.2 if tier_kind == "clear" else (9.6 if tier_kind == "rough" else (14.2 if tier_kind == "difficult" else 6.4))
    if is_ug:
        strength *= 0.80
    shaded = [[(0, 0, 0, 255)] * apron_n for _ in range(apron_n)]
    p = dict(pal)
    p["ambient"] = pal["ambient"] + 0.04
    p["diffuse"] = pal["diffuse"] * 0.92
    for iy in range(apron_n):
        im1 = (iy - 1) % apron_n
        ip1 = (iy + 1) % apron_n
        h_row = hgrid[iy]
        h_m1 = hgrid[im1]
        h_p1 = hgrid[ip1]
        c_row = cgrid[iy]
        s_row = shaded[iy]
        for ix in range(apron_n):
            jm1 = (ix - 1) % apron_n
            jp1 = (ix + 1) % apron_n
            dhdu = (h_row[jp1] - h_row[jm1]) * 0.5 * strength
            dhdv = (h_p1[ix] - h_m1[ix]) * 0.5 * strength
            gx = (dhdu - dhdv) * 0.7
            gy = (dhdu + dhdv) * 0.7
            s_row[ix] = shade_pixel(c_row[ix], -gx, -gy, 1.0, p, cast_shadow=1.0)

    # Exact mean-RGB rescaling to eliminate any residual shade drift vs base tier
    mr, mg, mb = mean_rgb_of_grid(shaded, step=4)
    kr = target_r / max(mr, 1.0)
    kg = target_g / max(mg, 1.0)
    kb = target_b / max(mb, 1.0)
    for iy in range(apron_n):
        s_row = shaded[iy]
        for ix in range(apron_n):
            r, g, b, _ = s_row[ix]
            s_row[ix] = (
                int(clamp(r * kr, 0.0, 255.0)),
                int(clamp(g * kg, 0.0, 255.0)),
                int(clamp(b * kb, 0.0, 255.0)),
                255,
            )
    return shaded


def build_blend_row(
    sheet: Image.Image,
    row_idx: int,
    src_rgba: List[List[Tuple[int, int, int, int]]],
    n: int,
    dmask: List[List[bool]],
    seed: int,
    fade: float,
    max_alpha: int,
) -> None:
    """Build 16-bitmask soft organic edge-blend overlay with continuous constant-seed warp
    sampling from a strictly 1-tile-periodic apron texture."""
    px_out = sheet.load()
    y_off = row_idx * CELL_H

    for mask in range(16):
        if mask == 0:
            continue
        x_off = mask * CELL_W
        for py in range(CELL_H):
            for px in range(CELL_W):
                if not dmask[py][px]:
                    continue
                u, v = screen_to_uv(px, py)
                cu = clamp(u)
                cv = clamp(v)
                # Constant seed across all 16 bitmasks so adjacent edge warps stay 100% continuous!
                warp = periodic_fbm(cu, cv, base_period=3, octaves=3, seed=seed, domain_scale=1.0)
                grit = periodic_fbm(cu, cv, base_period=18, octaves=2, seed=seed + 311, domain_scale=1.0)
                af = edge_blend_alpha(cu, cv, mask, fade=fade, warp=warp, grit=grit)
                alpha = int(clamp(af * max_alpha, 0.0, 255.0))
                if alpha <= 0:
                    continue
                sx = int(cu * n) % n
                sy = int(cv * n) % n
                r, g, b, _ = src_rgba[sy][sx]
                px_out[x_off + px, y_off + py] = (r, g, b, alpha)
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=2)


def _compute_row_chunk(args):
    """Worker computing height & albedo rows [y0, y1) on the n x n toroidal grid."""
    (
        y0, y1, n, domain, pal, seed, is_ug, geology,
        pts_rough_lg, pts_rough_sm, pts_diff_lg, pts_diff_sm, pts_imp,
        craters, craters_dense_sm, craters_dense_md, craters_tiny,
    ) = args

    rows_h_doz = []
    rows_h_clr = []
    rows_h_rgh = []
    rows_h_dif = []
    rows_h_imp = []
    rows_c_doz = []
    rows_c_clr = []
    rows_c_rgh = []
    rows_c_dif = []
    rows_c_imp = []

    for iy in range(y0, y1):
        v = (iy / n) * domain
        hd_row = [0.0] * n
        hc_row = [0.0] * n
        hr_row = [0.0] * n
        hf_row = [0.0] * n
        hi_row = [0.0] * n
        cd_row = [(0.0, 0.0, 0.0)] * n
        cc_row = [(0.0, 0.0, 0.0)] * n
        cr_row = [(0.0, 0.0, 0.0)] * n
        cf_row = [(0.0, 0.0, 0.0)] * n
        ci_row = [(0.0, 0.0, 0.0)] * n

        for ix in range(n):
            u = (ix / n) * domain

            macro = periodic_fbm(u, v, 4, 3, seed + 11, domain)
            mid = periodic_fbm(u, v, 8, 3, seed + 37, domain)
            warp_u = (periodic_fbm(u, v, 4, 2, seed + 61, domain) - 0.5) * 0.42
            warp_v = (periodic_fbm(u, v, 4, 2, seed + 89, domain) - 0.5) * 0.42
            wu = (u + warp_u) % domain
            wv = (v + warp_v) % domain

            ridged = periodic_ridged_fbm(wu, wv, 8, 3, seed + 113, domain)
            grit = periodic_value_noise((u / domain) * 64.0, (v / domain) * 64.0, 64, 64, seed + 149)
            micro = periodic_value_noise((u / domain) * 128.0, (v / domain) * 128.0, 128, 128, seed + 173)
            fine256 = periodic_value_noise((u / domain) * 256.0, (v / domain) * 256.0, 256, 256, seed + 227)
            grain512 = periodic_value_noise((u / domain) * 512.0, (v / domain) * 512.0, 512, 512, seed + 263)
            pebble1024 = hash2(ix, iy, seed + 293)

            # Crisp 2x-HD Factorio-style micro-grit & desert pebble height/albedo modulation
            micro_bump = (fine256 - 0.5) * 0.028 + (grain512 - 0.5) * 0.022 + (pebble1024 - 0.5) * 0.011
            pebble_hi = smoothstep(0.82, 0.97, grain512 * 0.55 + pebble1024 * 0.45)
            pebble_lo = smoothstep(0.82, 0.97, (1.0 - grain512) * 0.55 + (1.0 - pebble1024) * 0.45)

            # ---- 0: Dozed (true 256x128 HD compacted regolith, crushed gravel, fine grader striations & dry micro-cracks) ----
            doz_macro = periodic_fbm(wu, wv, 8, 3, seed + 151, domain)
            doz_med = periodic_fbm(u, v, 32, 3, seed + 181, domain)
            # Calm, natural earth grading (no blotchy low-res mud patches)
            grade_tone = smoothstep(0.18, 0.82, doz_macro * 0.55 + doz_med * 0.45)

            # Fine RoboDozer blade/compactor striations at true HD spacing (~11 fine ruts/tile, broken up by gravel)
            rut_wobble = (doz_med - 0.5) * 0.85 + (grit - 0.5) * 0.45
            rut_mask = smoothstep(0.28, 0.72, doz_macro * 0.6 + mid * 0.4)
            rut_primary = 0.5 + 0.5 * math.sin((u / domain) * 2.0 * math.pi * 44.0 + rut_wobble)
            rut_fine = 0.5 + 0.5 * math.sin((u / domain) * 2.0 * math.pi * 88.0 + rut_wobble * 1.4)
            tracks = (rut_primary * 0.65 + rut_fine * 0.35 - 0.5) * rut_mask

            # Crisp dry compacted-regolith hairline micro-cracks (Factorio desert-earth texture tie-in)
            crack_a = periodic_ridged_fbm(wu, wv, 32, 2, seed + 317, domain)
            crack_b = periodic_ridged_fbm(u, v, 64, 2, seed + 331, domain)
            cracks = smoothstep(0.84, 0.96, crack_a * 0.62 + crack_b * 0.38) * (0.45 + 0.55 * (1.0 - rut_mask))

            # Scattered tiny compacted gravel clods & sharp stones at true 256px-per-tile frequency
            gravel_hi = smoothstep(0.76, 0.94, fine256 * 0.48 + grain512 * 0.52)
            gravel_lo = smoothstep(0.76, 0.94, (1.0 - fine256) * 0.48 + (1.0 - grain512) * 0.52)
            stone_speck = smoothstep(0.89, 0.985, micro * 0.25 + fine256 * 0.35 + grain512 * 0.40)

            hd = (
                (grade_tone - 0.5) * 0.055
                + (doz_med - 0.5) * 0.065
                + (grit - 0.5) * 0.085
                + (micro - 0.5) * 0.075
                + (fine256 - 0.5) * 0.068
                + (grain512 - 0.5) * 0.052
                + (pebble1024 - 0.5) * 0.018
                + tracks * 0.030
                - cracks * 0.072
                + stone_speck * 0.058
            )

            dc = lerp_rgb(pal["dozed_dark"], pal["dozed_light"], 0.22 + grade_tone * 0.56)
            # Fine multi-scale soil & crushed basalt aggregate contrast
            dc = lerp_rgb(dc, pal["dozed_light"], smoothstep(0.56, 0.88, micro * 0.45 + fine256 * 0.55) * 0.24 + gravel_hi * 0.20 + pebble_hi * 0.16)
            dc = lerp_rgb(dc, pal["dozed_dark"], smoothstep(0.56, 0.88, 1.0 - (micro * 0.45 + fine256 * 0.55)) * 0.24 + gravel_lo * 0.22 + pebble_lo * 0.18)
            # Hairline dark cracks & subtle sunlit gravel pebbles
            dc = lerp_rgb(dc, (pal["dozed_dark"][0] * 0.62, pal["dozed_dark"][1] * 0.58, pal["dozed_dark"][2] * 0.56), cracks * 0.52)
            dc = lerp_rgb(dc, (min(255.0, pal["dozed_light"][0] * 1.12), min(255.0, pal["dozed_light"][1] * 1.10), min(255.0, pal["dozed_light"][2] * 1.08)), stone_speck * 0.34)
            dc = lerp_rgb(dc, (dc[0] * 1.05, dc[1] * 1.04, dc[2] * 1.03), max(0.0, tracks) * 0.14)
            hd_row[ix] = hd
            cd_row[ix] = dc

            # ---- 1..4: Planet-specific surface & underground geology ----
            if not is_ug and geology == "ganymede_sulci":
                gp1 = ((u + v) / domain) * 2.0 * math.pi * 6.0 + (macro - 0.5) * 2.8
                gp2 = ((u + v) / domain) * 2.0 * math.pi * 12.0 + (mid - 0.5) * 2.0
                sulci_amp = 0.45 + 0.55 * macro
                sulci = 0.5 + 0.5 * math.sin(gp1) * sulci_amp
                sulci_fine = 0.5 + 0.5 * math.sin(gp2) * (0.4 + 0.6 * mid)
                hc = (sulci - 0.5) * 0.20 + (sulci_fine - 0.5) * 0.09 + (macro - 0.5) * 0.16 + grit * 0.07 + micro * 0.05
                ct_h, ct_r = periodic_craters(u, v, domain, craters_tiny)
                hc += ct_h * 0.90
                tc = clamp(sulci * 0.48 + sulci_fine * 0.22 + macro * 0.18 + grit * 0.12)
                cc = lerp_rgb(pal["clear_dark"], pal["clear_mid"], smoothstep(0.16, 0.58, tc))
                cc = lerp_rgb(cc, pal["clear_light"], smoothstep(0.56, 0.92, tc))
                cc = lerp_rgb(cc, (186.0, 178.0, 168.0), smoothstep(0.76, 0.96, sulci * 0.65 + sulci_fine * 0.35) * 0.32)
                if ct_r > 0.0:
                    cc = lerp_rgb(cc, (192.0, 184.0, 176.0), ct_r * 0.48)
                cc = lerp_rgb(cc, pal["clear_dark"], smoothstep(0.76, 0.96, 1.0 - micro) * 0.14 + pebble_lo * 0.16)
                cc = lerp_rgb(cc, pal["clear_light"], pebble_hi * 0.14)
                hc_row[ix] = hc + micro_bump * 0.85
                cc_row[ix] = cc

                c1_h, c1_r = periodic_craters(u, v, domain, craters_dense_sm)
                c2_h, c2_r = periodic_craters(u, v, domain, craters_dense_md)
                furrow = 0.5 + 0.5 * math.sin(((u + v) / domain) * 2.0 * math.pi * 8.0 + (mid - 0.5) * 2.2)
                mesa_r = clamp(0.46 + (c1_h + c2_h * 0.65) * 0.85 + (furrow - 0.5) * 0.20 + (ridged - 0.5) * 0.22 + (grit - 0.5) * 0.14)
                rc = lerp_rgb(pal["rough_dark"], pal["rough_mid"], smoothstep(0.14, 0.56, mesa_r))
                rc = lerp_rgb(rc, pal["rough_light"], smoothstep(0.54, 0.92, mesa_r + (c1_r + c2_r) * 0.32))
                rc = lerp_rgb(rc, pal["rough_dark"], pebble_lo * 0.14)
                rc = lerp_rgb(rc, pal["rough_light"], pebble_hi * 0.12)
                hr_row[ix] = mesa_r + micro_bump * 0.70
                cr_row[ix] = rc

                ridge_band = 1.0 - abs(math.sin(((u + v) / domain) * 2.0 * math.pi * 5.0 + (macro - 0.5) * 1.8))
                mesa_d = clamp(0.32 + ridge_band * 0.46 + c2_h * 0.90 + ridged * 0.26 + grit * 0.08)
                dc2 = lerp_rgb(pal["diff_dark"], pal["diff_mid"], smoothstep(0.12, 0.52, mesa_d))
                dc2 = lerp_rgb(dc2, pal["diff_light"], smoothstep(0.50, 0.90, mesa_d + c2_r * 0.28))
                hf_row[ix] = mesa_d + micro_bump * 0.55
                cf_row[ix] = dc2

                _, edge_m = periodic_worley(wu, wv, 6, pts_imp, domain)
                massif = smoothstep(0.05, 0.36, edge_m)
                peak = clamp(massif * 0.58 + ridged * 0.48 + c2_r * 0.20 + mid * 0.12 + grit * 0.06)
                ic = lerp_rgb(pal["imp_dark"], pal["imp_mid"], smoothstep(0.08, 0.48, peak))
                ic = lerp_rgb(ic, pal["imp_light"], smoothstep(0.46, 0.88, peak))
                ic = lerp_rgb(ic, pal["strata_hi"], smoothstep(0.76, 0.96, peak) * 0.42)
                hi_row[ix] = peak + micro_bump * 0.45
                ci_row[ix] = ic

            elif not is_ug and geology == "mercury_craters":
                ray_phase = ((u * 0.7 - v * 1.0) / domain) * 2.0 * math.pi * 2.0 + (macro - 0.5) * 1.6
                rays = smoothstep(0.56, 0.94, 0.5 + 0.5 * math.sin(ray_phase) * 0.65 + mid * 0.35)
                hc = macro * 0.22 + mid * 0.20 + ridged * 0.12 + grit * 0.10 + micro * 0.06
                ct_h, ct_r = periodic_craters(u, v, domain, craters)
                hc += ct_h * 0.78
                tc = clamp(macro * 0.36 + mid * 0.34 + grit * 0.30)
                cc = lerp_rgb(pal["clear_dark"], pal["clear_mid"], smoothstep(0.18, 0.60, tc))
                cc = lerp_rgb(cc, pal["clear_light"], smoothstep(0.55, 0.92, tc * 0.65 + rays * 0.55))
                if ct_r > 0.0:
                    cc = lerp_rgb(cc, (152.0, 152.0, 160.0), ct_r * 0.42)
                cc = lerp_rgb(cc, pal["clear_dark"], smoothstep(0.76, 0.96, 1.0 - micro) * 0.16 + pebble_lo * 0.18)
                cc = lerp_rgb(cc, pal["clear_light"], pebble_hi * 0.16)
                hc_row[ix] = hc + micro_bump * 0.95
                cc_row[ix] = cc

                c1_h, c1_r = periodic_craters(u, v, domain, craters_dense_sm)
                c2_h, c2_r = periodic_craters(u, v, domain, craters_dense_md)
                mesa_r = clamp(0.48 + (c1_h * 0.75 + c2_h * 0.65) + (rays - 0.3) * 0.18 + (ridged - 0.5) * 0.24 + (grit - 0.5) * 0.14)
                rc = lerp_rgb(pal["rough_dark"], pal["rough_mid"], smoothstep(0.12, 0.54, mesa_r))
                rc = lerp_rgb(rc, pal["rough_light"], smoothstep(0.50, 0.90, mesa_r + (c1_r + c2_r) * 0.38))
                rc = lerp_rgb(rc, pal["rough_dark"], pebble_lo * 0.15)
                rc = lerp_rgb(rc, pal["rough_light"], pebble_hi * 0.14)
                hr_row[ix] = mesa_r + micro_bump * 0.75
                cr_row[ix] = rc

                scarp = periodic_ridged_fbm(wu, wv, 6, 4, seed + 443, domain)
                mesa_d = clamp(0.38 + c2_h * 1.15 + scarp * 0.52 + grit * 0.10)
                dc2 = lerp_rgb(pal["diff_dark"], pal["diff_mid"], smoothstep(0.10, 0.46, mesa_d))
                dc2 = lerp_rgb(dc2, pal["diff_light"], smoothstep(0.44, 0.86, mesa_d + c2_r * 0.35))
                strata = 0.5 + 0.5 * math.sin(mesa_d * 26.0 + mid * 2.0)
                dc2 = lerp_rgb(dc2, pal["strata_hi"], smoothstep(0.76, 0.96, strata) * 0.26)
                hf_row[ix] = mesa_d + micro_bump * 0.55
                cf_row[ix] = dc2

                _, edge_m = periodic_worley(wu, wv, 6, pts_imp, domain)
                massif = smoothstep(0.05, 0.34, edge_m)
                peak = clamp(massif * 0.56 + ridged * 0.50 + c2_r * 0.26 + mid * 0.12 + grit * 0.06)
                ic = lerp_rgb(pal["imp_dark"], pal["imp_mid"], smoothstep(0.08, 0.42, peak))
                ic = lerp_rgb(ic, pal["imp_light"], smoothstep(0.38, 0.82, peak))
                ic = lerp_rgb(ic, pal["strata_hi"], smoothstep(0.72, 0.94, peak) * 0.40)
                hi_row[ix] = peak + micro_bump * 0.45
                ci_row[ix] = ic

            else:
                # === MARS (Iani Chaos) & Underground layers ===
                hc = macro * 0.30 + mid * 0.24 + ridged * 0.14 + grit * 0.08 + micro * 0.05
                chan = 0.0
                if pal["channels"] > 0.0:
                    c_noise = periodic_fbm(wu, wv, 4, 3, seed + 199, domain)
                    chan = 1.0 - abs(2.0 * c_noise - 1.0)
                    chan = smoothstep(0.68, 0.96, chan) * pal["channels"]
                    hc -= chan * 0.14
                groove = 0.0
                if pal["grooves"] > 0.0:
                    gp = ((u - v * 0.8) / domain) * 2.0 * math.pi * 2.0 + macro * 2.4
                    groove = 0.5 + 0.5 * math.sin(gp)
                    hc += (groove - 0.5) * 0.12 * pal["grooves"]
                crater_rim = 0.0
                if craters:
                    ch, crater_rim = periodic_craters(u, v, domain, craters)
                    hc += ch * 0.72

                tc = clamp(macro * 0.42 + mid * 0.34 + grit * 0.24)
                cc = lerp_rgb(pal["clear_dark"], pal["clear_mid"], smoothstep(0.16, 0.58, tc))
                cc = lerp_rgb(cc, pal["clear_light"], smoothstep(0.54, 0.90, tc * 0.65 + ridged * 0.35))
                if chan > 0.0:
                    cc = lerp_rgb(cc, pal["clear_light"], chan * 0.22)
                if crater_rim > 0.0:
                    cc = lerp_rgb(cc, pal["clear_light"], crater_rim * 0.34)
                if pal["grooves"] > 0.0:
                    cc = lerp_rgb(cc, pal["strata_hi"], (groove - 0.5) * 0.14 * pal["grooves"])
                cc = lerp_rgb(cc, pal["clear_dark"], smoothstep(0.76, 0.96, 1.0 - micro) * 0.16 + pebble_lo * 0.20)
                cc = lerp_rgb(cc, pal["clear_light"], pebble_hi * 0.17)
                hc_row[ix] = hc + micro_bump * 1.05
                cc_row[ix] = cc

                _, edge_r1 = periodic_worley(wu, wv, len(pts_rough_lg), pts_rough_lg, domain)
                _, edge_r2 = periodic_worley(wu, wv, len(pts_rough_sm), pts_rough_sm, domain)
                block1 = smoothstep(0.02, 0.36, edge_r1)
                block2 = smoothstep(0.02, 0.32, edge_r2)
                field_density = smoothstep(0.22, 0.72, macro * 0.70 + mid * 0.30)
                mesa_r = clamp((block1 * 0.58 + block2 * 0.42) * (0.38 + 0.80 * field_density))
                mesa_r = smoothstep(0.04, 0.72, mesa_r) * 0.76 + ridged * 0.16 + grit * 0.10
                if is_ug:
                    mesa_r = block2 * 0.55 + grit * 0.30 + micro * 0.15
                rc = lerp_rgb(pal["rough_dark"], pal["rough_mid"], smoothstep(0.08, 0.54, mesa_r))
                rc = lerp_rgb(rc, pal["rough_light"], smoothstep(0.48, 0.90, mesa_r))
                if not is_ug:
                    rc = lerp_rgb(pal["clear_mid"], rc, smoothstep(0.16, 0.62, mesa_r))
                rc = lerp_rgb(rc, pal["rough_dark"], pebble_lo * 0.16)
                rc = lerp_rgb(rc, pal["rough_light"], pebble_hi * 0.14)
                hr_row[ix] = mesa_r + micro_bump * 0.80
                cr_row[ix] = rc

                _, edge_d1 = periodic_worley(wu, wv, len(pts_diff_lg), pts_diff_lg, domain)
                _, edge_d2 = periodic_worley(wu, wv, len(pts_diff_sm), pts_diff_sm, domain)
                plateau1 = smoothstep(0.04, 0.24, edge_d1)
                plateau2 = smoothstep(0.03, 0.20, edge_d2)
                mesa_d = clamp(plateau1 * 0.72 + plateau2 * 0.28)
                mesa_d = smoothstep(0.05, 0.52, mesa_d) * 0.88 + ridged * 0.18 + grit * 0.06
                if is_ug:
                    stepped = math.floor(mesa_d * 4.5) / 4.5 + (mesa_d * 4.5 - math.floor(mesa_d * 4.5)) ** 2.4 / 4.5
                    mesa_d = stepped * 0.88 + grit * 0.12
                dc2 = lerp_rgb(pal["diff_dark"], pal["diff_mid"], smoothstep(0.06, 0.45, mesa_d))
                dc2 = lerp_rgb(dc2, pal["diff_light"], smoothstep(0.42, 0.88, mesa_d))
                if not is_ug:
                    strata = 0.5 + 0.5 * math.sin(mesa_d * 30.0 + mid * 2.5)
                    band = smoothstep(0.76, 0.96, strata) * smoothstep(0.18, 0.65, mesa_d) * (1.0 - smoothstep(0.72, 0.92, mesa_d))
                    dc2 = lerp_rgb(dc2, pal["strata_hi"], band * 0.45)
                dc2 = lerp_rgb(dc2, pal["diff_dark"], pebble_lo * 0.14)
                hf_row[ix] = mesa_d + micro_bump * 0.60
                cf_row[ix] = dc2

                _, edge_m = periodic_worley(wu, wv, len(pts_imp), pts_imp, domain)
                massif = smoothstep(0.04, 0.34, edge_m)
                peak = clamp(massif * 0.62 + ridged * 0.48 + mid * 0.14 + grit * 0.06)
                if is_ug:
                    folded = 1.0 - abs(math.sin((macro * 2.4 + mid * 1.6) * math.pi))
                    peak = clamp(folded * 0.55 + ridged * 0.35 + grit * 0.10)
                ic = lerp_rgb(pal["imp_dark"], pal["imp_mid"], smoothstep(0.08, 0.44, peak))
                ic = lerp_rgb(ic, pal["imp_light"], smoothstep(0.40, 0.86, peak))
                if not is_ug:
                    strata_m = 0.5 + 0.5 * math.sin(peak * 34.0 + macro * 2.8)
                    band_m = smoothstep(0.74, 0.96, strata_m) * smoothstep(0.20, 0.72, peak)
                    ic = lerp_rgb(ic, pal["strata_hi"], band_m * 0.42)
                hi_row[ix] = peak + micro_bump * 0.50
                ci_row[ix] = ic

        rows_h_doz.append(hd_row)
        rows_h_clr.append(hc_row)
        rows_h_rgh.append(hr_row)
        rows_h_dif.append(hf_row)
        rows_h_imp.append(hi_row)
        rows_c_doz.append(cd_row)
        rows_c_clr.append(cc_row)
        rows_c_rgh.append(cr_row)
        rows_c_dif.append(cf_row)
        rows_c_imp.append(ci_row)

    return (
        rows_h_doz, rows_h_clr, rows_h_rgh, rows_h_dif, rows_h_imp,
        rows_c_doz, rows_c_clr, rows_c_rgh, rows_c_dif, rows_c_imp,
    )


def _shade_tier_worker(args):
    """Shade one full n x n tier grid (height + albedo -> RGBA)."""
    hgrid, cgrid, n, pal, strength, steps, sun_slope, shadow_min, ambient_boost, diffuse_scale = args
    out = [[(0, 0, 0, 255)] * n for _ in range(n)]
    p = dict(pal)
    p["ambient"] = pal["ambient"] + ambient_boost
    p["diffuse"] = pal["diffuse"] * diffuse_scale
    grid_scale = n / 256.0
    for iy in range(n):
        im1 = (iy - 1) % n
        ip1 = (iy + 1) % n
        h_row = hgrid[iy]
        h_m1 = hgrid[im1]
        h_p1 = hgrid[ip1]
        c_row = cgrid[iy]
        o_row = out[iy]
        for ix in range(n):
            jm1 = (ix - 1) % n
            jp1 = (ix + 1) % n
            dhdu = (h_row[jp1] - h_row[jm1]) * 0.5 * strength * grid_scale
            dhdv = (h_p1[ix] - h_m1[ix]) * 0.5 * strength * grid_scale
            gx = (dhdu - dhdv) * 0.7
            gy = (dhdu + dhdv) * 0.7
            cs = (
                ray_shadow_toroidal(
                    hgrid, ix, iy, n,
                    steps=steps,
                    step_scale=1.6 * grid_scale,
                    sun_slope=sun_slope,
                    shadow_min=shadow_min,
                )
                if steps > 0
                else 1.0
            )
            o_row[ix] = shade_pixel(c_row[ix], -gx, -gy, 1.0, p, cast_shadow=cs)
    return out


def build_layer_textures(
    pal: Dict,
    seed: int,
    is_ug: bool,
    geology: str = "iani_chaos",
    pool: mp.pool.Pool | None = None,
) -> Tuple[
    List[List[Tuple[int, int, int, int]]],
    List[List[Tuple[int, int, int, int]]],
    List[List[Tuple[int, int, int, int]]],
    List[List[Tuple[int, int, int, int]]],
    List[List[Tuple[int, int, int, int]]],
    List[List[float]],
]:
    """Generate 1024x1024 strictly toroidal RGBA textures (256x256 per tile — true 2x HD pixel resolution) for all 5 tiers."""
    n = 512 * SCALE
    domain = 4.0

    pts_rough_lg = periodic_worley_table(8, seed + 301)
    pts_rough_sm = periodic_worley_table(16, seed + 353)
    pts_diff_lg = pts_rough_lg
    pts_diff_sm = pts_rough_sm
    pts_imp = pts_rough_lg

    craters = make_crater_list(seed + 77, pal["craters"], domain, 0.14, 0.34, 0.18, 0.42) if pal["craters"] > 0 else []
    craters_dense_sm = make_crater_list(seed + 601, 28, domain, 0.09, 0.24, 0.16, 0.36) if (not is_ug and geology in ("ganymede_sulci", "mercury_craters")) else []
    craters_dense_md = make_crater_list(seed + 641, 18, domain, 0.22, 0.46, 0.26, 0.56) if (not is_ug and geology in ("ganymede_sulci", "mercury_craters")) else []
    craters_tiny = make_crater_list(seed + 683, 28, domain, 0.06, 0.14, 0.12, 0.28) if (not is_ug and geology == "ganymede_sulci") else []

    n_chunks = 16 if pool is not None else 1
    chunk_h = (n + n_chunks - 1) // n_chunks
    tasks = []
    for c in range(n_chunks):
        y0 = c * chunk_h
        y1 = min(n, y0 + chunk_h)
        if y0 >= y1:
            continue
        tasks.append((
            y0, y1, n, domain, pal, seed, is_ug, geology,
            pts_rough_lg, pts_rough_sm, pts_diff_lg, pts_diff_sm, pts_imp,
            craters, craters_dense_sm, craters_dense_md, craters_tiny,
        ))

    chunks = pool.map(_compute_row_chunk, tasks) if pool is not None else [_compute_row_chunk(tasks[0])]

    h_doz, h_clr, h_rgh, h_dif, h_imp = [], [], [], [], []
    c_doz, c_clr, c_rgh, c_dif, c_imp = [], [], [], [], []
    for ch in chunks:
        h_doz.extend(ch[0])
        h_clr.extend(ch[1])
        h_rgh.extend(ch[2])
        h_dif.extend(ch[3])
        h_imp.extend(ch[4])
        c_doz.extend(ch[5])
        c_clr.extend(ch[6])
        c_rgh.extend(ch[7])
        c_dif.extend(ch[8])
        c_imp.extend(ch[9])

    shade_jobs = [
        (h_doz, c_doz, n, pal, 4.6 if is_ug else 6.4, 4, 0.048, 0.54, 0.04, 0.94),
        (h_clr, c_clr, n, pal, 4.2 if is_ug else 7.2, 6, 0.044 if not is_ug else 0.055, 0.38 if is_ug else 0.36, 0.0, 1.0),
        (h_rgh, c_rgh, n, pal, 7.0 if is_ug else 9.4, 8, 0.042 if not is_ug else 0.048, 0.38 if is_ug else 0.46, 0.0, 1.0),
        (h_dif, c_dif, n, pal, 10.5 if is_ug else 16.5, 12, 0.030 if not is_ug else 0.042, 0.24 if is_ug else 0.24, 0.0, 1.0),
        (h_imp, c_imp, n, pal, 12.5 if is_ug else 20.5, 14, 0.028 if not is_ug else 0.040, 0.20 if is_ug else 0.16, 0.0, 1.0),
    ]
    shaded = pool.map(_shade_tier_worker, shade_jobs) if pool is not None else [_shade_tier_worker(j) for j in shade_jobs]
    rgba_doz, rgba_clr, rgba_rgh, rgba_dif, rgba_imp = shaded

    return rgba_doz, rgba_clr, rgba_rgh, rgba_dif, rgba_imp, h_imp


def generate_planet(planet_name: str, pool: mp.pool.Pool | None = None, quantize_colors: int = 256) -> str:
    cfg = PLANETS[planet_name]
    dmask = extract_diamond_mask()
    sheet = Image.new("RGBA", (COLS * CELL_W, ROWS * CELL_H), (0, 0, 0, 0))
    # Compact 2048x512 (8x4 of 256x128) Difficult->Impassable blend sheet (surface rows 0..1, UG rows 2..3)
    blend_diff_sheet = Image.new("RGBA", (8 * CELL_W, 4 * CELL_H), (0, 0, 0, 0))

    for depth_idx, layer_name in enumerate(("surface", "underground")):
        pal = cfg[layer_name]
        base_seed = cfg["seed"] + depth_idx * 1000
        row_base = depth_idx * 5
        blend_base = 10 + depth_idx * 3
        is_ug = depth_idx == 1

        rgba_doz, rgba_clr, rgba_rgh, rgba_dif, rgba_imp, h_imp = build_layer_textures(
            pal, base_seed, is_ug, cfg.get("geology", "iani_chaos"), pool=pool
        )

        # Rows 0..4 (or 5..9): full 4x4 toroidal base landscapes (zero repetition, zero seam creases!)
        grid_n = len(rgba_doz)
        slice_toroidal_row(sheet, row_base + 0, rgba_doz, grid_n, dmask)
        slice_toroidal_row(sheet, row_base + 1, rgba_clr, grid_n, dmask)
        slice_toroidal_row(sheet, row_base + 2, rgba_rgh, grid_n, dmask)
        slice_toroidal_row(sheet, row_base + 3, rgba_dif, grid_n, dmask)
        # Impassable: max_lift=0.0 eliminates per-tile diamond edge drops; steep relief shading reads cleanly
        slice_toroidal_row(sheet, row_base + 4, rgba_imp, grid_n, dmask, hgrid=None, max_lift=0.0)

        # Rows 10..12 (or 13..15): smooth 1-tile-periodic, color-matched organic edge-blend aprons
        apron_n = 256
        apron_clr = build_apron_texture("clear", rgba_clr, pal, base_seed + 701, is_ug, apron_n=apron_n)
        apron_rgh = build_apron_texture("rough", rgba_rgh, pal, base_seed + 809, is_ug, apron_n=apron_n)
        apron_doz = build_apron_texture("dozed", rgba_doz, pal, base_seed + 907, is_ug, apron_n=apron_n)
        apron_dif = build_apron_texture("difficult", rgba_dif, pal, base_seed + 1117, is_ug, apron_n=apron_n)
        build_blend_row(sheet, blend_base + 0, apron_clr, apron_n, dmask, base_seed + 701, fade=0.62, max_alpha=245)
        build_blend_row(sheet, blend_base + 1, apron_rgh, apron_n, dmask, base_seed + 809, fade=0.60, max_alpha=240)
        build_blend_row(sheet, blend_base + 2, apron_doz, apron_n, dmask, base_seed + 907, fade=0.58, max_alpha=235)

        # Pack Difficult->Impassable 16-bitmask into 8x2 cells (col = mask & 7, row = depth*2 + (mask >> 3))
        bd_px = blend_diff_sheet.load()
        bd_row_base = depth_idx * 2
        for mask in range(16):
            if mask == 0:
                continue
            bc = mask & 7
            br = bd_row_base + (mask >> 3)
            xo = bc * CELL_W
            yo = br * CELL_H
            for py in range(CELL_H):
                for px in range(CELL_W):
                    if not dmask[py][px]:
                        continue
                    u, v = screen_to_uv(px, py)
                    cu = clamp(u)
                    cv = clamp(v)
                    warp = periodic_fbm(cu, cv, base_period=3, octaves=3, seed=base_seed + 1117, domain_scale=1.0)
                    grit = periodic_fbm(cu, cv, base_period=18, octaves=2, seed=base_seed + 1427, domain_scale=1.0)
                    af = edge_blend_alpha(cu, cv, mask, fade=0.64, warp=warp, grit=grit)
                    alpha = int(clamp(af * 240, 0.0, 255.0))
                    if alpha <= 0:
                        continue
                    sx = int(cu * apron_n) % apron_n
                    sy = int(cv * apron_n) % apron_n
                    r, g, b, _ = apron_dif[sy][sx]
                    bd_px[xo + px, yo + py] = (r, g, b, alpha)
            apply_rgb_edge_bleed(blend_diff_sheet, bc, br, radius=2)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out_lo = OUT_DIR / f"{planet_name}.png"
    out_hi = OUT_DIR / f"{planet_name}_hi.png"
    out_bd = OUT_DIR / f"{planet_name}_blend_diff.png"
    # Quantize the FULL 4096x2048 atlas ONCE so cols 7 and 8 share an identical palette across the split!
    if quantize_colors > 0:
        full_out = sheet.quantize(
            colors=quantize_colors,
            method=Image.Quantize.FASTOCTREE,
            dither=Image.Dither.NONE,
        )
        bd_out = blend_diff_sheet.quantize(
            colors=quantize_colors,
            method=Image.Quantize.FASTOCTREE,
            dither=Image.Dither.NONE,
        )
    else:
        full_out = sheet
        bd_out = blend_diff_sheet

    # Firefox fingerprinting protection caps WebGL textures at 2048x2048 — split into two 2048x2048 halves
    half_w = (COLS // 2) * CELL_W
    lo_im = full_out.crop((0, 0, half_w, ROWS * CELL_H))
    hi_im = full_out.crop((half_w, 0, COLS * CELL_W, ROWS * CELL_H))
    lo_im.save(out_lo, "PNG", optimize=True)
    hi_im.save(out_hi, "PNG", optimize=True)
    bd_out.save(out_bd, "PNG", optimize=True)
    lo_kb = out_lo.stat().st_size // 1024
    hi_kb = out_hi.stat().st_size // 1024
    bd_kb = out_bd.stat().st_size // 1024
    return (
        f"{planet_name}: {out_lo.name} ({lo_im.size[0]}x{lo_im.size[1]}, {lo_kb} KiB) + "
        f"{out_hi.name} ({hi_im.size[0]}x{hi_im.size[1]}, {hi_kb} KiB) + "
        f"{out_bd.name} ({bd_out.size[0]}x{bd_out.size[1]}, {bd_kb} KiB), "
        f"total={lo_kb + hi_kb + bd_kb} KiB, colors={quantize_colors}"
    )


def load_real_map_crop(map_a_path: Path, x0: int, y0: int, size: int = 14) -> List[List[int]]:
    """Extract an actual terrain-type grid (1=Clear, 2=Rough, 3=Diff, 4=Imp) from an OPHD heightmap."""
    im = Image.open(map_a_path).convert("RGB")
    px = im.load()
    grid = []
    for y in range(size):
        row = []
        for x in range(size):
            g = px[x0 + x, y0 + y][0]
            if g < 75:
                row.append(1)
            elif g < 125:
                row.append(2)
            elif g < 175:
                row.append(3)
            else:
                row.append(4)
        grid.append(row)
    # Stamp a small 3x3 Dozed colony pad to inspect Dozed contrast on each planet
    for dy in range(5, 8):
        for dx in range(5, 8):
            grid[dy][dx] = 0
    return grid


def load_stitched_sheet(sheet_path: Path) -> Image.Image:
    lo = Image.open(sheet_path).convert("RGBA")
    hi_path = sheet_path.with_name(sheet_path.stem + "_hi.png")
    if hi_path.is_file():
        hi = Image.open(hi_path).convert("RGBA")
        full = Image.new("RGBA", (lo.width + hi.width, lo.height), (0, 0, 0, 0))
        full.paste(lo, (0, 0))
        full.paste(hi, (lo.width, 0))
        return full
    return lo


def render_preview_map(
    sheet_path: Path,
    is_ug: bool,
    title: str,
    show_hover: bool = True,
    custom_grid: List[List[int]] | None = None,
) -> Image.Image:
    """Composite a 14x14 map using exact one-sided DetailMap.cpp rules & exact 2x stepping."""
    sheet = load_stitched_sheet(sheet_path)
    bd_path = sheet_path.with_name(sheet_path.stem + "_blend_diff.png")
    bd_sheet = Image.open(bd_path).convert("RGBA") if bd_path.is_file() else None
    row_base = 5 if is_ug else 0
    blend_base = 13 if is_ug else 10

    grid = custom_grid if custom_grid is not None else [
        [1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 4, 3, 1, 1],
        [1, 1, 2, 2, 2, 2, 2, 3, 4, 4, 4, 3, 2, 1],
        [1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 2, 2, 1, 1],
        [1, 0, 0, 0, 1, 2, 2, 2, 2, 2, 1, 1, 1, 1],
        [1, 0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 1],
        [1, 0, 0, 0, 0, 1, 1, 2, 2, 2, 3, 2, 1, 1],
        [1, 1, 0, 0, 1, 1, 1, 1, 2, 3, 3, 2, 1, 1],
        [2, 1, 1, 1, 1, 2, 2, 1, 1, 2, 2, 1, 1, 1],
        [3, 2, 1, 1, 2, 3, 2, 1, 1, 1, 1, 1, 2, 2],
        [4, 3, 2, 1, 2, 3, 3, 2, 1, 1, 2, 2, 2, 2],
        [4, 4, 3, 1, 1, 2, 2, 1, 1, 2, 2, 3, 2, 1],
        [3, 3, 2, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
    ]
    n = len(grid)
    w = n * TILE_W + 40
    h = n * TILE_H + 80
    canvas = Image.new("RGBA", (w, h), (10, 12, 16, 255))
    ox = w // 2 - CELL_W // 2
    oy = 36

    def calc_mask(x: int, y: int, pred) -> int:
        m = 0
        if x + 1 < n and pred(grid[y][x + 1]):
            m |= 1
        if x - 1 >= 0 and pred(grid[y][x - 1]):
            m |= 2
        if y + 1 < n and pred(grid[y + 1][x]):
            m |= 4
        if y - 1 >= 0 and pred(grid[y - 1][x]):
            m |= 8
        return m

    for y in range(n):
        for x in range(n):
            t = grid[y][x]
            # Exact non-truncated 2x stepping (matches DetailMap.cpp tilePositionScaled)
            px = ox + (x - y) * (TILE_W // 2)
            py = oy + (x + y) * (TILE_H // 2)

            # Base: tile's own 4x4 toroidal landscape
            c_col = ((y & 3) * 4) + (x & 3)
            c_row = row_base + t
            canvas.alpha_composite(sheet.crop((c_col * CELL_W, c_row * CELL_H, (c_col + 1) * CELL_W, (c_row + 1) * CELL_H)), (px, py))

            # One-sided priority edge-blend overlays matching DetailMap.cpp
            if t == 4 and bd_sheet is not None:
                m = calc_mask(x, y, lambda v: v == 3)
                if m:
                    bc = m & 7
                    br = (2 if is_ug else 0) + (m >> 3)
                    canvas.alpha_composite(bd_sheet.crop((bc * CELL_W, br * CELL_H, (bc + 1) * CELL_W, (br + 1) * CELL_H)), (px, py))
            if t >= 2:
                m = calc_mask(x, y, lambda v: v == 1)
                if m:
                    r = blend_base + 0
                    canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))
            if t >= 3:
                m = calc_mask(x, y, lambda v: v == 2)
                if m:
                    r = blend_base + 1
                    canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))
            if t >= 1:
                m = calc_mask(x, y, lambda v: v == 0)
                if m:
                    r = blend_base + 2
                    canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))

    draw = ImageDraw.Draw(canvas, "RGBA")
    if show_hover:
        hx, hy = 6, 4
        top_x = ox + (hx - hy) * (TILE_W // 2) + CELL_W // 2
        top_y = oy + (hx + hy) * TILE_H // 2 + (CELL_H - TILE_H)
        t_pt = (top_x, top_y)
        r_pt = (top_x + TILE_W // 2, top_y + TILE_H // 2)
        b_pt = (top_x, top_y + TILE_H)
        l_pt = (top_x - TILE_W // 2, top_y + TILE_H // 2)
        draw.line([(t_pt[0], t_pt[1] - 1), (r_pt[0] + 1, r_pt[1]), (b_pt[0], b_pt[1] + 1), (l_pt[0] - 1, l_pt[1]), (t_pt[0], t_pt[1] - 1)], fill=(12, 18, 26, 80), width=1)
        draw.line([t_pt, r_pt, b_pt, l_pt, t_pt], fill=(210, 238, 255, 170), width=1)
        tick = (210, 238, 255, 65)
        draw.line([t_pt, (t_pt[0] + 14, t_pt[1] - 6)], fill=tick, width=1)
        draw.line([t_pt, (t_pt[0] - 14, t_pt[1] - 6)], fill=tick, width=1)
        draw.line([r_pt, (r_pt[0] + 14, r_pt[1] - 6)], fill=tick, width=1)
        draw.line([r_pt, (r_pt[0] + 14, r_pt[1] + 6)], fill=tick, width=1)
        draw.line([b_pt, (b_pt[0] + 14, b_pt[1] + 6)], fill=tick, width=1)
        draw.line([b_pt, (b_pt[0] - 14, b_pt[1] + 6)], fill=tick, width=1)
        draw.line([l_pt, (l_pt[0] - 14, l_pt[1] + 6)], fill=tick, width=1)
        draw.line([l_pt, (l_pt[0] - 14, l_pt[1] - 6)], fill=tick, width=1)

    draw.text((16, 10), title, fill=(230, 240, 255, 255))
    return canvas


def build_preview_grid(preview_path: Path) -> None:
    gany_grid = load_real_map_crop(REPO_ROOT / "data" / "maps" / "ganymede_01_a.png", 122, 30, 14)
    merc_grid = load_real_map_crop(REPO_ROOT / "data" / "maps" / "merc_01_a.png", 60, 76, 14)
    panels = [
        render_preview_map(OUT_DIR / "mars.png", False, "Mars - Surface (v65 Iani Chaos unchanged)"),
        render_preview_map(OUT_DIR / "ganymede.png", False, "Ganymede - Real Map Crop (Uruk Sulcus / Galileo Regio)", custom_grid=gany_grid),
        render_preview_map(OUT_DIR / "mercury.png", False, "Mercury - Real Map Crop (MESSENGER Ray Crater)", custom_grid=merc_grid),
        render_preview_map(OUT_DIR / "ganymede.png", True, "Ganymede - Underground"),
    ]
    pw, ph = panels[0].size
    scale = 0.60
    sw, sh = int(pw * scale), int(ph * scale)
    grid_img = Image.new("RGBA", (sw * 2, sh * 2), (8, 10, 14, 255))
    for i, panel in enumerate(panels):
        thumb = panel.resize((sw, sh), Image.Resampling.LANCZOS)
        grid_img.alpha_composite(thumb, ((i % 2) * sw, (i // 2) * sh))
    preview_path.parent.mkdir(parents=True, exist_ok=True)
    grid_img.save(preview_path, "PNG", optimize=True)

    gany_path = preview_path.with_name("v66_ganymede_close.png")
    panels[1].save(gany_path, "PNG", optimize=True)
    merc_path = preview_path.with_name("v66_mercury_close.png")
    panels[2].save(merc_path, "PNG", optimize=True)

    print(f"Preview saved: {preview_path} ({grid_img.size[0]}x{grid_img.size[1]})")
    print(f"Ganymede close-up saved: {gany_path} ({panels[1].size[0]}x{panels[1].size[1]})")
    print(f"Mercury close-up saved: {merc_path} ({panels[2].size[0]}x{panels[2].size[1]})")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build 4096x2048 (256x128 HD) Iani Chaos seamless terrain tilesets.")
    parser.add_argument(
        "--planets",
        nargs="+",
        choices=["mars", "mercury", "ganymede"],
        default=["mars", "mercury", "ganymede"],
        help="Planets to generate (default: all three).",
    )
    parser.add_argument(
        "--colors",
        type=int,
        default=256,
        help="FASTOCTREE palette colors (0 disables quantization; default 256).",
    )
    parser.add_argument(
        "--preview",
        type=Path,
        default=None,
        help="Optional output path for rendered map previews.",
    )
    args = parser.parse_args()

    workers = min(16, os.cpu_count() or 8)
    with mp.Pool(processes=workers) as pool:
        for name in args.planets:
            print(generate_planet(name, pool=pool, quantize_colors=args.colors), flush=True)

    if args.preview is not None:
        build_preview_grid(args.preview)


if __name__ == "__main__":
    main()
