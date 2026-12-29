#!/usr/bin/env python3
"""Generate v76 2048x384 (16x6) hard sci-fi terraformed biome & seawall atlases
directly inspired by cold steel-slate rippled lakes, muted glacial-teal coastal
shallows, concrete retaining seawalls along Dozed colony pads, rugged dark wet
rock shorelines, and gritty rust-and-olive Martian boreal tundra.

Atlas layout (16 cols x 6 rows of 128x64 cells, exact OPHD 128x55 diamond y in [9,63]):
  Row 0: 16 tiles (4x4 toroidal) Cold dark steel-slate rippled water
  Row 1: 16 bitmask (dryMask)    Muted glacial-teal coastal shelf + waterline spray flecks
  Row 2: 16 bitmask (wetMask)    Rugged dark wet rock/silt shoreline (wilderness dry tiles)
  Row 3: 16 tiles (4x4 toroidal) Crisp rugged Martian boreal tundra / steppe (~25% rock showing)
  Row 4: 16 bitmask (greenMask)  Organic moss/tundra encroachment edge
  Row 5: 16 bitmask (wetMask)    Industrial concrete/steel retaining seawall (Dozed tiles)

Bitmask convention matches build_terrain_tilesets.py & DetailMap.cpp computeMask:
  bit 0 (1): (+1, 0) shares u = 1 edge (SE, camera-facing)
  bit 1 (2): (-1, 0) shares u = 0 edge (NW, back-facing)
  bit 2 (4): (0, +1) shares v = 1 edge (SW, camera-facing)
  bit 3 (8): (0, -1) shares v = 0 edge (NE, back-facing)

Never modifies data/ or nas2d-core/ submodules.
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image

import sys

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "tools"))

from build_terrain_tilesets import (
    CELL_H,
    CELL_W,
    SUN_X,
    SUN_Y,
    SUN_Z,
    TILE_H,
    TILE_W,
    apply_rgb_edge_bleed,
    clamp,
    edge_blend_alpha,
    extract_diamond_mask,
    lerp_rgb,
    periodic_fbm,
    periodic_ridged_fbm,
    periodic_worley,
    periodic_worley_table,
    ray_shadow_toroidal,
    screen_to_uv,
    shade_pixel,
    slice_toroidal_row,
    smoothstep,
)

ASSETS = REPO_ROOT / "assets"
COLS = 16
ROWS = 6
GRID_N = 256
DOMAIN = 4.0

PALETTES: Dict[str, Dict] = {
    "mars": {
        "water_abyss": (14.0, 29.0, 41.0),
        "water_deep": (21.0, 42.0, 56.0),
        "water_slate": (30.0, 56.0, 72.0),
        "water_crest": (74.0, 106.0, 122.0),
        "shal_dark": (34.0, 68.0, 76.0),
        "shal_mid": (46.0, 86.0, 94.0),
        "spray": (134.0, 160.0, 172.0),
        "wet_mud_dark": (44.0, 26.0, 18.0),
        "wet_mud_light": (68.0, 42.0, 28.0),
        "wet_damp": (36.0, 22.0, 16.0),
        "tundra_shadow": (28.0, 42.0, 22.0),
        "tundra_peat": (46.0, 38.0, 26.0),
        "tundra_rock": (104.0, 60.0, 36.0),
        "tundra_olive": (56.0, 70.0, 34.0),
        "tundra_sedge": (90.0, 90.0, 46.0),
        "wall_lit": (118.0, 114.0, 108.0),
        "wall_lit_rib": (64.0, 62.0, 60.0),
        "wall_shd": (84.0, 84.0, 88.0),
        "wall_shd_rib": (46.0, 48.0, 52.0),
        "wall_coping": (142.0, 138.0, 132.0),
        "wall_rust": (96.0, 58.0, 38.0),
        "wall_foot": (24.0, 32.0, 38.0),
        "wall_earth": (76.0, 48.0, 32.0),
        "shadow_tint": (0.80, 0.72, 0.66),
        "ambient": 0.30,
        "diffuse": 0.96,
        "shadow_min": 0.24,
    },
    "mercury": {
        "water_abyss": (13.0, 27.0, 43.0),
        "water_deep": (22.0, 44.0, 65.0),
        "water_slate": (34.0, 62.0, 84.0),
        "water_crest": (84.0, 118.0, 142.0),
        "shal_dark": (36.0, 66.0, 78.0),
        "shal_mid": (50.0, 88.0, 100.0),
        "spray": (142.0, 168.0, 180.0),
        "wet_mud_dark": (38.0, 38.0, 44.0),
        "wet_mud_light": (62.0, 62.0, 68.0),
        "wet_damp": (30.0, 30.0, 36.0),
        "tundra_shadow": (30.0, 44.0, 30.0),
        "tundra_peat": (42.0, 42.0, 40.0),
        "tundra_rock": (76.0, 74.0, 78.0),
        "tundra_olive": (56.0, 74.0, 48.0),
        "tundra_sedge": (84.0, 94.0, 62.0),
        "wall_lit": (116.0, 116.0, 120.0),
        "wall_lit_rib": (64.0, 66.0, 70.0),
        "wall_shd": (80.0, 82.0, 88.0),
        "wall_shd_rib": (44.0, 46.0, 52.0),
        "wall_coping": (142.0, 144.0, 148.0),
        "wall_rust": (70.0, 68.0, 72.0),
        "wall_foot": (22.0, 28.0, 36.0),
        "wall_earth": (62.0, 60.0, 64.0),
        "shadow_tint": (0.74, 0.74, 0.80),
        "ambient": 0.28,
        "diffuse": 1.00,
        "shadow_min": 0.20,
    },
    "ganymede": {
        "water_abyss": (12.0, 29.0, 48.0),
        "water_deep": (21.0, 50.0, 76.0),
        "water_slate": (34.0, 70.0, 96.0),
        "water_crest": (90.0, 132.0, 162.0),
        "shal_dark": (38.0, 78.0, 92.0),
        "shal_mid": (52.0, 98.0, 114.0),
        "spray": (152.0, 180.0, 196.0),
        "wet_mud_dark": (44.0, 42.0, 46.0),
        "wet_mud_light": (68.0, 64.0, 66.0),
        "wet_damp": (34.0, 32.0, 38.0),
        "tundra_shadow": (26.0, 46.0, 34.0),
        "tundra_peat": (38.0, 42.0, 38.0),
        "tundra_rock": (82.0, 76.0, 74.0),
        "tundra_olive": (50.0, 74.0, 50.0),
        "tundra_sedge": (78.0, 96.0, 64.0),
        "wall_lit": (118.0, 120.0, 124.0),
        "wall_lit_rib": (66.0, 68.0, 72.0),
        "wall_shd": (82.0, 86.0, 94.0),
        "wall_shd_rib": (46.0, 50.0, 58.0),
        "wall_coping": (146.0, 148.0, 152.0),
        "wall_rust": (74.0, 72.0, 74.0),
        "wall_foot": (20.0, 30.0, 40.0),
        "wall_earth": (68.0, 64.0, 62.0),
        "shadow_tint": (0.78, 0.76, 0.82),
        "ambient": 0.30,
        "diffuse": 0.96,
        "shadow_min": 0.22,
    },
}


def build_water_grid(pal: Dict, seed: int) -> List[List[Tuple[int, int, int, int]]]:
    """256x256 strictly toroidal dark steel-slate rippled water with Fresnel crests."""
    n = GRID_N
    hgrid = [[0.0] * n for _ in range(n)]
    swell_grid = [[0.0] * n for _ in range(n)]

    # Half-vector between top-right sun and camera view vector (0, 0, 1)
    hx, hy, hz = SUN_X, SUN_Y, SUN_Z + 1.0
    hlen = math.sqrt(hx * hx + hy * hy + hz * hz)
    hx, hy, hz = hx / hlen, hy / hlen, hz / hlen

    for iy in range(n):
        v = (iy / n) * DOMAIN
        for ix in range(n):
            u = (ix / n) * DOMAIN
            # Screen-horizontal direction maps to (u + v) in tile space
            # Anisotropic wind-driven capillary wavelets run nearly horizontally across the screen
            sh = (u + v) * 0.5
            sv = (u - v) * 0.5
            swell = periodic_fbm(u, v, base_period=3, octaves=3, seed=seed + 11, domain_scale=DOMAIN)
            swell_grid[iy][ix] = swell
            chop1 = periodic_ridged_fbm(u, v, base_period=8, octaves=3, seed=seed + 29, domain_scale=DOMAIN)
            chop2 = periodic_fbm(u, v, base_period=18, octaves=2, seed=seed + 43, domain_scale=DOMAIN)
            # Crisp periodic horizontal wavelets (integer multiples of 2*pi/DOMAIN)
            w1 = math.sin((sh * 14.0 + swell * 1.15) * math.tau / DOMAIN)
            w2 = math.sin((sh * 26.0 + sv * 2.0 + chop1 * 1.55) * math.tau / DOMAIN)
            w3 = math.cos((sh * 38.0 - sv * 3.0 + chop2 * 1.2) * math.tau / DOMAIN)
            wave_h = swell * 0.36 + chop1 * 0.28 + (w1 * 0.16 + w2 * 0.11 + w3 * 0.06)
            hgrid[iy][ix] = wave_h

    rgba = [[(0, 0, 0, 255)] * n for _ in range(n)]
    for iy in range(n):
        im1 = (iy - 1) % n
        ip1 = (iy + 1) % n
        for ix in range(n):
            jm1 = (ix - 1) % n
            jp1 = (ix + 1) % n
            dhdu = (hgrid[iy][jp1] - hgrid[iy][jm1]) * 0.5 * 14.0
            dhdv = (hgrid[ip1][ix] - hgrid[im1][ix]) * 0.5 * 14.0
            nx = -(dhdu - dhdv) * 0.72
            ny = -(dhdu + dhdv) * 0.72
            nz = 1.0
            nlen = math.sqrt(nx * nx + ny * ny + nz * nz)
            nx, ny, nz = nx / nlen, ny / nlen, nz / nlen

            ndotl = max(0.0, nx * SUN_X + ny * SUN_Y + nz * SUN_Z)
            ndoth = max(0.0, nx * hx + ny * hy + nz * hz)
            spec = math.pow(ndoth, 20.0)
            ridge_spec = smoothstep(0.66, 0.94, hgrid[iy][ix]) * 0.38

            sw = swell_grid[iy][ix]
            col = lerp_rgb(pal["water_abyss"], pal["water_deep"], clamp(0.18 + sw * 0.72))
            col = lerp_rgb(col, pal["water_slate"], clamp(ndotl * 0.85 - 0.15))
            # Subtle cold-slate wavelet sparkle
            col = lerp_rgb(col, pal["water_crest"], clamp(spec * 0.95 + ridge_spec * 0.65))
            rgba[iy][ix] = (
                int(clamp(col[0], 0.0, 255.0)),
                int(clamp(col[1], 0.0, 255.0)),
                int(clamp(col[2], 0.0, 255.0)),
                255,
            )
    return rgba


def build_tundra_grid(pal: Dict, seed: int) -> List[List[Tuple[int, int, int, int]]]:
    """256x256 strictly toroidal rugged Martian boreal tundra / steppe (~25% exposed rock)."""
    n = GRID_N
    pts_lg = periodic_worley_table(11, seed + 313)
    pts_sm = periodic_worley_table(22, seed + 379)

    hgrid = [[0.0] * n for _ in range(n)]
    cgrid = [[(0.0, 0.0, 0.0)] * n for _ in range(n)]

    for iy in range(n):
        v = (iy / n) * DOMAIN
        for ix in range(n):
            u = (ix / n) * DOMAIN
            macro = periodic_fbm(u, v, base_period=3, octaves=4, seed=seed + 101, domain_scale=DOMAIN)
            patch = periodic_fbm(u, v, base_period=7, octaves=3, seed=seed + 149, domain_scale=DOMAIN)
            ridged = periodic_ridged_fbm(u, v, base_period=9, octaves=3, seed=seed + 193, domain_scale=DOMAIN)
            grit = periodic_fbm(u, v, base_period=28, octaves=2, seed=seed + 227, domain_scale=DOMAIN)
            f1_lg, ed_lg = periodic_worley(u, v, 11, pts_lg, DOMAIN)
            f1_sm, _ = periodic_worley(u, v, 22, pts_sm, DOMAIN)

            # Rugged micro-relief matching Mars HRSC rock crunchiness
            rock_knob = clamp(1.0 - f1_lg * 1.12)
            moss_clump = clamp(1.0 - f1_sm * 1.25)
            h = macro * 0.28 + ridged * 0.30 + rock_knob * 0.24 + moss_clump * 0.14 + grit * 0.08
            hgrid[iy][ix] = h

            # ~25% exposed Mars rust-sienna regolith/rock crevices poking through vegetation
            rock_mask = smoothstep(0.56, 0.72, ridged * 0.65 + (1.0 - macro) * 0.45 + (1.0 - ed_lg) * 0.18)
            col = lerp_rgb(pal["tundra_shadow"], pal["tundra_peat"], clamp(patch * 0.85))
            col = lerp_rgb(col, pal["tundra_olive"], clamp(macro * 0.90 + moss_clump * 0.35 - 0.12))
            sedge_mask = smoothstep(0.52, 0.82, patch * 0.65 + grit * 0.45)
            col = lerp_rgb(col, pal["tundra_sedge"], sedge_mask * 0.72)
            # Grit speckling
            speck = 0.84 + grit * 0.32
            col = (col[0] * speck, col[1] * speck, col[2] * speck)
            # Exposed planetary rock / iron dust
            if rock_mask > 0.02:
                rock_col = lerp_rgb(pal["tundra_peat"], pal["tundra_rock"], clamp(0.45 + ridged * 0.55))
                col = lerp_rgb(col, rock_col, clamp(rock_mask * 0.92))
            cgrid[iy][ix] = col

    rgba = [[(0, 0, 0, 255)] * n for _ in range(n)]
    for iy in range(n):
        im1 = (iy - 1) % n
        ip1 = (iy + 1) % n
        for ix in range(n):
            jm1 = (ix - 1) % n
            jp1 = (ix + 1) % n
            dhdu = (hgrid[iy][jp1] - hgrid[iy][jm1]) * 0.5 * 10.5
            dhdv = (hgrid[ip1][ix] - hgrid[im1][ix]) * 0.5 * 10.5
            gx = (dhdu - dhdv) * 0.72
            gy = (dhdu + dhdv) * 0.72
            cs = ray_shadow_toroidal(
                hgrid, ix, iy, n, steps=7, step_scale=1.5, sun_slope=0.042, shadow_min=0.30
            )
            rgba[iy][ix] = shade_pixel(cgrid[iy][ix], -gx, -gy, 1.0, pal, cast_shadow=cs)
    return rgba


def build_shallow_shelf_row(sheet: Image.Image, row_idx: int, pal: Dict, dmask: List[List[bool]], seed: int) -> None:
    """Row 1 (dryMask on wet tiles): muted glacial-teal coastal shelf + broken waterline spray flecks."""
    px_out = sheet.load()
    y_off = row_idx * CELL_H
    pts_spray = periodic_worley_table(14, seed + 503)

    for mask in range(16):
        if mask == 0:
            continue
        x_off = mask * CELL_W
        for py in range(CELL_H):
            for px in range(CELL_W):
                if not dmask[py][px]:
                    continue
                u, v = screen_to_uv(px, py)
                cu, cv = clamp(u), clamp(v)
                warp = periodic_fbm(cu, cv, base_period=3, octaves=3, seed=seed + mask * 17, domain_scale=1.0)
                ripple = periodic_fbm(cu, cv, base_period=10, octaves=2, seed=seed + 521, domain_scale=1.0)
                af = edge_blend_alpha(cu, cv, mask, fade=0.48, warp=warp)
                # Taper softly near non-masked edges so adjacent wet tiles never show a hard seam
                open_taper = 1.0
                if not (mask & 1):
                    open_taper *= smoothstep(0.0, 0.24, 1.0 - cu)
                if not (mask & 2):
                    open_taper *= smoothstep(0.0, 0.24, cu)
                if not (mask & 4):
                    open_taper *= smoothstep(0.0, 0.24, 1.0 - cv)
                if not (mask & 8):
                    open_taper *= smoothstep(0.0, 0.24, cv)
                af *= open_taper
                if af <= 0.01:
                    continue
                # Muted glacial-teal shallows fading cleanly into Row 0 deep water
                col = lerp_rgb(pal["shal_dark"], pal["shal_mid"], clamp(0.25 + af * 0.65 + (ripple - 0.5) * 0.25))
                alpha = af * 212.0

                # Subtle shadow occlusion directly beneath back-facing seawall/cliff edges (bit 1 NW, bit 3 NE)
                d_back = 1.0
                if mask & 2:
                    d_back = min(d_back, cu)
                if mask & 8:
                    d_back = min(d_back, cv)
                if d_back < 0.16:
                    ao = 0.55 + 0.45 * (d_back / 0.16)
                    col = (col[0] * ao, col[1] * ao, col[2] * ao)

                # Sparse broken gritty spray flecks right along the waterline (NO solid white cartoon line)
                if af > 0.72:
                    _, ed = periodic_worley(cu, cv, 14, pts_spray, 1.0)
                    grit = periodic_fbm(cu, cv, base_period=18, octaves=2, seed=seed + 547, domain_scale=1.0)
                    fleck = smoothstep(0.62, 0.88, grit * 0.7 + (1.0 - ed) * 0.4)
                    if fleck > 0.15:
                        st = fleck * smoothstep(0.72, 0.92, af) * 0.55
                        col = lerp_rgb(col, pal["spray"], st)
                        alpha = max(alpha, 190.0 + st * 45.0)

                px_out[x_off + px, y_off + py] = (
                    int(clamp(col[0], 0.0, 255.0)),
                    int(clamp(col[1], 0.0, 255.0)),
                    int(clamp(col[2], 0.0, 255.0)),
                    int(clamp(alpha, 0.0, 255.0)),
                )
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def build_wet_shore_row(sheet: Image.Image, row_idx: int, pal: Dict, dmask: List[List[bool]], seed: int) -> None:
    """Row 2 (wetMask on wilderness dry tiles): rugged dark wet iron-oxide mud & basalt shingle."""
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
                cu, cv = clamp(u), clamp(v)
                d = 1.0
                if mask & 1:
                    d = min(d, 1.0 - cu)
                if mask & 2:
                    d = min(d, cu)
                if mask & 4:
                    d = min(d, 1.0 - cv)
                if mask & 8:
                    d = min(d, cv)
                warp = periodic_fbm(cu, cv, base_period=4, octaves=3, seed=seed + 601 + mask * 19, domain_scale=1.0)
                pebble = periodic_fbm(cu, cv, base_period=20, octaves=2, seed=seed + 631, domain_scale=1.0)
                dw = d + (warp - 0.5) * 0.16 * smoothstep(0.0, 0.10, d)

                if dw < 0.13:
                    # Dark shallow water tongue lapping organically onto the rocky bank
                    t = smoothstep(0.0, 0.13, dw)
                    col = lerp_rgb(pal["shal_dark"], pal["wet_damp"], t * 0.65)
                    alpha = 248.0 - t * 32.0
                elif dw < 0.34:
                    # Dark damp wet mud / basalt shingle (no cartoon beige sand!)
                    t = smoothstep(0.13, 0.34, dw)
                    col = lerp_rgb(pal["wet_mud_dark"], pal["wet_mud_light"], clamp(pebble * 0.9 + t * 0.25))
                    # Subtle wet rock micro-sheen
                    sheen = smoothstep(0.70, 0.92, pebble) * 0.20 * (1.0 - t)
                    col = lerp_rgb(col, pal["spray"], sheen)
                    alpha = 216.0 - t * 36.0
                elif dw < 0.52:
                    # Soft damp mineral darkening fading seamlessly into dry rock/tundra
                    t = smoothstep(0.34, 0.52, dw)
                    col = lerp_rgb(pal["wet_mud_dark"], pal["wet_damp"], 0.45 + pebble * 0.35)
                    alpha = (1.0 - t) * 165.0
                else:
                    continue

                px_out[x_off + px, y_off + py] = (
                    int(clamp(col[0], 0.0, 255.0)),
                    int(clamp(col[1], 0.0, 255.0)),
                    int(clamp(col[2], 0.0, 255.0)),
                    int(clamp(alpha, 0.0, 255.0)),
                )
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def build_tundra_edge_row(
    sheet: Image.Image,
    row_idx: int,
    tundra_rgba: List[List[Tuple[int, int, int, int]]],
    dmask: List[List[bool]],
    seed: int,
) -> None:
    """Row 4 (greenMask on non-green dry tiles): organic moss/tundra encroachment edge."""
    n = GRID_N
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
                cu, cv = clamp(u), clamp(v)
                warp = periodic_fbm(cu, cv, base_period=4, octaves=3, seed=seed + 733 + mask * 13, domain_scale=1.0)
                af = edge_blend_alpha(cu, cv, mask, fade=0.52, warp=warp)
                alpha = int(clamp(af * 232.0, 0.0, 255.0))
                if alpha <= 0:
                    continue
                sx = int(((mask & 3) + cu) / 4.0 * n) % n
                sy = int((((mask >> 2) & 3) + cv) / 4.0 * n) % n
                r, g, b, _ = tundra_rgba[sy][sx]
                px_out[x_off + px, y_off + py] = (r, g, b, alpha)
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def _seawall_front_face(d: float, tangent: float, is_se: bool, pal: Dict, grime: float) -> Tuple[float, float, float, float] | None:
    """Weathered buttressed concrete retaining wall along camera-facing edge (SE or SW)."""
    if d >= 0.48:
        return None
    base_col = pal["wall_lit"] if is_se else pal["wall_shd"]
    rib_col = pal["wall_lit_rib"] if is_se else pal["wall_shd_rib"]

    # Repeating buttress ribs every ~0.16 along the edge
    rib_phase = (tangent / 0.16) % 1.0
    is_rib = (rib_phase < 0.28)
    is_rib_edge = (0.22 <= rib_phase < 0.28) if is_se else (0.0 <= rib_phase < 0.06)

    if d < 0.06:
        # Wet concrete footing / dark waterline shadow
        t = d / 0.06
        col = lerp_rgb(pal["wall_foot"], rib_col, t * 0.65)
        alpha = 252.0
    elif d < 0.30:
        # Vertical weathered concrete retaining wall with structural buttress ribs
        vh = (d - 0.06) / 0.24
        if is_rib:
            col = lerp_rgb(rib_col, base_col, 0.32 if not is_rib_edge else 0.78)
        else:
            col = lerp_rgb(base_col, rib_col, (1.0 - vh) * 0.30)
        # Subtle panel joints + vertical weathering / rust streaks
        if abs((tangent / 0.16 + 0.5) % 1.0 - 0.5) < 0.03:
            col = (col[0] * 0.68, col[1] * 0.68, col[2] * 0.68)
        col = lerp_rgb(col, pal["wall_rust"], clamp((grime - 0.40) * 0.68 * (1.0 - vh)))
        alpha = 255.0
    elif d < 0.38:
        # Crisp concrete coping rail / parapet curb
        ct = (d - 0.30) / 0.08
        if ct < 0.20 or ct > 0.84:
            col = lerp_rgb(rib_col, pal["wall_foot"], 0.48)
        else:
            col = lerp_rgb(pal["wall_coping"], base_col, (grime - 0.32) * 0.35)
        alpha = 255.0
    else:
        # Compacted dark-rust earth embankment blending into the Dozed pad
        t = smoothstep(0.38, 0.48, d)
        col = lerp_rgb(pal["wall_earth"], pal["wall_rust"], grime * 0.55)
        alpha = (1.0 - t) * 200.0
    return (col[0], col[1], col[2], alpha)


def _seawall_back_parapet(d: float, tangent: float, pal: Dict, grime: float) -> Tuple[float, float, float, float] | None:
    """Narrow concrete coping parapet along back-facing edge (NW or NE)."""
    if d >= 0.24:
        return None
    if d < 0.05:
        col = lerp_rgb(pal["wall_foot"], pal["wall_shd_rib"], d / 0.05)
        alpha = 250.0
    elif d < 0.14:
        ct = (d - 0.05) / 0.09
        rib = 0.88 if ((tangent / 0.18) % 1.0 < 0.16) else 1.0
        col = lerp_rgb(pal["wall_coping"], pal["wall_lit"], ct * 0.45 + (grime - 0.4) * 0.3)
        col = (col[0] * rib, col[1] * rib, col[2] * rib)
        alpha = 252.0
    else:
        t = smoothstep(0.14, 0.24, d)
        col = lerp_rgb(pal["wall_earth"], pal["wall_shd_rib"], 0.35)
        alpha = (1.0 - t) * 155.0
    return (col[0], col[1], col[2], alpha)


def build_seawall_row(sheet: Image.Image, row_idx: int, pal: Dict, dmask: List[List[bool]], seed: int) -> None:
    """Row 5 (wetMask on Dozed tiles): hard sci-fi buttressed concrete retaining seawall/levee."""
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
                cu, cv = clamp(u), clamp(v)
                grime = periodic_fbm(cu, cv, base_period=10, octaves=2, seed=seed + 821, domain_scale=1.0)

                best = None
                best_d = 9.0

                # Camera-facing SE (+1,0 -> u=1)
                if mask & 1:
                    d = 1.0 - cu
                    if d < best_d:
                        sample = _seawall_front_face(d, cv, True, pal, grime)
                        if sample is not None:
                            best = sample
                            best_d = d
                # Camera-facing SW (0,+1 -> v=1)
                if mask & 4:
                    d = 1.0 - cv
                    if d < best_d:
                        sample = _seawall_front_face(d, cu, False, pal, grime)
                        if sample is not None:
                            best = sample
                            best_d = d
                # Back-facing NW (-1,0 -> u=0)
                if mask & 2:
                    d = cu
                    if d < best_d:
                        sample = _seawall_back_parapet(d, cv, pal, grime)
                        if sample is not None:
                            best = sample
                            best_d = d
                # Back-facing NE (0,-1 -> v=0)
                if mask & 8:
                    d = cv
                    if d < best_d:
                        sample = _seawall_back_parapet(d, cu, pal, grime)
                        if sample is not None:
                            best = sample
                            best_d = d

                if best is None:
                    continue

                # Solid corner bastion cap where two adjacent walls meet
                adj_corners = [
                    (mask & 5) == 5 and (1.0 - cu) < 0.28 and (1.0 - cv) < 0.28,
                    (mask & 3) == 3 and (1.0 - cu) < 0.26 and cv < 0.16,
                    (mask & 9) == 9 and (1.0 - cu) < 0.26 and cv < 0.16,
                    (mask & 6) == 6 and cu < 0.16 and (1.0 - cv) < 0.26,
                    (mask & 12) == 12 and cu < 0.16 and (1.0 - cv) < 0.26,
                    (mask & 10) == 10 and cu < 0.16 and cv < 0.16,
                ]
                if any(adj_corners) and best_d > 0.08:
                    c = lerp_rgb(pal["wall_coping"], pal["wall_lit"], grime * 0.35)
                    best = (c[0], c[1], c[2], 255.0)

                px_out[x_off + px, y_off + py] = (
                    int(clamp(best[0], 0.0, 255.0)),
                    int(clamp(best[1], 0.0, 255.0)),
                    int(clamp(best[2], 0.0, 255.0)),
                    int(clamp(best[3], 0.0, 255.0)),
                )
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def build_atlas(planet: str, seed: int) -> Image.Image:
    pal = PALETTES[planet]
    dmask = extract_diamond_mask()
    sheet = Image.new("RGBA", (COLS * CELL_W, ROWS * CELL_H), (0, 0, 0, 0))

    water_rgba = build_water_grid(pal, seed)
    tundra_rgba = build_tundra_grid(pal, seed + 200)

    slice_toroidal_row(sheet, 0, water_rgba, GRID_N, dmask)
    build_shallow_shelf_row(sheet, 1, pal, dmask, seed)
    build_wet_shore_row(sheet, 2, pal, dmask, seed)
    slice_toroidal_row(sheet, 3, tundra_rgba, GRID_N, dmask)
    build_tundra_edge_row(sheet, 4, tundra_rgba, dmask, seed)
    build_seawall_row(sheet, 5, pal, dmask, seed)
    return sheet


def render_preview(preview_path: Path) -> None:
    """Render a 14x14 100%-scale Mars composite with real OPHD structures, seawalls, water & props."""
    base_sheet = Image.open(ASSETS / "tsets_hd" / "mars.png").convert("RGBA")
    tf_sheet = Image.open(ASSETS / "tsets_hd" / "terraform_mars.png").convert("RGBA")
    props_path = ASSETS / "tsets_hd" / "terraform_props.png"
    props_sheet = Image.open(props_path).convert("RGBA") if props_path.exists() else None

    # 0=Dozed, 1=Clear, 2=Rough, 3=Difficult
    terrain = [
        [2, 2, 1, 1, 1, 1, 1, 1, 1, 2, 2, 3, 2, 1],
        [2, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1],
        [1, 1, 0, 0, 0, 0, 0, 1, 1, 2, 2, 1, 1, 1],
        [1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1],
        [1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2],
        [1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2],
        [1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
    ]
    # Cohesive bay/harbor cutting directly against the Dozed seawalls + wilderness shore
    wet = [
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0],
    ]
    green = [
        [0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0],
        [0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0],
    ]

    n = len(terrain)
    w = n * TILE_W + 64
    h = n * TILE_H + 140
    canvas = Image.new("RGBA", (w, h), (8, 10, 14, 255))
    ox = w // 2 - CELL_W // 2
    oy = 76

    def mask_for(x: int, y: int, pred) -> int:
        m = 0
        if x + 1 < n and pred(x + 1, y):
            m |= 1
        if x - 1 >= 0 and pred(x - 1, y):
            m |= 2
        if y + 1 < n and pred(x, y + 1):
            m |= 4
        if y - 1 >= 0 and pred(x, y - 1):
            m |= 8
        return m

    def blit_cell(sheet: Image.Image, col: int, row: int, dx: int, dy: int, alpha_scale: float = 1.0) -> None:
        crop = sheet.crop((col * CELL_W, row * CELL_H, (col + 1) * CELL_W, (row + 1) * CELL_H))
        if alpha_scale < 0.999:
            r, g, b, a = crop.split()
            a = a.point(lambda v: int(v * alpha_scale))
            crop = Image.merge("RGBA", (r, g, b, a))
        canvas.alpha_composite(crop, (dx, dy))

    structures = {
        (3, 3): REPO_ROOT / "data/structures/agridome_0.png",
        (5, 3): REPO_ROOT / "data/structures/fusion_reactor.png",
        (4, 4): REPO_ROOT / "data/structures/factory_surface.png",
        (6, 4): REPO_ROOT / "data/structures/communications_tower.png",
        (3, 5): REPO_ROOT / "data/structures/agridome_0.png",
    }

    for y in range(n):
        for x in range(n):
            t = terrain[y][x]
            px = ox + (x - y) * (TILE_W // 2)
            py = oy + (x + y) * TILE_H // 2
            cc = ((y & 3) * 4) + (x & 3)

            blit_cell(base_sheet, cc, t, px, py)
            if t != 1:
                m = mask_for(x, y, lambda nx, ny: terrain[ny][nx] == 1)
                if m:
                    blit_cell(base_sheet, m, 10, px, py)
            if t == 1:
                m = mask_for(x, y, lambda nx, ny: terrain[ny][nx] >= 2)
                if m:
                    blit_cell(base_sheet, m, 11, px, py)

            if wet[y][x]:
                blit_cell(tf_sheet, cc, 0, px, py)
                dm = mask_for(x, y, lambda nx, ny: wet[ny][nx] == 0)
                if dm:
                    blit_cell(tf_sheet, dm, 1, px, py)
                elif props_sheet and props_sheet.width >= 640 and (x, y) in ((3, 9), (6, 11), (1, 11)):
                    slot = 8 if (x + y) % 2 == 0 else 9
                    sprite = props_sheet.crop((slot * 64, 0, (slot + 1) * 64, 64))
                    canvas.alpha_composite(sprite, (px + 32, py + 4))
            else:
                if green[y][x]:
                    a = 0.92 if t == 1 else (0.76 if t == 2 else 0.45)
                    blit_cell(tf_sheet, cc, 3, px, py, alpha_scale=a)
                elif t >= 1:
                    gm = mask_for(x, y, lambda nx, ny: green[ny][nx] == 1 and wet[ny][nx] == 0)
                    if gm:
                        blit_cell(tf_sheet, gm, 4, px, py)

                if t >= 1:
                    md = mask_for(x, y, lambda nx, ny: terrain[ny][nx] == 0)
                    if md:
                        blit_cell(base_sheet, md, 12, px, py)

                wm = mask_for(x, y, lambda nx, ny: wet[ny][nx] == 1)
                if wm:
                    blit_cell(tf_sheet, wm, 5 if t == 0 else 2, px, py)

                if (x, y) in structures and structures[(x, y)].exists():
                    st = Image.open(structures[(x, y)]).convert("RGBA")
                    # First frame of sprite sheet (128x128 or 128x128-tall)
                    if st.width > 128:
                        st = st.crop((0, 0, 128, min(128, st.height)))
                    canvas.alpha_composite(st, (px, py - (st.height - 64)))
                elif props_sheet and t >= 1:
                    h = (x * 374761393 + y * 668265263) & 0xFFFFFFFF
                    slot = -1
                    if wm and (h % 100) < 60:
                        slot = h & 1
                    elif green[y][x] and t <= 2:
                        r = h % 100
                        if r < 22:
                            slot = 6 + (h & 1)
                        elif r < 46:
                            slot = 4 + (h & 1)
                        elif r < 66:
                            slot = 2 + (h & 1)
                    if slot >= 0:
                        jx = ((h >> 4) % 19) - 9
                        jy = ((h >> 9) % 9) - 4
                        sprite = props_sheet.crop((slot * 64, 0, (slot + 1) * 64, 64))
                        canvas.alpha_composite(sprite, (px + 32 + jx, py + 4 + jy))

    preview_path.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(preview_path, "PNG", optimize=True)
    print(f"Preview saved: {preview_path} ({canvas.size})")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview", type=Path, default=None)
    args = parser.parse_args()

    for planet, seed in (("mars", 17), ("mercury", 31), ("ganymede", 47)):
        atlas = build_atlas(planet, seed)
        out = ASSETS / "tsets_hd" / f"terraform_{planet}.png"
        atlas.save(out, "PNG", optimize=True)
        print(f"Saved {out} ({atlas.size}, {out.stat().st_size // 1024} KiB)")

    if args.preview is not None:
        render_preview(args.preview)


if __name__ == "__main__":
    main()
