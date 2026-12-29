#!/usr/bin/env python3
"""Generate v77 2048x384 (16x6) terraformed biome & seawall atlases AND
1024x80 (8x1) full-tile feathered forest canopy & coastal rock sheets,
synthesized directly from the 2000x1500 hard sci-fi reference tilesheet
(tools/terraform_ref_sheet.jpg) with strictly toroidal zero-seam quilting.

Outputs per planet (mars, mercury, ganymede):
  assets/tsets_hd/terraform_<planet>.png       (2048x384 RGBA, 16x6 cells of 128x64)
    Row 0: 16 tiles (4x4 toroidal) Seamless dark steel-slate rippled water (Ref Row 0)
    Row 1: 16 bitmask (dryMask)    Muted shallow slate-teal coastal shelf (Ref Row 0 cols 0-1)
    Row 2: 16 bitmask (wetMask)    Gritty ochre-gravel wilderness shoreline (Ref Row 1 cols 0-3)
    Row 3: 16 tiles (4x4 toroidal) Seamless Martian olive grass & dirt meadow (Ref Row 2)
    Row 4: 16 bitmask (greenMask)  Organic grass-over-cracked-earth encroachment edge
    Row 5: 16 bitmask (wetMask)    Industrial buttressed concrete seawall (Dozed pads)

  assets/tsets_hd/terraform_props_<planet>.png (1024x80 RGBA, 8 slots of 128x80)
    Slots 0-5: 6 progressive reforestation stages from Ref Row 3 cols 0-5
               (pioneer scrub -> saplings -> sparse pines -> mixed -> dense -> mature forest)
    Slots 6-7: Jagged coastal rock outcrops extracted from Ref Row 1 cols 4-5

Never modifies data/ or nas2d-core/ submodules.
"""

from __future__ import annotations

import argparse
import math
import sys
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image, ImageFilter

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "tools"))

from build_terrain_tilesets import (
    CELL_H,
    CELL_W,
    TILE_H,
    TILE_W,
    apply_rgb_edge_bleed,
    clamp,
    edge_blend_alpha,
    extract_diamond_mask,
    hash2,
    lerp_rgb,
    periodic_fbm,
    periodic_worley,
    periodic_worley_table,
    screen_to_uv,
    slice_toroidal_row,
    smoothstep,
)

ASSETS = REPO_ROOT / "assets"
REF_SHEET_PATH = REPO_ROOT / "tools" / "terraform_ref_sheet.jpg"
SEAWALL_REF_PATH = REPO_ROOT / "tools" / "seawall_ref_sheet.jpg"

COLS = 16
ROWS = 7
GRID_N = 256

# Exact measured grid of tools/terraform_ref_sheet.jpg (2000x1500, 6x6 isometric diamonds)
REF_W = 2000.0
REF_RX = 161.5
REF_RY = 79.5
REF_COL_STEP = REF_W / 6.0


def ref_center(col: int, row: int) -> Tuple[float, float]:
    return (col + 0.5) * REF_COL_STEP, 130.0 + row * 250.0


def bilinear_rgb(px, w: int, h: int, x: float, y: float) -> Tuple[float, float, float]:
    x = clamp(x, 0.0, w - 1.001)
    y = clamp(y, 0.0, h - 1.001)
    x0 = int(x)
    y0 = int(y)
    x1 = min(w - 1, x0 + 1)
    y1 = min(h - 1, y0 + 1)
    fx = x - x0
    fy = y - y0
    c00 = px[x0, y0]
    c10 = px[x1, y0]
    c01 = px[x0, y1]
    c11 = px[x1, y1]
    r = (c00[0] * (1.0 - fx) + c10[0] * fx) * (1.0 - fy) + (c01[0] * (1.0 - fx) + c11[0] * fx) * fy
    g = (c00[1] * (1.0 - fx) + c10[1] * fx) * (1.0 - fy) + (c01[1] * (1.0 - fx) + c11[1] * fx) * fy
    b = (c00[2] * (1.0 - fx) + c10[2] * fx) * (1.0 - fy) + (c01[2] * (1.0 - fx) + c11[2] * fx) * fy
    return (r, g, b)


def grade_rgb(r: float, g: float, b: float, planet: str) -> Tuple[float, float, float]:
    """Color-grade Mars reference RGB to Mercury (basalt/sage) or Ganymede (icy slate/arctic pine)."""
    if planet == "mars":
        return (r, g, b)
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    warmth = clamp((r - b - 10.0) / 55.0)
    greenness = clamp((g - max(r, b) * 0.86) / 30.0)
    blueness = clamp((b - r) / 35.0)

    if planet == "mercury":
        # Shift warm Martian sienna/ochre rocks & dirt to cool dark charcoal-basalt; mute greens to sage
        if warmth > 0.05 and greenness < 0.35:
            desat = (lum * 0.96, lum * 0.96, lum * 1.03)
            r, g, b = lerp_rgb((r, g, b), desat, clamp(warmth * 0.88))
        elif greenness >= 0.35:
            r = r * 0.92 + lum * 0.08
            g = g * 0.98 + lum * 0.03
            b = b * 1.08 + lum * 0.08
        elif blueness > 0.10:
            r *= 0.94
            g *= 0.97
            b *= 1.08
        return (clamp(r, 0.0, 255.0), clamp(g, 0.0, 255.0), clamp(b, 0.0, 255.0))

    # Ganymede: cool icy taupe crust, glacial slate-blue water, arctic blue-green boreal pine
    if warmth > 0.05 and greenness < 0.35:
        icy = (lum * 0.98, lum * 0.95, lum * 0.98)
        r, g, b = lerp_rgb((r, g, b), icy, clamp(warmth * 0.82))
    elif greenness >= 0.35:
        r *= 0.86
        g *= 1.02
        b = b * 1.18 + g * 0.10
    elif blueness > 0.10:
        r *= 0.90
        g *= 1.02
        b *= 1.14
    return (clamp(r, 0.0, 255.0), clamp(g, 0.0, 255.0), clamp(b, 0.0, 255.0))


def unwarp_ref_diamond(ref_im: Image.Image, col: int, row: int, size: int = 128) -> List[List[Tuple[float, float, float]]]:
    """Un-warp an isometric diamond interior from the reference sheet into a flat square patch."""
    cx, cy = ref_center(col, row)
    # Inset safely inside the 161.5x79.5 diamond so zero black border pixels leak in
    irx, iry = 148.0, 72.0
    w, h = ref_im.size
    px = ref_im.load()
    patch = [[(0.0, 0.0, 0.0)] * size for _ in range(size)]
    for iy in range(size):
        v = (iy + 0.5) / size
        for ix in range(size):
            u = (ix + 0.5) / size
            sx = cx + (u - v) * irx
            sy = cy + (u + v - 1.0) * iry
            patch[iy][ix] = bilinear_rgb(px, w, h, sx, sy)
    return patch


def synthesize_toroidal_256(
    patches: List[List[List[Tuple[float, float, float]]]],
    seed: int,
    planet: str,
    align_strength: float = 0.72,
    sharpen_pct: int = 95,
    allow_flip_y: bool = True,
) -> List[List[Tuple[int, int, int, int]]]:
    """Quilt overlapping real photographic patches into a strictly toroidal 256x256 RGBA grid."""
    psize = len(patches[0])
    # Compute per-patch mean RGB and softly align to group mean to prevent light/dark blotches
    means = []
    for p in patches:
        sr = sg = sb = 0.0
        cnt = psize * psize
        for row in p:
            for r, g, b in row:
                sr += r
                sg += g
                sb += b
        means.append((sr / cnt, sg / cnt, sb / cnt))
    gr = sum(m[0] for m in means) / len(means)
    gg = sum(m[1] for m in means) / len(means)
    gb = sum(m[2] for m in means) / len(means)

    aligned = []
    for idx, p in enumerate(patches):
        dr = (gr - means[idx][0]) * align_strength
        dg = (gg - means[idx][1]) * align_strength
        db = (gb - means[idx][2]) * align_strength
        ap = [
            [(clamp(r + dr, 0.0, 255.0), clamp(g + dg, 0.0, 255.0), clamp(b + db, 0.0, 255.0)) for (r, g, b) in row]
            for row in p
        ]
        aligned.append(ap)

    # Accumulate a 4x4 jittered toroidal grid of 116x116 overlapping crops across 256x256
    n = GRID_N
    acc_r = [[0.0] * n for _ in range(n)]
    acc_g = [[0.0] * n for _ in range(n)]
    acc_b = [[0.0] * n for _ in range(n)]
    acc_w = [[0.0] * n for _ in range(n)]

    crop_w = 116
    stride = 64  # 4 * 64 = 256; 52px generous overlap on all sides
    for gy in range(4):
        for gx in range(4):
            cell_id = gy * 4 + gx
            p_idx = int(hash2(gx, gy, seed + 17) * len(aligned)) % len(aligned)
            p = aligned[p_idx]
            flip_x = hash2(gx, gy, seed + 31) > 0.5
            flip_y = allow_flip_y and (hash2(gx, gy, seed + 47) > 0.5)
            ox = int(hash2(gx, gy, seed + 61) * (psize - crop_w))
            oy = int(hash2(gx, gy, seed + 79) * (psize - crop_w))
            jx = int((hash2(gx, gy, seed + 97) - 0.5) * 18.0)
            jy = int((hash2(gx, gy, seed + 113) - 0.5) * 18.0)
            base_x = (gx * stride + jx) % n
            base_y = (gy * stride + jy) % n

            for ly in range(crop_w):
                fv = ly / (crop_w - 1)
                sy = oy + (crop_w - 1 - ly if flip_y else ly)
                dy = (base_y + ly) % n
                for lx in range(crop_w):
                    fu = lx / (crop_w - 1)
                    d_edge = min(fu, 1.0 - fu, fv, 1.0 - fv)
                    # Organic wavy patch boundary prevents straight blending bands
                    wobble = (math.sin((fu * 3.0 + fv * 2.0 + cell_id * 0.7) * math.pi) * 0.04
                              + math.cos((fv * 4.0 - fu * 3.0 + cell_id * 1.1) * math.pi) * 0.03)
                    w = smoothstep(0.0, 0.34, d_edge + wobble)
                    if w <= 1e-4:
                        continue
                    w = w * w
                    sx = ox + (crop_w - 1 - lx if flip_x else lx)
                    dx = (base_x + lx) % n
                    r, g, b = p[sy][sx]
                    acc_r[dy][dx] += r * w
                    acc_g[dy][dx] += g * w
                    acc_b[dy][dx] += b * w
                    acc_w[dy][dx] += w

    # Convert to Pillow Image for crisp post-blend micro-sharpening, then color-grade
    im = Image.new("RGB", (n, n))
    px = im.load()
    for y in range(n):
        for x in range(n):
            w = max(acc_w[y][x], 1e-5)
            r, g, b = grade_rgb(acc_r[y][x] / w, acc_g[y][x] / w, acc_b[y][x] / w, planet)
            px[x, y] = (int(r), int(g), int(b))

    if sharpen_pct > 0:
        im = im.filter(ImageFilter.UnsharpMask(radius=0.8, percent=sharpen_pct, threshold=2))

    px2 = im.load()
    return [[(px2[x, y][0], px2[x, y][1], px2[x, y][2], 255) for x in range(n)] for y in range(n)]


def extract_beach_texture_64(ref_im: Image.Image, planet: str) -> List[List[Tuple[float, float, float]]]:
    """Build a gritty 64x64 toroidal Mars ochre-gravel beach texture from Ref Row 1 cols 0-3."""
    samples: List[Tuple[float, float, float]] = []
    w, h = ref_im.size
    px = ref_im.load()
    for col in (0, 1, 2, 3):
        cx, cy = ref_center(col, 1)
        for y in range(int(cy - 64), int(cy + 64), 2):
            for x in range(int(cx - 130), int(cx + 130), 2):
                if abs(x - cx) / 145.0 + abs(y - cy) / 70.0 > 0.92:
                    continue
                r, g, b = px[x, y]
                # Sandy/ochre Mars gravel beach pixels (warm ochre, not blue water, not green grass)
                if r > 92 and r > b + 24 and r > g + 8 and g > b + 10:
                    samples.append(grade_rgb(float(r), float(g), float(b), planet))
    if not samples:
        samples = [grade_rgb(148.0, 104.0, 72.0, planet)]

    # Sort by luminance so we can sample coherently via periodic fBm -> crisp gravel grain!
    samples.sort(key=lambda c: 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2])
    m = len(samples)
    grid = [[(0.0, 0.0, 0.0)] * 64 for _ in range(64)]
    for y in range(64):
        for x in range(64):
            u, v = x / 64.0, y / 64.0
            n1 = periodic_fbm(u, v, base_period=4, octaves=3, seed=911, domain_scale=1.0)
            n2 = periodic_fbm(u, v, base_period=16, octaves=2, seed=977, domain_scale=1.0)
            idx = int(clamp(n1 * 0.55 + n2 * 0.45, 0.02, 0.98) * (m - 1))
            grid[y][x] = samples[idx]
    return grid


SEAWALL_PALS: Dict[str, Dict] = {
    "mars": {
        "wall_lit": (118.0, 114.0, 108.0),
        "wall_lit_rib": (64.0, 62.0, 60.0),
        "wall_shd": (84.0, 84.0, 88.0),
        "wall_shd_rib": (46.0, 48.0, 52.0),
        "wall_coping": (142.0, 138.0, 132.0),
        "wall_rust": (96.0, 58.0, 38.0),
        "wall_foot": (24.0, 32.0, 38.0),
        "wall_earth": (76.0, 48.0, 32.0),
        "spray": (152.0, 174.0, 184.0),
        "wet_rim": (52.0, 34.0, 24.0),
    },
    "mercury": {
        "wall_lit": (116.0, 116.0, 120.0),
        "wall_lit_rib": (64.0, 66.0, 70.0),
        "wall_shd": (80.0, 82.0, 88.0),
        "wall_shd_rib": (44.0, 46.0, 52.0),
        "wall_coping": (142.0, 144.0, 148.0),
        "wall_rust": (70.0, 68.0, 72.0),
        "wall_foot": (22.0, 28.0, 36.0),
        "wall_earth": (62.0, 60.0, 64.0),
        "spray": (154.0, 174.0, 186.0),
        "wet_rim": (42.0, 42.0, 48.0),
    },
    "ganymede": {
        "wall_lit": (118.0, 120.0, 124.0),
        "wall_lit_rib": (66.0, 68.0, 72.0),
        "wall_shd": (82.0, 86.0, 94.0),
        "wall_shd_rib": (46.0, 50.0, 58.0),
        "wall_coping": (146.0, 148.0, 152.0),
        "wall_rust": (74.0, 72.0, 74.0),
        "wall_foot": (20.0, 30.0, 40.0),
        "wall_earth": (68.0, 64.0, 62.0),
        "spray": (162.0, 186.0, 200.0),
        "wet_rim": (46.0, 44.0, 50.0),
    },
}


def build_shallow_shelf_row(
    sheet: Image.Image,
    row_idx: int,
    shallow_rgba: List[List[Tuple[int, int, int, int]]],
    pal: Dict,
    dmask: List[List[bool]],
    seed: int,
) -> None:
    """Row 1 (dryMask on wet tiles): reference muted shallow slate-teal shelf + broken spray flecks."""
    n = GRID_N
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

                sx = int(((mask & 3) + cu) / 4.0 * n) % n
                sy = int((((mask >> 2) & 3) + cv) / 4.0 * n) % n
                sr, sg, sb, _ = shallow_rgba[sy][sx]
                col = (float(sr) * 1.10, float(sg) * 1.14, float(sb) * 1.12)
                alpha = af * 218.0

                # Subtle shadow occlusion directly beneath back-facing seawall/cliff edges
                d_back = 1.0
                if mask & 2:
                    d_back = min(d_back, cu)
                if mask & 8:
                    d_back = min(d_back, cv)
                if d_back < 0.16:
                    ao = 0.56 + 0.44 * (d_back / 0.16)
                    col = (col[0] * ao, col[1] * ao, col[2] * ao)

                # Sparse gritty surf flecks right along waterline
                if af > 0.72:
                    _, ed = periodic_worley(cu, cv, 14, pts_spray, 1.0)
                    grit = periodic_fbm(cu, cv, base_period=18, octaves=2, seed=seed + 547, domain_scale=1.0)
                    fleck = smoothstep(0.60, 0.86, grit * 0.7 + (1.0 - ed) * 0.4)
                    if fleck > 0.14:
                        st = fleck * smoothstep(0.72, 0.92, af) * 0.58
                        col = lerp_rgb(col, pal["spray"], st)
                        alpha = max(alpha, 195.0 + st * 48.0)

                px_out[x_off + px, y_off + py] = (
                    int(clamp(col[0], 0.0, 255.0)),
                    int(clamp(col[1], 0.0, 255.0)),
                    int(clamp(col[2], 0.0, 255.0)),
                    int(clamp(alpha, 0.0, 255.0)),
                )
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def build_wet_shore_row(
    sheet: Image.Image,
    row_idx: int,
    shallow_rgba: List[List[Tuple[int, int, int, int]]],
    beach_64: List[List[Tuple[float, float, float]]],
    pal: Dict,
    dmask: List[List[bool]],
    seed: int,
) -> None:
    """Row 2 (wetMask on wilderness dry tiles): gritty Mars ochre-gravel beach + damp rim + water lap."""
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
                dw = d + (warp - 0.5) * 0.17 * smoothstep(0.0, 0.10, d)

                bx = int(cu * 63) % 64
                by = int(cv * 63) % 64
                beach_col = beach_64[by][bx]

                if dw < 0.12:
                    # Shallow slate water tongue lapping organically onto gravel bank
                    t = smoothstep(0.0, 0.12, dw)
                    sx = int(((mask & 3) + cu) / 4.0 * n) % n
                    sy = int((((mask >> 2) & 3) + cv) / 4.0 * n) % n
                    sr, sg, sb, _ = shallow_rgba[sy][sx]
                    col = lerp_rgb((float(sr) * 1.08, float(sg) * 1.12, float(sb) * 1.10), pal["wet_rim"], t * 0.45)
                    if dw > 0.085 and pebble > 0.56:
                        col = lerp_rgb(col, pal["spray"], (pebble - 0.56) * 1.35)
                    alpha = 248.0 - t * 22.0
                elif dw < 0.18:
                    # Wet darkened gravel/silt rim right at the surf edge
                    t = smoothstep(0.12, 0.18, dw)
                    dark_beach = (beach_col[0] * 0.62, beach_col[1] * 0.60, beach_col[2] * 0.60)
                    col = lerp_rgb(dark_beach, beach_col, t * 0.85)
                    alpha = 236.0
                elif dw < 0.38:
                    # Real gritty Martian ochre-gravel beach matching Nano Banana Row 1
                    t = smoothstep(0.18, 0.38, dw)
                    # Add dark pebble flecks
                    if pebble < 0.24:
                        col = lerp_rgb(beach_col, pal["wet_rim"], (0.24 - pebble) * 2.2)
                    else:
                        col = beach_col
                    alpha = 228.0 - t * 48.0
                elif dw < 0.54:
                    # Soft gritty ochre gravel feathering naturally into meadow/rock
                    t = smoothstep(0.38, 0.54, dw)
                    col = lerp_rgb(beach_col, pal["wet_rim"], 0.18)
                    alpha = (1.0 - t) * 175.0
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
    """Row 4 (greenMask on non-green dry tiles): organic grass-over-cracked-earth encroachment edge."""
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
                cracks = periodic_fbm(cu, cv, base_period=14, octaves=2, seed=seed + 769, domain_scale=1.0)
                af = edge_blend_alpha(cu, cv, mask, fade=0.52, warp=warp * 0.72 + cracks * 0.28)
                alpha = int(clamp(af * 236.0, 0.0, 255.0))
                if alpha <= 0:
                    continue
                sx = int(((mask & 3) + cu) / 4.0 * n) % n
                sy = int((((mask >> 2) & 3) + cv) / 4.0 * n) % n
                r, g, b, _ = tundra_rgba[sy][sx]
                px_out[x_off + px, y_off + py] = (r, g, b, alpha)
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)


def _sample_seawall_uv(
    spx,
    sw: int,
    sh: int,
    col: int,
    row: int,
    u: float,
    v: float,
    mirror_h: bool = False,
) -> Tuple[float, float, float]:
    cx, cy = ref_center(col, row)
    a = (u - v)
    b = (u + v - 1.0)
    if mirror_h:
        a = -a
    sx = cx + a * REF_RX
    sy = cy + b * REF_RY
    return bilinear_rgb(spx, sw, sh, sx, sy)


def _is_ref_water(r: float, g: float, b: float) -> bool:
    return (b > r + 6.0) and (r < 92.0)


def build_seawall_row(
    sheet: Image.Image,
    row_idx: int,
    seawall_im: Image.Image,
    planet: str,
    dmask: List[List[bool]],
    seed: int,
) -> None:
    """Row 5 (coping deck on Dozed tiles) + Row 6 (vertical walls on water + diag inner corner caps).

    True 3D isometric split matching the island mockup:
      - Row 5 cols 1..15 (wetMask on Dozed tile): flat, uniform concrete coping deck + iron guardrails
        around ALL 4 water-facing edges (SE=1, NW=2, SW=4, NE=8), 100% level on the land diamond.
      - Row 6 cols 1..3 (drawn on WATER tile below/in front of Dozed tile): TRUE VERTICAL buttressed
        concrete retaining wall dropping straight down in screen Y (14px) from the shared diamond edge
        into the water (1 = NW(-1,0) is Dozed, 2 = NE(0,-1) is Dozed, 3 = both).
      - Row 6 cols 4..7 (drawn on Dozed tile for inner concave diagonal water neighbors): matching
        flat concrete corner cap filling the inside elbow (4=(+1,+1), 5=(-1,+1), 6=(+1,-1), 7=(-1,-1)).
    """
    del seawall_im
    y_deck = row_idx * CELL_H
    y_wall = (row_idx + 1) * CELL_H

    if planet == "mars":
        deck_hi = (150.0, 144.0, 134.0)
        deck_mid = (126.0, 120.0, 110.0)
        deck_seam = (58.0, 52.0, 46.0)
        wall_lit = (122.0, 116.0, 106.0)
        wall_lit_rib = (146.0, 138.0, 128.0)
        wall_lit_shd = (60.0, 56.0, 50.0)
        wall_shd = (86.0, 84.0, 82.0)
        wall_shd_rib = (108.0, 104.0, 98.0)
        wall_shd_dark = (40.0, 40.0, 40.0)
        pipe_col = (108.0, 104.0, 98.0)
        foot_col = (32.0, 42.0, 46.0)
        foam_col = (158.0, 180.0, 188.0)
        rail_col = (30.0, 30.0, 32.0)
        earth_lip = (64.0, 38.0, 24.0)
    elif planet == "mercury":
        deck_hi = (146.0, 148.0, 152.0)
        deck_mid = (120.0, 122.0, 128.0)
        deck_seam = (52.0, 54.0, 60.0)
        wall_lit = (118.0, 120.0, 126.0)
        wall_lit_rib = (142.0, 144.0, 150.0)
        wall_lit_shd = (54.0, 56.0, 62.0)
        wall_shd = (80.0, 84.0, 92.0)
        wall_shd_rib = (102.0, 106.0, 114.0)
        wall_shd_dark = (36.0, 38.0, 46.0)
        pipe_col = (104.0, 108.0, 116.0)
        foot_col = (26.0, 36.0, 44.0)
        foam_col = (162.0, 184.0, 196.0)
        rail_col = (28.0, 30.0, 36.0)
        earth_lip = (56.0, 54.0, 60.0)
    else:
        deck_hi = (152.0, 154.0, 158.0)
        deck_mid = (124.0, 128.0, 134.0)
        deck_seam = (52.0, 56.0, 64.0)
        wall_lit = (120.0, 124.0, 130.0)
        wall_lit_rib = (144.0, 148.0, 154.0)
        wall_lit_shd = (54.0, 58.0, 66.0)
        wall_shd = (82.0, 86.0, 94.0)
        wall_shd_rib = (104.0, 110.0, 118.0)
        wall_shd_dark = (36.0, 40.0, 48.0)
        pipe_col = (106.0, 112.0, 120.0)
        foot_col = (26.0, 38.0, 48.0)
        foam_col = (168.0, 194.0, 208.0)
        rail_col = (28.0, 32.0, 38.0)
        earth_lip = (60.0, 56.0, 54.0)

    deck_w = 0.145  # Identical uniform concrete walkway width on ALL 4 sides (SE, SW, NW, NE)
    wall_px = 14    # True vertical screen-space wall drop height on water tile (in pixels)

    def eval_deck(td: float, tangent: float, noise: float) -> Tuple[float, float, float, float]:
        # td in [0, 1]: 0 = outer water-side edge, 1 = inner land-side edge
        col = lerp_rgb(deck_hi, deck_mid, clamp(td * 0.65 + (noise - 0.5) * 0.24))
        joint = (tangent / 0.25) % 1.0
        if joint < 0.045:
            col = lerp_rgb(col, deck_seam, 0.55)
        if td < 0.14:
            col = lerp_rgb(deck_hi, (172.0, 168.0, 160.0) if planet == "mars" else (168.0, 172.0, 178.0), 0.36)
        elif td > 0.85:
            col = lerp_rgb(col, deck_seam, 0.72)
        if 0.12 <= td <= 0.32:
            post = ((tangent / 0.1666) % 1.0) < 0.18
            if post or (0.18 <= td <= 0.25):
                col = lerp_rgb(col, rail_col, 0.80 if post else 0.50)
        return (col[0], col[1], col[2], 255.0)

    # ---- Row 5: Uniform flat concrete coping deck on Dozed tiles ----
    for mask in range(16):
        if mask == 0:
            continue
        cell = Image.new("RGBA", (CELL_W, CELL_H), (0, 0, 0, 0))
        cpx = cell.load()
        for py in range(CELL_H):
            for px in range(CELL_W):
                if not dmask[py][px]:
                    continue
                u, v = screen_to_uv(px, py)
                cu, cv = clamp(u), clamp(v)
                noise = periodic_fbm(cu, cv, base_period=12, octaves=2, seed=seed + 911, domain_scale=1.0)

                d_se = (1.0 - cu) if (mask & 1) else 9.0
                d_nw = cu if (mask & 2) else 9.0
                d_sw = (1.0 - cv) if (mask & 4) else 9.0
                d_ne = cv if (mask & 8) else 9.0

                d_min = min(d_se, d_nw, d_sw, d_ne)
                if d_min >= deck_w:
                    # Subtle inner contact shadow right inside the coping curb
                    d_lip = d_min - deck_w
                    if d_lip < 0.055:
                        af = (1.0 - d_lip / 0.055) * 105.0
                        cpx[px, py] = (int(earth_lip[0] * 0.65), int(earth_lip[1] * 0.65), int(earth_lip[2] * 0.65), int(af))
                    continue

                if d_min == d_se:
                    rgba = eval_deck(d_se / deck_w, cv, noise)
                elif d_min == d_sw:
                    rgba = eval_deck(d_sw / deck_w, cu, noise)
                elif d_min == d_nw:
                    rgba = eval_deck(d_nw / deck_w, cv, noise)
                else:
                    rgba = eval_deck(d_ne / deck_w, cu, noise)

                # Clean corner cap where two perpendicular deck edges meet
                hits = sum(1 for d in (d_se, d_nw, d_sw, d_ne) if d < deck_w)
                if hits >= 2 and d_min > deck_w * 0.20:
                    c = lerp_rgb(deck_hi, deck_mid, (noise - 0.5) * 0.20 + 0.18)
                    rgba = (c[0], c[1], c[2], 255.0)
                cpx[px, py] = (int(rgba[0]), int(rgba[1]), int(rgba[2]), int(rgba[3]))

        sheet.paste(cell, (mask * CELL_W, y_deck))
        apply_rgb_edge_bleed(sheet, mask, row_idx, radius=4)

    # ---- Row 6 cols 1..3: TRUE VERTICAL retaining walls hanging down into the water tile ----
    def eval_vertical_wall(dy: int, tx: float, is_lit_face: bool, noise: float, grime: float) -> Tuple[int, int, int, int]:
        # dy = 0 is directly under the coping edge; dy = wall_px - 1 is the waterline
        base = wall_lit if is_lit_face else wall_shd
        rib = wall_lit_rib if is_lit_face else wall_shd_rib
        shd = wall_lit_shd if is_lit_face else wall_shd_dark

        if dy == 0:
            # Crisp dark overhang shadow line right underneath the concrete deck lip
            return (int(shd[0] * 0.72), int(shd[1] * 0.72), int(shd[2] * 0.72), 255)
        if dy >= wall_px - 2:
            # Dark wet waterline footing + subtle surf fleck
            t = (wall_px - 1 - dy) / 2.0
            col = lerp_rgb(foot_col, shd, t * 0.55)
            if dy == wall_px - 1 and noise > 0.54:
                col = lerp_rgb(col, foam_col, (noise - 0.54) * 1.45)
            return (int(col[0]), int(col[1]), int(col[2]), 255)

        rib_p = (tx * 6.0) % 1.0  # 6 crisp buttress piers per tile edge
        vh = dy / float(wall_px)
        if rib_p < 0.24:
            # Sloped concrete buttress pier standing proud of the wall bay
            if rib_p < 0.06:
                col = lerp_rgb(rib, base, 0.20 if is_lit_face else 0.50)
            elif rib_p > 0.18:
                col = lerp_rgb(shd, base, 0.30 if is_lit_face else 0.10)
            else:
                col = lerp_rgb(rib, base, 0.18 + vh * 0.26)
        else:
            # Recessed concrete bay + horizontal pipe/utility ledge mid-wall
            col = lerp_rgb(base, shd, vh * 0.38 + clamp((grime - 0.42) * 0.35))
            if dy in (6, 7):
                col = lerp_rgb(pipe_col, rib, 0.38 if dy == 6 else 0.05)
            elif dy == 8:
                col = lerp_rgb(col, shd, 0.62)

        grain = 0.90 + noise * 0.20
        return (int(clamp(col[0] * grain, 0, 255)), int(clamp(col[1] * grain, 0, 255)), int(clamp(col[2] * grain, 0, 255)), 255)

    for wmask in (1, 2, 3):
        cell = Image.new("RGBA", (CELL_W, CELL_H), (0, 0, 0, 0))
        cpx = cell.load()
        # NW edge (x in 0..63): water tile's left-top edge facing an upper-left Dozed tile (SE sunlit wall)
        if wmask & 1:
            for px in range(0, 64):
                tx = px / 63.0
                y_top = int(round(36.0 - tx * 27.5))
                for dy in range(wall_px):
                    py = y_top + dy
                    if 0 <= py < CELL_H:
                        n = periodic_fbm(tx, dy / float(wall_px), base_period=8, octaves=2, seed=seed + 1011, domain_scale=1.0)
                        g = periodic_fbm(tx, dy / float(wall_px), base_period=4, octaves=2, seed=seed + 1049, domain_scale=1.0)
                        cpx[px, py] = eval_vertical_wall(dy, tx, True, n, g)
        # NE edge (x in 64..127): water tile's right-top edge facing an upper-right Dozed tile (SW shadowed wall)
        if wmask & 2:
            for px in range(64, 128):
                tx = (px - 64) / 63.0
                y_top = int(round(8.5 + tx * 27.5))
                for dy in range(wall_px):
                    py = y_top + dy
                    if 0 <= py < CELL_H:
                        n = periodic_fbm(tx, dy / float(wall_px), base_period=8, octaves=2, seed=seed + 1091, domain_scale=1.0)
                        g = periodic_fbm(tx, dy / float(wall_px), base_period=4, octaves=2, seed=seed + 1123, domain_scale=1.0)
                        cpx[px, py] = eval_vertical_wall(dy, tx, False, n, g)
        # Crisp vertical corner pillar seam where NW and NE walls meet inside a water nook
        if wmask == 3:
            for dy in range(wall_px):
                py = 9 + dy
                if 0 <= py < CELL_H:
                    c = lerp_rgb(wall_lit_rib, wall_shd_rib, 0.5)
                    cpx[63, py] = (int(c[0]), int(c[1]), int(c[2]), 255)
                    cpx[64, py] = (int(wall_shd_dark[0] * 0.9), int(wall_shd_dark[1] * 0.9), int(wall_shd_dark[2] * 0.9), 255)

        sheet.paste(cell, (wmask * CELL_W, y_wall))
        apply_rgb_edge_bleed(sheet, wmask, row_idx + 1, radius=3)

    # ---- Row 6 cols 4..7: Flat concrete corner caps for diagonal-only inner elbows on Dozed tiles ----
    # 4: (+1,+1) S corner (u~1, v~1), 5: (-1,+1) W corner (u~0, v~1),
    # 6: (+1,-1) E corner (u~1, v~0), 7: (-1,-1) N corner (u~0, v~0)
    corner_specs = [
        (4, 1.0, 1.0),
        (5, 0.0, 1.0),
        (6, 1.0, 0.0),
        (7, 0.0, 0.0),
    ]
    for c_col, tu, tv in corner_specs:
        cell = Image.new("RGBA", (CELL_W, CELL_H), (0, 0, 0, 0))
        cpx = cell.load()
        for py in range(CELL_H):
            for px in range(CELL_W):
                if not dmask[py][px]:
                    continue
                u, v = screen_to_uv(px, py)
                cu, cv = clamp(u), clamp(v)
                du, dv = abs(cu - tu), abs(cv - tv)
                if du < deck_w and dv < deck_w:
                    n = periodic_fbm(cu, cv, base_period=12, octaves=2, seed=seed + 911, domain_scale=1.0)
                    col = lerp_rgb(deck_hi, deck_mid, max(du, dv) / deck_w * 0.55 + (n - 0.5) * 0.20)
                    if max(du, dv) > deck_w * 0.82:
                        col = lerp_rgb(col, deck_seam, 0.72)
                    cpx[px, py] = (int(col[0]), int(col[1]), int(col[2]), 255)
        sheet.paste(cell, (c_col * CELL_W, y_wall))
        apply_rgb_edge_bleed(sheet, c_col, row_idx + 1, radius=3)


def build_seawall_accents_sheet(seawall_im: Image.Image, planet: str, seed: int) -> Image.Image:
    """Build 768x80 (6x1 of 128x80) industrial waterfront accents for empty Dozed seawall tiles.

    Aligned with OPHD's 128x55 diamond at y in [25, 79] (drawn at position - {0, 16}):
      Slot 0 (SE mask==1): Sluice / floodgate               (Ref Row 3 Col 0)
      Slot 1 (SE mask==1): Drainage outfall culvert pipe    (Ref Row 3 Col 1)
      Slot 2 (SE mask==1): Foaming spillway discharge pipe  (Ref Row 3 Col 2)
      Slot 3 (SW mask==4): Waterfront pump house & pipe     (Ref Row 3 Col 5)
      Slot 4 (SW mask==4): Industrial pipeline + strobe     (Ref Row 0 Col 5)
      Slot 5 (SE+SW ==5):  Harbor watchtower corner bastion (Ref Row 5 Col 3)
    """
    sheet = Image.new("RGBA", (6 * 128, 80), (0, 0, 0, 0))
    sw, sh = seawall_im.size
    spx = seawall_im.load()
    ss_w, ss_h = 256, 160

    # (slot, ref_col, ref_row, shift_u, shift_v, keep_foam, edge_mode)
    specs = [
        (0, 0, 3, -0.34, 0.00, False, "se"),
        (1, 1, 3, -0.28, 0.00, False, "se"),
        (2, 2, 3, -0.20, 0.00, True,  "se"),
        (3, 5, 3,  0.00, -0.34, False, "sw"),
        (4, 5, 0,  0.00, -0.34, False, "sw"),
        (5, 3, 5, -0.34, -0.34, False, "corner"),
    ]

    for slot, rcol, rrow, sh_u, sh_v, keep_foam, mode in specs:
        cx_src, cy_src = ref_center(rcol, rrow)
        hi = Image.new("RGBA", (ss_w, ss_h), (0, 0, 0, 0))
        hpx = hi.load()

        for dy in range(ss_h):
            cy_d = (dy + 0.5) * 0.5
            b_d = (cy_d - 52.0) / 27.5
            for dx in range(ss_w):
                cx_d = (dx + 0.5) * 0.5
                a_d = (cx_d - 63.5) / 64.0
                u_d = 0.5 + 0.5 * (a_d + b_d)
                v_d = 0.5 + 0.5 * (b_d - a_d)

                # Never protrude past the front water-facing borders (painter's order safe!)
                if u_d > 1.005 or v_d > 1.005:
                    continue

                # Map destination (u_d, v_d) into source tile space shifted onto the outer edge
                su = u_d + sh_u
                sv = v_d + sh_v
                # Allow vertical protrusion above the wall (negative su/sv near upper structure)
                a_s = su - sv
                b_s = su + sv - 1.0
                sx = cx_src + a_s * REF_RX
                sy = cy_src + b_s * REF_RY
                if sx < cx_src - 164 or sx > cx_src + 164 or sy < cy_src - 108 or sy > cy_src + 84:
                    continue

                r, g, b = bilinear_rgb(spx, sw, sh, sx, sy)
                lum = max(r, g, b)
                if lum <= 14.0:
                    continue

                # Exclude flat dark blue lake water (keep white foam on Slot 2 & cool steel shadows on Slot 3!)
                is_foam = keep_foam and (min(r, g, b) > 125.0)
                is_accent_water = (b > r + 12.0) and (b >= g - 2.0) and (r < 72.0)
                if not is_foam and is_accent_water:
                    continue

                # Exclude flat warm red Martian earth / olive grass behind the wall so Dozed ground shows cleanly!
                is_earth = (r > b + 30.0) and (b < 68.0) and not is_foam
                is_grass = (g > b + 22.0) and (g > r - 6.0) and (b < 60.0)
                if is_earth or is_grass:
                    continue

                # Keep the accent cleanly localized to the seawall apron + vertical landmark structure
                af = 1.0
                if mode == "se":
                    af *= smoothstep(0.04, 0.14, v_d) * smoothstep(0.04, 0.14, 1.0 - v_d)
                    af *= smoothstep(0.20, 0.42, u_d)
                elif mode == "sw":
                    af *= smoothstep(0.04, 0.14, u_d) * smoothstep(0.04, 0.14, 1.0 - u_d)
                    af *= smoothstep(0.20, 0.42, v_d)
                else:
                    af *= smoothstep(0.04, 0.16, u_d) * smoothstep(0.04, 0.16, v_d)

                # Soft black-defringe on tall vertical silhouettes (sluice arch, strobe post, watchtower)
                if abs(a_s) + abs(b_s) > 0.98:
                    fa = smoothstep(14.0, 34.0, lum)
                    af *= fa
                    if af > 0.05:
                        inv = 1.0 / max(fa, 0.36)
                        r = min(255.0, r * inv)
                        g = min(255.0, g * inv)
                        b = min(255.0, b * inv)

                if af <= 0.02:
                    continue
                gr, gg, gb = grade_rgb(r, g, b, planet)
                hpx[dx, dy] = (int(gr), int(gg), int(gb), int(clamp(af * 255.0, 0.0, 255.0)))

        cell = hi.resize((128, 80), Image.Resampling.LANCZOS)
        rc, gc, bc, ac = cell.split()
        rgb_s = Image.merge("RGB", (rc, gc, bc)).filter(ImageFilter.UnsharpMask(radius=0.7, percent=95, threshold=2))
        r2, g2, b2 = rgb_s.split()
        sheet.alpha_composite(Image.merge("RGBA", (r2, g2, b2, ac)), (slot * 128, 0))

    return sheet


def build_canopy_props_sheet(ref_im: Image.Image, planet: str, seed: int) -> Image.Image:
    """Build 1024x80 (8x1 of 128x80) feathered reforestation canopies (0-5) + coastal rocks (6-7).

    In each 128x80 cell, OPHD's 128x55 diamond sits at y in [25, 79] (center (63.5, 52.0)),
    giving 25px of headroom at the top for conifer treetops extending over behind-tiles.
    """
    sheet = Image.new("RGBA", (8 * 128, 80), (0, 0, 0, 0))
    rw, rh = ref_im.size
    rpx = ref_im.load()

    # Render at 2x supersampling (256x160) then LANCZOS downsample to 128x80 for razor-sharp foliage
    ss_w, ss_h = 256, 160

    def extract_forest_slot(col: int) -> Image.Image:
        cx_src, cy_src = ref_center(col, 3)
        hi = Image.new("RGBA", (ss_w, ss_h), (0, 0, 0, 0))
        hpx = hi.load()
        # Slightly softer inward feather on early scrub stages so they melt invisibly onto meadow
        f_lo = 0.09 if col <= 1 else 0.05
        f_hi = 0.34 if col <= 1 else 0.24

        for dy in range(ss_h):
            # Map supersampled pixel to canonical 128x80 coordinate
            cy_d = (dy + 0.5) * 0.5
            b = (cy_d - 52.0) / 27.5
            sy = cy_src + b * REF_RY
            for dx in range(ss_w):
                cx_d = (dx + 0.5) * 0.5
                a = (cx_d - 63.5) / 64.0
                sx = cx_src + a * REF_RX

                r, g, b_ch = bilinear_rgb(rpx, rw, rh, sx, sy)
                lum = max(r, g, b_ch)
                d_norm = abs(a) + abs(b)

                if d_norm > 1.035:
                    # Only conifer treetops protruding well above the upper diamond border
                    if cy_d > 48.0 or lum <= 14.0 or g < r * 0.88:
                        continue
                    af = smoothstep(14.0, 32.0, lum)
                    # Un-premultiply dark JPEG black background so needle tips have zero black fringe
                    inv = 1.0 / max(af, 0.34)
                    r = min(255.0, r * inv)
                    g = min(255.0, g * inv)
                    b_ch = min(255.0, b_ch * inv)
                else:
                    u = 0.5 + 0.5 * (a + b)
                    v = 0.5 + 0.5 * (b - a)
                    edge_dist = min(u, 1.0 - u, v, 1.0 - v)
                    warp = periodic_fbm(clamp(u), clamp(v), base_period=5, octaves=2, seed=seed + col * 41, domain_scale=1.0)
                    ground_a = smoothstep(f_lo, f_hi, edge_dist + (warp - 0.5) * 0.08)

                    # Keep tall conifer crowns near upper diamond rim opaque while softly dissolving flat floor
                    af = ground_a
                    if col >= 2 and cy_d < 44.0 and (u < 0.24 or v < 0.24) and lum > 16.0:
                        # Conifer needles are darker & greener than bare ground/grass edge
                        if g >= r * 1.02 and lum < 84.0:
                            af = max(af, smoothstep(14.0, 28.0, lum))

                    if af <= 0.01:
                        continue
                    if edge_dist < 0.05 and lum < 36.0:
                        af *= smoothstep(12.0, 34.0, lum)
                        if af <= 0.01:
                            continue

                gr, gg, gb = grade_rgb(r, g, b_ch, planet)
                hpx[dx, dy] = (int(gr), int(gg), int(gb), int(clamp(af * 255.0, 0.0, 255.0)))

        cell = hi.resize((128, 80), Image.Resampling.LANCZOS)
        r_c, g_c, b_c, a_c = cell.split()
        rgb_s = Image.merge("RGB", (r_c, g_c, b_c)).filter(ImageFilter.UnsharpMask(radius=0.7, percent=85, threshold=2))
        r2, g2, b2 = rgb_s.split()
        return Image.merge("RGBA", (r2, g2, b2, a_c))

    def extract_coastal_rock_slot(col: int) -> Image.Image:
        cx_src, cy_src = ref_center(col, 1)
        hi = Image.new("RGBA", (ss_w, ss_h), (0, 0, 0, 0))
        hpx = hi.load()

        for dy in range(ss_h):
            cy_d = (dy + 0.5) * 0.5
            b = (cy_d - 52.0) / 27.5
            sy = cy_src + b * REF_RY
            for dx in range(ss_w):
                cx_d = (dx + 0.5) * 0.5
                a = (cx_d - 63.5) / 64.0
                sx = cx_src + a * REF_RX

                r, g, b_ch = bilinear_rgb(rpx, rw, rh, sx, sy)
                lum = max(r, g, b_ch)
                d_norm = abs(a) + abs(b)

                # Cut out blue lake water (where blue approaches/exceeds red)
                rock_keep = smoothstep(6.0, 26.0, r - b_ch)
                if rock_keep <= 0.01 or lum <= 14.0:
                    continue

                if d_norm > 1.04:
                    # Only tall jagged rock peaks rising visibly above the upper diamond edge
                    if cy_d > 48.0 or r < g + 10.0:
                        continue
                    af = smoothstep(16.0, 36.0, lum) * rock_keep
                    inv = 1.0 / max(af, 0.36)
                    r = min(255.0, r * inv)
                    g = min(255.0, g * inv)
                    b_ch = min(255.0, b_ch * inv)
                else:
                    u = 0.5 + 0.5 * (a + b)
                    v = 0.5 + 0.5 * (b - a)
                    edge_dist = min(u, 1.0 - u, v, 1.0 - v)
                    warp = periodic_fbm(clamp(u), clamp(v), base_period=5, octaves=2, seed=seed + col * 59, domain_scale=1.0)
                    ground_a = smoothstep(0.08, 0.28, edge_dist + (warp - 0.5) * 0.08)
                    af = ground_a * rock_keep
                    if af <= 0.01:
                        continue

                gr, gg, gb = grade_rgb(r, g, b_ch, planet)
                hpx[dx, dy] = (int(gr), int(gg), int(gb), int(clamp(af * 255.0, 0.0, 255.0)))

        cell = hi.resize((128, 80), Image.Resampling.LANCZOS)
        r_c, g_c, b_c, a_c = cell.split()
        rgb_s = Image.merge("RGB", (r_c, g_c, b_c)).filter(ImageFilter.UnsharpMask(radius=0.7, percent=95, threshold=2))
        r2, g2, b2 = rgb_s.split()
        return Image.merge("RGBA", (r2, g2, b2, a_c))

    for col in range(6):
        sheet.alpha_composite(extract_forest_slot(col), (col * 128, 0))
    for idx, col in enumerate((4, 5)):
        sheet.alpha_composite(extract_coastal_rock_slot(col), ((6 + idx) * 128, 0))

    return sheet


def build_planet_assets(
    ref_im: Image.Image,
    seawall_im: Image.Image,
    planet: str,
    seed: int,
) -> Tuple[Image.Image, Image.Image, Image.Image]:
    pal = SEAWALL_PALS[planet]
    dmask = extract_diamond_mask()
    sheet = Image.new("RGBA", (COLS * CELL_W, ROWS * CELL_H), (0, 0, 0, 0))

    # Synthesize strictly toroidal 256x256 source landscapes from actual Nano Banana reference diamonds
    water_patches = [unwarp_ref_diamond(ref_im, c, 0) for c in (2, 3, 5, 2, 3, 0)]
    shallow_patches = [unwarp_ref_diamond(ref_im, c, 0) for c in (0, 1)]
    meadow_patches = [unwarp_ref_diamond(ref_im, c, 2) for c in (0, 1, 2, 3, 4, 5)]

    water_rgba = synthesize_toroidal_256(water_patches, seed + 10, planet, align_strength=0.78, sharpen_pct=85, allow_flip_y=False)
    shallow_rgba = synthesize_toroidal_256(shallow_patches, seed + 50, planet, align_strength=0.80, sharpen_pct=70, allow_flip_y=False)
    tundra_rgba = synthesize_toroidal_256(meadow_patches, seed + 100, planet, align_strength=0.65, sharpen_pct=95)
    beach_64 = extract_beach_texture_64(ref_im, planet)

    slice_toroidal_row(sheet, 0, water_rgba, GRID_N, dmask)
    build_shallow_shelf_row(sheet, 1, shallow_rgba, pal, dmask, seed)
    build_wet_shore_row(sheet, 2, shallow_rgba, beach_64, pal, dmask, seed)
    slice_toroidal_row(sheet, 3, tundra_rgba, GRID_N, dmask)
    build_tundra_edge_row(sheet, 4, tundra_rgba, dmask, seed)
    build_seawall_row(sheet, 5, seawall_im, planet, dmask, seed)

    props_sheet = build_canopy_props_sheet(ref_im, planet, seed)
    accents_sheet = build_seawall_accents_sheet(seawall_im, planet, seed)
    return sheet, props_sheet, accents_sheet


def render_preview(preview_path: Path) -> None:
    """Render a 14x14 100%-scale Mars composite with real OPHD structures, seawalls, water, buoys & canopies."""
    base_sheet = Image.open(ASSETS / "tsets_hd" / "mars.png").convert("RGBA")
    tf_sheet = Image.open(ASSETS / "tsets_hd" / "terraform_mars.png").convert("RGBA")
    props_sheet = Image.open(ASSETS / "tsets_hd" / "terraform_props_mars.png").convert("RGBA")
    accents_sheet = Image.open(ASSETS / "tsets_hd" / "terraform_seawall_accents_mars.png").convert("RGBA")
    buoys_path = ASSETS / "tsets_hd" / "terraform_buoys.png"
    buoys_sheet = Image.open(buoys_path).convert("RGBA") if buoys_path.exists() else None

    terrain = [
        [2, 2, 1, 1, 1, 1, 1, 1, 1, 2, 2, 3, 2, 1],
        [2, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1],
        [1, 1, 1, 0, 0, 0, 0, 1, 1, 2, 2, 1, 1, 1],
        [1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2],
        [1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2],
        [1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
    ]
    wet = [
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0],
        [0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0],
        [1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0],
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

    # Pass 1: draw all terrain tiles + flat coping decks (zero vertical walls yet so water can't clip them)
    for y in range(n):
        for x in range(n):
            t = terrain[y][x]
            px = ox + (x - y) * (TILE_W // 2)
            py = oy + (x + y) * TILE_H // 2
            cc = ((y & 3) * 4) + (x & 3)

            if wet[y][x]:
                blit_cell(tf_sheet, cc, 0, px, py)
                dm = mask_for(x, y, lambda nx, ny: wet[ny][nx] == 0)
                if dm:
                    blit_cell(tf_sheet, dm, 1, px, py)
            else:
                blit_cell(base_sheet, cc, t, px, py)
                if t != 1:
                    m = mask_for(x, y, lambda nx, ny: terrain[ny][nx] == 1)
                    if m:
                        blit_cell(base_sheet, m, 10, px, py)
                if t == 1:
                    m = mask_for(x, y, lambda nx, ny: terrain[ny][nx] >= 2)
                    if m:
                        blit_cell(base_sheet, m, 11, px, py)

                if green[y][x]:
                    a = 0.96 if t == 1 else (0.78 if t == 2 else 0.48)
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
                if t == 0:
                    if x + 1 < n and y + 1 < n and wet[y + 1][x + 1]:
                        blit_cell(tf_sheet, 4, 6, px, py)
                    if x - 1 >= 0 and y + 1 < n and wet[y + 1][x - 1]:
                        blit_cell(tf_sheet, 5, 6, px, py)
                    if x + 1 < n and y - 1 >= 0 and wet[y - 1][x + 1]:
                        blit_cell(tf_sheet, 6, 6, px, py)
                    if x - 1 >= 0 and y - 1 >= 0 and wet[y - 1][x - 1]:
                        blit_cell(tf_sheet, 7, 6, px, py)

    # Pass 2: draw ALL true 3D vertical retaining walls AFTER water fills so adjacent water never clips them!
    for y in range(n):
        for x in range(n):
            if not wet[y][x]:
                continue
            vw = 0
            if x - 1 >= 0 and not wet[y][x - 1] and terrain[y][x - 1] == 0:
                vw |= 1
            if y - 1 >= 0 and not wet[y - 1][x] and terrain[y - 1][x] == 0:
                vw |= 2
            if vw:
                px = ox + (x - y) * (TILE_W // 2)
                py = oy + (x + y) * TILE_H // 2
                blit_cell(tf_sheet, vw, 6, px, py)

    # Pass 3: structures, harbor accents, buoys, and forest canopies
    for y in range(n):
        for x in range(n):
            t = terrain[y][x]
            px = ox + (x - y) * (TILE_W // 2)
            py = oy + (x + y) * TILE_H // 2
            if wet[y][x]:
                dm = mask_for(x, y, lambda nx, ny: wet[ny][nx] == 0)
                if not dm and buoys_sheet and (x, y) in ((3, 11), (6, 11), (1, 11)):
                    slot = 0 if (x + y) % 2 == 0 else 1
                    sprite = buoys_sheet.crop((slot * 64, 0, (slot + 1) * 64, 64))
                    canvas.alpha_composite(sprite, (px + 32, py + 4))
            else:
                wm = mask_for(x, y, lambda nx, ny: wet[ny][nx] == 1)
                if (x, y) in structures and structures[(x, y)].exists():
                    st = Image.open(structures[(x, y)]).convert("RGBA")
                    if st.width > 128:
                        st = st.crop((0, 0, 128, min(128, st.height)))
                    canvas.alpha_composite(st, (px, py - (st.height - 64)))
                elif t == 0 and wm:
                    accent = -1
                    if wm == 5:
                        accent = 5
                    elif wm == 4 and (x, y) == (5, 6):
                        accent = 4
                    elif wm == 4 and (x, y) == (2, 5):
                        accent = 3
                    if accent >= 0:
                        sp = accents_sheet.crop((accent * 128, 0, (accent + 1) * 128, 80))
                        canvas.alpha_composite(sp, (px, py - 16))
                elif t >= 1:
                    h = (x * 374761393 + y * 668265263) & 0xFFFFFFFF
                    roll = ((h ^ (h >> 13)) * 1274126177) % 100
                    slot = -1
                    if wm and roll < 45:
                        slot = 6 + (h & 1)
                    elif green[y][x] and t <= 2:
                        if (x + y) >= 16 and roll < 64:
                            slot = 4 + (h & 1)
                        elif (x + y) >= 12 and roll < 58:
                            slot = 2 + (h & 1)
                        elif roll < 48:
                            slot = 0 + (h & 1)
                    if slot >= 0:
                        sprite = props_sheet.crop((slot * 128, 0, (slot + 1) * 128, 80))
                        canvas.alpha_composite(sprite, (px, py - 16))

    preview_path.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(preview_path, "PNG", optimize=True)
    print(f"Preview saved: {preview_path} ({canvas.size})")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview", type=Path, default=None)
    args = parser.parse_args()

    ref_im = Image.open(REF_SHEET_PATH).convert("RGB")
    seawall_im = Image.open(SEAWALL_REF_PATH).convert("RGB")
    for planet, seed in (("mars", 17), ("mercury", 31), ("ganymede", 47)):
        atlas, props, accents = build_planet_assets(ref_im, seawall_im, planet, seed)
        out_a = ASSETS / "tsets_hd" / f"terraform_{planet}.png"
        out_p = ASSETS / "tsets_hd" / f"terraform_props_{planet}.png"
        out_s = ASSETS / "tsets_hd" / f"terraform_seawall_accents_{planet}.png"
        atlas.save(out_a, "PNG", optimize=True)
        props.save(out_p, "PNG", optimize=True)
        accents.save(out_s, "PNG", optimize=True)
        print(
            f"Saved {out_a.name} ({atlas.size}, {out_a.stat().st_size // 1024} KiB) + "
            f"{out_p.name} ({props.size}, {out_p.stat().st_size // 1024} KiB) + "
            f"{out_s.name} ({accents.size}, {out_s.stat().st_size // 1024} KiB)"
        )

    if args.preview is not None:
        render_preview(args.preview)


if __name__ == "__main__":
    main()
