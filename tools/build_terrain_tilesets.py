#!/usr/bin/env python3
"""Generate Factorio-style layered seamless procedural terrain tilesets for OutpostHD (v63).

Outputs seamless 2048x640 RGBA PNG sheets (16 cols x 10 rows of 128x64 isometric tiles):
  Rows 0..4: Surface     (0=Dozed, 1=Clear, 2=Rough, 3=Difficult, 4=Impassable)
  Rows 5..9: Underground (5=Dozed, 6=Clear, 7=Rough, 8=Difficult, 9=Impassable)

Layered Terrain Stack (drawn back-to-front per tile in DetailMap.cpp):
  - Layer 1 (always): Clear (rows 1 / 6) -> 4x4 toroidal opaque continuous planet ground.
  - Layer 2a (Dozed): row 0 / 5 -> 16-bitmask (neighbor == Dozed) alpha-feathered compacted regolith.
  - Layer 2b (>= Rough): row 2 / 7 -> 16-bitmask (neighbor >= Rough) alpha-feathered rocky foothills.
  - Layer 2c (>= Difficult): row 3 / 8 -> 16-bitmask (neighbor >= Difficult) alpha-feathered canyon ridges.
  - Layer 2d (== Impassable): row 4 / 9 -> 16-bitmask (neighbor == Impassable) alpha-feathered towering peaks.

Fixes over v62:
  - 4px RGB edge-bleed ((r, g, b, 0)) outside every diamond eliminates WebGL/OpenGL GL_LINEAR dark halos.
  - Mask-aware ray-marched cast shadows wrap ONLY across connected edges (zero wrap-around shadows).
  - Seam-safe interior vertical lift keeps tile borders flush while ridges/peaks soar inside each tile.

Pure Python + Pillow (no numpy required). Writes to assets/tsets/*.png so
the data/ submodule remains completely untouched.
"""

from __future__ import annotations

import argparse
import math
import multiprocessing as mp
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image, ImageDraw

REPO_ROOT = Path(__file__).resolve().parent.parent
REF_MARS = REPO_ROOT / "data" / "tsets" / "mars.png"
OUT_DIR = REPO_ROOT / "assets" / "tsets"

CELL_W = 128
CELL_H = 64
TILE_W = 128
TILE_H = 55
COLS = 16
ROWS = 10

# Normalized top-right sun vector matching original OPHD lighting
_LX, _LY, _LZ = 0.72, -0.36, 0.59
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


def periodic_fbm(u: float, v: float, base_period: int, octaves: int, seed: int, domain_scale: float = 1.0) -> float:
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


def periodic_ridged_fbm(u: float, v: float, base_period: int, octaves: int, seed: int, domain_scale: float = 1.0) -> float:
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
                rim = math.sin(t * math.pi * 0.5) * depth * 0.48
                h += rim
                rim_out = max(rim_out, math.sin(t * math.pi * 0.5))
            else:
                t = (d - 1.02) / 0.36
                e = ((1.0 - t) ** 2) * depth * 0.48
                h += e
                rim_out = max(rim_out, (1.0 - t) ** 2 * 0.72)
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
    """Exact full-coverage isometric diamond mask matching OPHD's 128x55 projection."""
    mask = [[False] * CELL_W for _ in range(CELL_H)]
    for y in range(9, CELL_H):
        dy = abs(y - 36.0) / 27.5
        for x in range(CELL_W):
            dx = abs(x - 63.5) / 64.0
            if dx + dy <= 1.032:
                mask[y][x] = True
    return mask


def screen_to_uv(px: int, py: int) -> Tuple[float, float]:
    a = (px - 63.5) / 64.0
    b = (py - 36.0) / 27.5
    u = 0.5 + 0.5 * (a + b)
    v = 0.5 + 0.5 * (b - a)
    return u, v


def apply_rgb_edge_bleed(sheet: Image.Image, col_idx: int, row_idx: int, radius: int = 4) -> None:
    """Propagate RGB from opaque/alpha>0 edge pixels into transparent neighbors with alpha=0.

    Eliminates dark halos caused by OpenGL/WebGL GL_LINEAR sampling (0, 0, 0, 0) outside diamonds.
    """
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
        "surface": {
            "dozed_dark": (84.0, 58.0, 42.0),
            "dozed_light": (146.0, 114.0, 86.0),
            "clear_dark": (68.0, 46.0, 30.0),
            "clear_mid": (118.0, 86.0, 58.0),
            "clear_light": (162.0, 130.0, 84.0),
            "rock_dark": (66.0, 42.0, 26.0),
            "rock_mid": (128.0, 96.0, 62.0),
            "rock_light": (176.0, 152.0, 98.0),
            "strata_hi": (192.0, 174.0, 122.0),
            "shadow_tint": (0.85, 0.72, 0.62),
            "craters": 5,
            "grooves": 0.0,
            "dunes": 1.0,
            "ambient": 0.28,
            "diffuse": 0.96,
            "shadow_min": 0.22,
        },
        "underground": {
            "dozed_dark": (36.0, 22.0, 16.0),
            "dozed_light": (88.0, 58.0, 42.0),
            "clear_dark": (48.0, 30.0, 20.0),
            "clear_mid": (74.0, 48.0, 34.0),
            "clear_light": (98.0, 66.0, 46.0),
            "rock_dark": (44.0, 26.0, 18.0),
            "rock_mid": (86.0, 56.0, 38.0),
            "rock_light": (122.0, 84.0, 58.0),
            "strata_hi": (136.0, 96.0, 68.0),
            "shadow_tint": (0.82, 0.70, 0.64),
            "craters": 0,
            "grooves": 0.20,
            "dunes": 0.0,
            "ambient": 0.28,
            "diffuse": 0.94,
            "shadow_min": 0.22,
        },
    },
    "mercury": {
        "seed": 202,
        "surface": {
            "dozed_dark": (84.0, 94.0, 104.0),
            "dozed_light": (128.0, 138.0, 150.0),
            "clear_dark": (50.0, 58.0, 66.0),
            "clear_mid": (86.0, 96.0, 106.0),
            "clear_light": (132.0, 142.0, 154.0),
            "rock_dark": (42.0, 48.0, 56.0),
            "rock_mid": (92.0, 102.0, 114.0),
            "rock_light": (148.0, 158.0, 170.0),
            "strata_hi": (166.0, 176.0, 188.0),
            "shadow_tint": (0.76, 0.80, 0.88),
            "craters": 24,
            "grooves": 0.0,
            "dunes": 0.0,
            "ambient": 0.24,
            "diffuse": 1.04,
            "shadow_min": 0.18,
        },
        "underground": {
            "dozed_dark": (34.0, 40.0, 48.0),
            "dozed_light": (82.0, 92.0, 104.0),
            "clear_dark": (44.0, 52.0, 60.0),
            "clear_mid": (68.0, 78.0, 88.0),
            "clear_light": (92.0, 102.0, 114.0),
            "rock_dark": (38.0, 44.0, 52.0),
            "rock_mid": (78.0, 88.0, 100.0),
            "rock_light": (118.0, 128.0, 140.0),
            "strata_hi": (134.0, 144.0, 156.0),
            "shadow_tint": (0.78, 0.82, 0.90),
            "craters": 0,
            "grooves": 0.15,
            "dunes": 0.0,
            "ambient": 0.26,
            "diffuse": 0.96,
            "shadow_min": 0.20,
        },
    },
    "ganymede": {
        "seed": 303,
        "surface": {
            "dozed_dark": (78.0, 90.0, 86.0),
            "dozed_light": (122.0, 140.0, 134.0),
            "clear_dark": (48.0, 56.0, 54.0),
            "clear_mid": (82.0, 96.0, 92.0),
            "clear_light": (128.0, 148.0, 142.0),
            "rock_dark": (40.0, 48.0, 46.0),
            "rock_mid": (86.0, 100.0, 96.0),
            "rock_light": (146.0, 170.0, 162.0),
            "strata_hi": (168.0, 192.0, 184.0),
            "shadow_tint": (0.74, 0.84, 0.84),
            "craters": 12,
            "grooves": 1.0,
            "dunes": 0.0,
            "ambient": 0.26,
            "diffuse": 1.00,
            "shadow_min": 0.20,
        },
        "underground": {
            "dozed_dark": (34.0, 40.0, 38.0),
            "dozed_light": (80.0, 92.0, 88.0),
            "clear_dark": (44.0, 52.0, 50.0),
            "clear_mid": (66.0, 76.0, 74.0),
            "clear_light": (90.0, 104.0, 100.0),
            "rock_dark": (36.0, 44.0, 42.0),
            "rock_mid": (76.0, 90.0, 86.0),
            "rock_light": (116.0, 134.0, 128.0),
            "strata_hi": (132.0, 152.0, 146.0),
            "shadow_tint": (0.76, 0.84, 0.84),
            "craters": 0,
            "grooves": 0.35,
            "dunes": 0.0,
            "ambient": 0.26,
            "diffuse": 0.96,
            "shadow_min": 0.20,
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
    r = int(clamp(rgb[0] * lum * (1.0 - sh * (1.0 - st[0])) + 14.0 * ndotl * cast_shadow, 0.0, 255.0))
    g = int(clamp(rgb[1] * lum * (1.0 - sh * (1.0 - st[1])) + 10.0 * ndotl * cast_shadow, 0.0, 255.0))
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
    occ = clamp(max_occ * 6.5, 0.0, 1.0)
    return 1.0 - occ * (1.0 - shadow_min)


def ray_shadow_masked(
    hgrid: List[List[float]],
    ix: int,
    iy: int,
    n: int,
    mask: int,
    steps: int,
    step_scale: float,
    sun_slope: float,
    shadow_min: float,
) -> float:
    """Wrap ray samples ONLY across connected edges (bit set); stop at unconnected edges."""
    h0 = hgrid[iy][ix]
    max_occ = 0.0
    for s in range(1, steps + 1):
        dist = s * step_scale
        sx = ix + SUN_DU * dist
        sy = iy + SUN_DV * dist
        # Check X (u) boundaries
        if sx >= n:
            if not (mask & 1):
                break
            sx -= n
        elif sx < 0:
            if not (mask & 2):
                break
            sx += n
        # Check Y (v) boundaries
        if sy >= n:
            if not (mask & 4):
                break
            sy -= n
        elif sy < 0:
            if not (mask & 8):
                break
            sy += n
        isx = max(0, min(n - 1, int(sx)))
        isy = max(0, min(n - 1, int(sy)))
        diff = hgrid[isy][isx] - (h0 + s * sun_slope)
        if diff > max_occ:
            max_occ = diff
    occ = clamp(max_occ * 6.5, 0.0, 1.0)
    return 1.0 - occ * (1.0 - shadow_min)


def connectivity_envelope(u: float, v: float, mask: int, edge_fade: float, perturb: float) -> float:
    """Keep connected edges seamless (=1.0), taper unconnected edges with organic rounded corners."""
    conn_dist = 1.0
    if mask & 1:
        conn_dist = min(conn_dist, 1.0 - u)
    if mask & 2:
        conn_dist = min(conn_dist, u)
    if mask & 4:
        conn_dist = min(conn_dist, 1.0 - v)
    if mask & 8:
        conn_dist = min(conn_dist, v)
    p_weight = smoothstep(0.0, 0.24, conn_dist) if mask != 0 else 1.0
    p = (perturb - 0.5) * 0.28 * p_weight

    d_pos_u = (1.0 - u) if not (mask & 1) else 1.0
    d_neg_u = u if not (mask & 2) else 1.0
    d_pos_v = (1.0 - v) if not (mask & 4) else 1.0
    d_neg_v = v if not (mask & 8) else 1.0

    du = min(d_pos_u, d_neg_u)
    dv = min(d_pos_v, d_neg_v)
    if du < edge_fade and dv < edge_fade:
        qx = (edge_fade - du) / edge_fade
        qy = (edge_fade - dv) / edge_fade
        dist = edge_fade * (1.0 - math.sqrt(qx * qx + qy * qy))
    else:
        dist = min(du, dv)
    return smoothstep(0.0, edge_fade, dist + p)


def build_clear_toroidal_row(
    sheet: Image.Image,
    row_idx: int,
    pal: Dict,
    seed: int,
    dmask: List[List[bool]],
    craters: List[Tuple[float, float, float, float]],
    is_underground: bool,
) -> None:
    """Build 256x256 strictly toroidal continuous Clear planet ground (Layer 1)."""
    n = 256
    domain = 4.0
    h_clear = [[0.0] * n for _ in range(n)]
    c_clear = [[(0.0, 0.0, 0.0)] * n for _ in range(n)]

    for iy in range(n):
        v = (iy / n) * domain
        for ix in range(n):
            u = (ix / n) * domain
            macro = periodic_fbm(u, v, base_period=4, octaves=3, seed=seed + 11, domain_scale=domain)
            mid = periodic_fbm(u, v, base_period=12, octaves=3, seed=seed + 37, domain_scale=domain)
            ridged = periodic_ridged_fbm(u, v, base_period=8, octaves=3, seed=seed + 59, domain_scale=domain)
            grit = periodic_value_noise((u / domain) * 64.0, (v / domain) * 64.0, 64, 64, seed + 83)
            micro = periodic_value_noise((u / domain) * 128.0, (v / domain) * 128.0, 128, 128, seed + 107)

            h = macro * 0.34 + mid * 0.30 + ridged * 0.20 + grit * 0.10 + micro * 0.06
            if pal["dunes"] > 0.0:
                warp = periodic_fbm(u, v, base_period=4, octaves=2, seed=seed + 19, domain_scale=domain)
                phase = ((u * 2.0 + v * 1.2) / domain) * 2.0 * math.pi * 4.0
                dune = 0.5 + 0.5 * math.sin(phase + warp * 2.8)
                h += (dune ** 1.25 - 0.5) * 0.22 * pal["dunes"]
            groove_val = 0.0
            if pal["grooves"] > 0.0:
                gwarp = periodic_fbm(u, v, base_period=4, octaves=3, seed=seed + 53, domain_scale=domain)
                phase = ((u * 1.0 - v * 1.0) / domain) * 2.0 * math.pi * 2.0
                groove_val = 0.5 + 0.5 * math.sin(phase + gwarp * 3.2)
                h += (groove_val - 0.5) * 0.12 * pal["grooves"]
            crater_rim = 0.0
            if craters:
                ch, crater_rim = periodic_craters(u, v, domain, craters)
                h += ch * 0.85

            t_col = clamp(macro * 0.40 + mid * 0.35 + grit * 0.25)
            col = lerp_rgb(pal["clear_dark"], pal["clear_mid"], smoothstep(0.18, 0.58, t_col))
            col = lerp_rgb(col, pal["clear_light"], smoothstep(0.52, 0.88, ridged * 0.55 + t_col * 0.45))
            if crater_rim > 0.0:
                col = lerp_rgb(col, pal["clear_light"], crater_rim * 0.42)
            if pal["grooves"] > 0.0:
                col = lerp_rgb(col, pal["strata_hi"], (groove_val - 0.5) * 0.12 * pal["grooves"])
            col = lerp_rgb(col, pal["clear_light"], smoothstep(0.76, 0.96, micro) * 0.22)
            col = lerp_rgb(col, pal["clear_dark"], smoothstep(0.76, 0.96, 1.0 - micro) * 0.18)

            h_clear[iy][ix] = h
            c_clear[iy][ix] = col

    rgba_clear = [[(0, 0, 0, 255)] * n for _ in range(n)]
    clear_strength = 4.2 if is_underground else 7.8
    for iy in range(n):
        im1 = (iy - 1) % n
        ip1 = (iy + 1) % n
        for ix in range(n):
            jm1 = (ix - 1) % n
            jp1 = (ix + 1) % n
            dhdu = (h_clear[iy][jp1] - h_clear[iy][jm1]) * 0.5 * clear_strength
            dhdv = (h_clear[ip1][ix] - h_clear[im1][ix]) * 0.5 * clear_strength
            gx = (dhdu - dhdv) * 0.7
            gy = (dhdu + dhdv) * 0.7
            cs = ray_shadow_toroidal(
                h_clear, ix, iy, n,
                steps=6, step_scale=1.6, sun_slope=0.042 if not is_underground else 0.055,
                shadow_min=0.38 if is_underground else 0.32,
            )
            rgba_clear[iy][ix] = shade_pixel(c_clear[iy][ix], -gx, -gy, 1.0, pal, cast_shadow=cs)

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
                    px_out[x_off + px, y_off + py] = rgba_clear[sy][sx]
            apply_rgb_edge_bleed(sheet, col_idx, row_idx, radius=4)


def build_dozed_bitmask_row(
    sheet: Image.Image,
    row_idx: int,
    pal: Dict,
    seed: int,
    dmask: List[List[bool]],
    is_underground: bool,
) -> None:
    """Build 16-bitmask alpha-feathered compacted regolith Dozed overlay (Layer 2a)."""
    n = 96
    px_out = sheet.load()
    y_off = row_idx * CELL_H

    mottle_g = [[0.0] * n for _ in range(n)]
    mid_g = [[0.0] * n for _ in range(n)]
    grit_g = [[0.0] * n for _ in range(n)]
    micro_g = [[0.0] * n for _ in range(n)]
    h_g = [[0.0] * n for _ in range(n)]
    c_g = [[(0.0, 0.0, 0.0)] * n for _ in range(n)]

    for iy in range(n):
        v = iy / n
        for ix in range(n):
            u = ix / n
            mottle = periodic_fbm(u, v, base_period=2, octaves=3, seed=seed + 151, domain_scale=1.0)
            mid = periodic_fbm(u, v, base_period=4, octaves=3, seed=seed + 37, domain_scale=1.0)
            grit = periodic_value_noise(u * 16.0, v * 16.0, 16, 16, seed + 83)
            micro = periodic_value_noise(u * 32.0, v * 32.0, 32, 32, seed + 107)
            patch = smoothstep(0.26, 0.74, mottle * 0.65 + mid * 0.35)
            tracks = 0.5 + 0.5 * math.sin(u * 2.0 * math.pi * 4.0 + (mottle - 0.5) * 0.8)

            h = (patch - 0.5) * 0.05 + (grit - 0.5) * 0.10 + (micro - 0.5) * 0.06 + (tracks - 0.5) * 0.020
            dcol = lerp_rgb(pal["dozed_dark"], pal["dozed_light"], patch * (0.48 if is_underground else 0.54))
            dcol = lerp_rgb(dcol, pal["dozed_light"], smoothstep(0.66, 0.92, grit) * 0.24)
            dcol = lerp_rgb(dcol, pal["dozed_dark"], smoothstep(0.68, 0.92, 1.0 - micro) * 0.22)
            dcol = lerp_rgb(dcol, (dcol[0] * 1.06, dcol[1] * 1.04, dcol[2] * 1.02), tracks * 0.08)

            mottle_g[iy][ix] = mottle
            mid_g[iy][ix] = mid
            grit_g[iy][ix] = grit
            micro_g[iy][ix] = micro
            h_g[iy][ix] = h
            c_g[iy][ix] = dcol

    dozed_pal = dict(pal)
    dozed_pal["ambient"] = pal["ambient"] + 0.16
    dozed_pal["diffuse"] = pal["diffuse"] * 0.78
    strength = 3.2 if is_underground else 4.0

    # Base shaded RGB grid (strictly 1-periodic so connected edges match identically)
    rgb_g = [[(0, 0, 0)] * n for _ in range(n)]
    for iy in range(n):
        im1 = (iy - 1) % n
        ip1 = (iy + 1) % n
        for ix in range(n):
            jm1 = (ix - 1) % n
            jp1 = (ix + 1) % n
            dhdu = (h_g[iy][jp1] - h_g[iy][jm1]) * 0.5 * strength
            dhdv = (h_g[ip1][ix] - h_g[im1][ix]) * 0.5 * strength
            gx = (dhdu - dhdv) * 0.7
            gy = (dhdu + dhdv) * 0.7
            r, g, b, _ = shade_pixel(c_g[iy][ix], -gx, -gy, 1.0, dozed_pal, cast_shadow=1.0)
            rgb_g[iy][ix] = (r, g, b)

    # Interior alpha ~218 lets subtle 4x4 toroidal Layer 1 variation breathe through
    for mask in range(16):
        x_off = mask * CELL_W
        for py in range(CELL_H):
            for px in range(CELL_W):
                if not dmask[py][px]:
                    continue
                u, v = screen_to_uv(px, py)
                cu = clamp(u)
                cv = clamp(v)
                sx = min(n - 1, int(cu * (n - 1)))
                sy = min(n - 1, int(cv * (n - 1)))
                env = connectivity_envelope(cu, cv, mask, edge_fade=0.30, perturb=mid_g[sy][sx])
                # Dusty feathering on unconnected edges -> zero knife-edge brown rectangles!
                alpha = int(clamp(188.0 * smoothstep(0.0, 0.85, env), 0.0, 188.0))
                if alpha > 0:
                    r, g, b = rgb_g[sy][sx]
                    px_out[x_off + px, y_off + py] = (r, g, b, alpha)
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def build_feature_bitmask_row(
    sheet: Image.Image,
    row_idx: int,
    terrain_kind: str,
    pal: Dict,
    seed: int,
    dmask: List[List[bool]],
    is_underground: bool,
) -> None:
    """Build 16-bitmask alpha-feathered Rough/Difficult/Impassable overlays (Layers 2b/2c/2d)."""
    n = 96
    px_out = sheet.load()
    y_off = row_idx * CELL_H

    if is_underground:
        if terrain_kind == "rough":
            max_lift, strength, sun_slope = 2.0, 9.0, 0.045
        elif terrain_kind == "difficult":
            max_lift, strength, sun_slope = 5.0, 11.5, 0.052
        else:
            max_lift, strength, sun_slope = 8.0, 13.0, 0.058
    else:
        if terrain_kind == "rough":
            max_lift, strength, sun_slope = 6.0, 12.0, 0.042
        elif terrain_kind == "difficult":
            max_lift, strength, sun_slope = 16.0, 16.0, 0.048
        else:
            max_lift, strength, sun_slope = 28.0, 19.0, 0.052

    n_low_g = [[0.0] * n for _ in range(n)]
    n_mid_g = [[0.0] * n for _ in range(n)]
    n_ridge_g = [[0.0] * n for _ in range(n)]
    n_grit_g = [[0.0] * n for _ in range(n)]

    for iy in range(n):
        v = iy / n
        for ix in range(n):
            u = ix / n
            n_low_g[iy][ix] = periodic_fbm(u, v, base_period=2, octaves=3, seed=seed + 201, domain_scale=1.0)
            n_mid_g[iy][ix] = periodic_fbm(u, v, base_period=4, octaves=3, seed=seed + 307, domain_scale=1.0)
            n_ridge_g[iy][ix] = periodic_ridged_fbm(u, v, base_period=2, octaves=4, seed=seed + 419, domain_scale=1.0)
            n_grit_g[iy][ix] = periodic_value_noise(u * 24.0, v * 24.0, 24, 24, seed + 521)

    for mask in range(16):
        x_off = mask * CELL_W
        hgrid = [[0.0] * n for _ in range(n)]
        egrid = [[0.0] * n for _ in range(n)]

        for iy in range(n):
            v = iy / (n - 1)
            for ix in range(n):
                u = ix / (n - 1)
                nl = n_low_g[iy][ix]
                nm = n_mid_g[iy][ix]
                nr = n_ridge_g[iy][ix]
                ng = n_grit_g[iy][ix]

                # Only dip toward unconnected edges so connected seams NEVER form V-shaped dark trenches
                d_u_open = min((1.0 - u) if not (mask & 1) else 1.0, u if not (mask & 2) else 1.0)
                d_v_open = min((1.0 - v) if not (mask & 4) else 1.0, v if not (mask & 8) else 1.0)
                interior = smoothstep(0.0, 0.36, min(d_u_open, d_v_open))

                if is_underground:
                    if terrain_kind == "rough":
                        env = connectivity_envelope(u, v, mask, edge_fade=0.36, perturb=nm)
                        h = env * (0.10 + ng * 0.42 + nm * 0.28 + nr * 0.20)
                    elif terrain_kind == "difficult":
                        env = connectivity_envelope(u, v, mask, edge_fade=0.40, perturb=nm)
                        raw = nl * 0.55 + nr * 0.45
                        stepped = math.floor(raw * 4.5) / 4.5 + (raw * 4.5 - math.floor(raw * 4.5)) ** 2.6 / 4.5
                        h = (env ** 1.25) * (0.12 + stepped * 0.78 + ng * 0.14)
                    else:
                        env = connectivity_envelope(u, v, mask, edge_fade=0.42, perturb=nm)
                        folded = 1.0 - abs(math.sin((nl * 2.2 + nm * 1.4) * math.pi))
                        h = (env ** 1.35) * (0.18 + folded * 0.52 + nr * 0.26 + ng * 0.10)
                else:
                    if terrain_kind == "rough":
                        env = connectivity_envelope(u, v, mask, edge_fade=0.40, perturb=nm)
                        boulder = smoothstep(0.36, 0.84, nr * 0.65 + nm * 0.35)
                        edge_h = 0.12 + nl * 0.20 + nr * 0.26 + ng * 0.12
                        crest = interior * boulder * 0.46
                        h = (env ** 1.20) * (edge_h + crest)
                    elif terrain_kind == "difficult":
                        env = connectivity_envelope(u, v, mask, edge_fade=0.44, perturb=nm)
                        edge_h = 0.16 + (nr ** 1.25) * 0.42 + nl * 0.10 + ng * 0.08
                        crest = interior * (nr ** 1.35) * 0.58
                        h = (env ** 1.30) * (edge_h + crest)
                    else:
                        env = connectivity_envelope(u, v, mask, edge_fade=0.46, perturb=nm)
                        edge_h = 0.20 + (nr ** 1.35) * 0.42 + nl * 0.08 + ng * 0.06
                        crest = interior * (0.16 + (nr ** 1.30) * 0.84) * 0.74
                        h = (env ** 1.40) * (edge_h + crest)

                hgrid[iy][ix] = h
                egrid[iy][ix] = env

        # Shade every texel with MASK-AWARE ray-marched cast shadows and alpha feathering
        cgrid = [[(0, 0, 0, 0)] * n for _ in range(n)]
        for iy in range(n):
            im1 = (iy - 1) % n if (mask & 8 or iy > 0) else 0
            ip1 = (iy + 1) % n if (mask & 4 or iy < n - 1) else n - 1
            for ix in range(n):
                jm1 = (ix - 1) % n if (mask & 2 or ix > 0) else 0
                jp1 = (ix + 1) % n if (mask & 1 or ix < n - 1) else n - 1
                h = hgrid[iy][ix]
                env = egrid[iy][ix]
                nr = n_ridge_g[iy][ix]
                ng = n_grit_g[iy][ix]

                # Organic alpha feathering over underlying terrain layers
                if terrain_kind == "rough" and not is_underground:
                    alpha_f = smoothstep(0.06, 0.56, env * (0.72 + 0.55 * nr))
                else:
                    alpha_f = smoothstep(0.05, 0.48, env)
                alpha = int(clamp(alpha_f * 255.0, 0.0, 255.0))
                if alpha == 0:
                    continue

                dhdu = (hgrid[iy][jp1] - hgrid[iy][jm1]) * 0.5 * strength
                dhdv = (hgrid[ip1][ix] - hgrid[im1][ix]) * 0.5 * strength
                gx = (dhdu - dhdv) * 0.7
                gy = (dhdu + dhdv) * 0.7

                cs = ray_shadow_masked(
                    hgrid, ix, iy, n, mask,
                    steps=10, step_scale=1.6, sun_slope=sun_slope,
                    shadow_min=pal["shadow_min"],
                )

                t_hi = clamp(h * 0.95 + nr * 0.22 + ng * 0.08)
                rock_col = lerp_rgb(pal["rock_dark"], pal["rock_mid"], smoothstep(0.08, 0.50, t_hi))
                rock_col = lerp_rgb(rock_col, pal["rock_light"], smoothstep(0.42, 0.92, t_hi))

                if not is_underground and terrain_kind in ("difficult", "impassable"):
                    strata = 0.5 + 0.5 * math.sin(h * 34.0 + nr * 3.0)
                    strata_band = smoothstep(0.76, 0.96, strata) * smoothstep(0.20, 0.65, h)
                    rock_col = lerp_rgb(rock_col, pal["strata_hi"], strata_band * 0.44)

                ao = 1.0 - smoothstep(0.05, 0.50, env) * (0.24 - 0.24 * clamp(h))
                cgrid[iy][ix] = shade_pixel(rock_col, -gx, -gy, 1.0, pal, cast_shadow=cs, ao=ao, alpha=alpha)

        # Back-to-front column projection with SEAM-SAFE interior vertical lift
        for py in range(CELL_H):
            for px in range(CELL_W):
                if not dmask[py][px]:
                    continue
                u, v = screen_to_uv(px, py)
                cu = clamp(u)
                cv = clamp(v)
                sx = min(n - 1, int(cu * (n - 1)))
                sy = min(n - 1, int(cv * (n - 1)))
                rgba = cgrid[sy][sx]
                if rgba[3] == 0:
                    continue

                if max_lift > 0.0:
                    # Dampen lift only at unconnected edges (or lightly inside corners) so connected ridges flow seamlessly
                    seam_u = min((1.0 - cu) if not (mask & 1) else 1.0, cu if not (mask & 2) else 1.0)
                    seam_v = min((1.0 - cv) if not (mask & 4) else 1.0, cv if not (mask & 8) else 1.0)
                    seam_safe = smoothstep(0.0, 0.14, min(seam_u, seam_v))
                    # Clamp connected-edge lift smoothly to avoid clipping across neighbors
                    conn_clamp = smoothstep(0.0, 0.08, min(cu, 1.0 - cu, cv, 1.0 - cv))
                    lift = int(round(clamp(hgrid[sy][sx], 0.0, 1.15) * max_lift * seam_safe * (0.35 + 0.65 * conn_clamp)))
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
                                    rgba[3],
                                )
                else:
                    px_out[x_off + px, y_off + py] = rgba

        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def generate_planet(planet_name: str) -> str:
    cfg = PLANETS[planet_name]
    dmask = extract_diamond_mask()
    sheet = Image.new("RGBA", (COLS * CELL_W, ROWS * CELL_H), (0, 0, 0, 0))

    for depth_idx, layer_name in enumerate(("surface", "underground")):
        pal = cfg[layer_name]
        base_seed = cfg["seed"] + depth_idx * 1000
        row_base = depth_idx * 5
        is_ug = depth_idx == 1

        craters_4 = (
            make_crater_list(base_seed + 77, pal["craters"], 4.0, 0.14, 0.34, 0.20, 0.48)
            if pal["craters"] > 0
            else []
        )

        build_dozed_bitmask_row(sheet, row_base + 0, pal, base_seed + 10, dmask, is_ug)
        build_clear_toroidal_row(sheet, row_base + 1, pal, base_seed + 20, dmask, craters_4, is_ug)
        build_feature_bitmask_row(sheet, row_base + 2, "rough", pal, base_seed + 30, dmask, is_ug)
        build_feature_bitmask_row(sheet, row_base + 3, "difficult", pal, base_seed + 40, dmask, is_ug)
        build_feature_bitmask_row(sheet, row_base + 4, "impassable", pal, base_seed + 50, dmask, is_ug)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    out_path = OUT_DIR / f"{planet_name}.png"
    sheet.save(out_path, "PNG", optimize=True)
    size_kb = out_path.stat().st_size // 1024
    return f"{planet_name}: {out_path} ({sheet.size[0]}x{sheet.size[1]}, {size_kb} KiB)"


def render_preview_map(sheet_path: Path, depth_row_base: int, title: str, show_hover: bool = True) -> Image.Image:
    """Composite a 12x12 mixed-terrain map using the EXACT same multi-layer stack as DetailMap.cpp."""
    sheet = Image.open(sheet_path).convert("RGBA")
    grid = [
        [1, 1, 1, 2, 2, 3, 3, 4, 4, 3, 1, 1],
        [1, 1, 2, 2, 3, 3, 4, 4, 4, 3, 2, 1],
        [1, 1, 1, 2, 2, 3, 3, 3, 2, 2, 1, 1],
        [1, 0, 0, 0, 1, 1, 2, 2, 1, 1, 1, 1],
        [1, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 1],
        [1, 0, 0, 0, 0, 1, 1, 1, 2, 3, 2, 1],
        [1, 1, 0, 0, 1, 1, 1, 1, 2, 3, 3, 2],
        [2, 1, 1, 1, 1, 2, 2, 1, 1, 2, 2, 1],
        [3, 2, 1, 1, 2, 3, 2, 1, 1, 1, 1, 1],
        [4, 3, 2, 1, 2, 3, 3, 2, 1, 1, 2, 1],
        [4, 4, 3, 1, 1, 2, 2, 1, 1, 2, 3, 2],
        [3, 3, 2, 1, 1, 1, 1, 1, 1, 2, 2, 1],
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
            px = ox + (x - y) * (TILE_W // 2)
            py = oy + (x + y) * TILE_H // 2

            # Layer 1: Always continuous 4x4 toroidal Clear ground
            c_col = ((y & 3) * 4) + (x & 3)
            c_row = depth_row_base + 1
            canvas.alpha_composite(sheet.crop((c_col * CELL_W, c_row * CELL_H, (c_col + 1) * CELL_W, (c_row + 1) * CELL_H)), (px, py))

            # Layer 2a: Dozed overlay
            if t == 0:
                m = calc_mask(x, y, lambda v: v == 0)
                r = depth_row_base + 0
                canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))
            # Layer 2b: >= Rough foothills overlay
            if t >= 2:
                m = calc_mask(x, y, lambda v: v >= 2)
                r = depth_row_base + 2
                canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))
            # Layer 2c: >= Difficult ridges overlay
            if t >= 3:
                m = calc_mask(x, y, lambda v: v >= 3)
                r = depth_row_base + 3
                canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))
            # Layer 2d: == Impassable peaks overlay
            if t == 4:
                m = calc_mask(x, y, lambda v: v == 4)
                r = depth_row_base + 4
                canvas.alpha_composite(sheet.crop((m * CELL_W, r * CELL_H, (m + 1) * CELL_W, (r + 1) * CELL_H)), (px, py))

    draw = ImageDraw.Draw(canvas, "RGBA")
    if show_hover:
        hx, hy = 5, 5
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
    panels = [
        render_preview_map(OUT_DIR / "mars.png", 0, "Mars - Surface (v63 Layered Stack + RGB Edge-Bleed)"),
        render_preview_map(OUT_DIR / "mars.png", 5, "Mars - Underground"),
        render_preview_map(OUT_DIR / "mercury.png", 0, "Mercury - Surface"),
        render_preview_map(OUT_DIR / "ganymede.png", 0, "Ganymede - Surface"),
    ]
    pw, ph = panels[0].size
    scale = 0.65
    sw, sh = int(pw * scale), int(ph * scale)
    grid_img = Image.new("RGBA", (sw * 2, sh * 2), (8, 10, 14, 255))
    for i, panel in enumerate(panels):
        thumb = panel.resize((sw, sh), Image.Resampling.LANCZOS)
        grid_img.alpha_composite(thumb, ((i % 2) * sw, (i // 2) * sh))
    preview_path.parent.mkdir(parents=True, exist_ok=True)
    grid_img.save(preview_path, "PNG", optimize=True)

    close_path = preview_path.with_name("v63_mars_close.png")
    panels[0].save(close_path, "PNG", optimize=True)

    # Simulate WebGL GL_LINEAR at 85% zoom then enlarge center 2x to verify zero dark halos
    mars_85 = panels[0].resize((int(pw * 0.85), int(ph * 0.85)), Image.Resampling.BILINEAR)
    cx, cy = mars_85.size[0] // 2, mars_85.size[1] // 2
    crop = mars_85.crop((cx - 240, cy - 140, cx + 240, cy + 140))
    zoom_check = crop.resize((960, 560), Image.Resampling.NEAREST)
    zoom_path = preview_path.with_name("v63_mars_zoom_check.png")
    zoom_check.save(zoom_path, "PNG", optimize=True)

    print(f"Preview saved: {preview_path} ({grid_img.size[0]}x{grid_img.size[1]})")
    print(f"Close-up saved: {close_path} ({panels[0].size[0]}x{panels[0].size[1]})")
    print(f"Zoom check saved: {zoom_path} ({zoom_check.size[0]}x{zoom_check.size[1]})")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build Factorio-style layered seamless procedural terrain tilesets.")
    parser.add_argument(
        "--preview",
        type=Path,
        default=None,
        help="Optional output path for rendered layered map previews.",
    )
    args = parser.parse_args()

    planet_names = ["mars", "mercury", "ganymede"]
    with mp.Pool(processes=3) as pool:
        for msg in pool.map(generate_planet, planet_names):
            print(msg)

    if args.preview is not None:
        build_preview_grid(args.preview)


if __name__ == "__main__":
    main()
