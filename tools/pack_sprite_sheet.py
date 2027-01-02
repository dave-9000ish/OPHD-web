#!/usr/bin/env python3
"""Pack a horizontal raw RGBA sprite strip into an OutpostHD 128x128 sprite sheet.

Supports:
  - Premultiplied-alpha LANCZOS downscaling (avoids grey halo ringing from non-zero
    RGB in transparent background pixels).
  - Reference-based uniform scale and (dx, dy) alignment derived from frame 0's
    foundation bottom-center, clamped so tall effects (plumes/missiles) never clip.
  - Optional FASTOCTREE quantization for compact web bundle sizes.
  - Updating/writing matching .sprite XML for looping or oneshot actions while
    preserving existing construction/destroyed definitions.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

from PIL import Image, ImageFilter

TILE_W = 128
TILE_H = 128


def premultiply(im: Image.Image) -> Image.Image:
    im = im.convert("RGBA")
    r, g, b, a = im.split()
    a_bytes = a.tobytes()

    def pm_band(band: Image.Image) -> Image.Image:
        src = band.tobytes()
        out = bytearray(len(src))
        for i, av in enumerate(a_bytes):
            if av == 0:
                out[i] = 0
            elif av == 255:
                out[i] = src[i]
            else:
                out[i] = (src[i] * av + 127) // 255
        return Image.frombytes("L", im.size, bytes(out))

    return Image.merge("RGBA", (pm_band(r), pm_band(g), pm_band(b), a))


def unpremultiply(im: Image.Image, alpha_floor: int = 6) -> Image.Image:
    im = im.convert("RGBA")
    r, g, b, a = im.split()
    a_in = a.tobytes()
    r_in = r.tobytes()
    g_in = g.tobytes()
    b_in = b.tobytes()
    n = len(a_in)
    r_out = bytearray(n)
    g_out = bytearray(n)
    b_out = bytearray(n)
    a_out = bytearray(n)
    for i in range(n):
        av = a_in[i]
        if av < alpha_floor:
            continue
        a_out[i] = av
        if av == 255:
            r_out[i] = r_in[i]
            g_out[i] = g_in[i]
            b_out[i] = b_in[i]
        else:
            rv = (r_in[i] * 255 + av // 2) // av
            gv = (g_in[i] * 255 + av // 2) // av
            bv = (b_in[i] * 255 + av // 2) // av
            r_out[i] = 255 if rv > 255 else rv
            g_out[i] = 255 if gv > 255 else gv
            b_out[i] = 255 if bv > 255 else bv
    return Image.merge(
        "RGBA",
        (
            Image.frombytes("L", im.size, bytes(r_out)),
            Image.frombytes("L", im.size, bytes(g_out)),
            Image.frombytes("L", im.size, bytes(b_out)),
            Image.frombytes("L", im.size, bytes(a_out)),
        ),
    )


def alpha_bbox(im: Image.Image, thresh: int = 24) -> tuple[int, int, int, int] | None:
    a = im.split()[3]
    mask = a.point(lambda v: 255 if v >= thresh else 0)
    return mask.getbbox()


def union_bbox(frames: list[Image.Image], thresh: int = 24) -> tuple[int, int, int, int]:
    x0, y0, x1, y1 = None, None, None, None
    for f in frames:
        bb = alpha_bbox(f, thresh)
        if not bb:
            continue
        x0 = bb[0] if x0 is None else min(x0, bb[0])
        y0 = bb[1] if y0 is None else min(y0, bb[1])
        x1 = bb[2] if x1 is None else max(x1, bb[2])
        y1 = bb[3] if y1 is None else max(y1, bb[3])
    if x0 is None:
        return (0, 0, frames[0].width, frames[0].height)
    return (x0, y0, x1, y1)


def shift_image(im: Image.Image, sx: int, sy: int) -> Image.Image:
    if sx == 0 and sy == 0:
        return im
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    out.paste(im, (sx, sy))
    return out


def align_frame_to_base(frame: Image.Image, base: Image.Image, max_shift: int = 12) -> tuple[int, int]:
    """Find integer (sx, sy) shifting frame onto base over the rigid lower 45%."""
    fw, fh = base.size
    # Sample a compact grid from the rigid lower 45% for fast, accurate registration
    scale = min(1.0, 256.0 / max(fw, fh))
    sw = max(1, round(fw * scale))
    sh = max(1, round(fh * scale))
    b_s = base.resize((sw, sh), Image.Resampling.BILINEAR)
    f_s = frame.resize((sw, sh), Image.Resampling.BILINEAR)
    bp = b_s.load()
    fp = f_s.load()
    y0 = int(sh * 0.55)
    ms = max(1, round(max_shift * scale))

    def score(dx: int, dy: int) -> float:
        tot = 0
        cnt = 0
        for y in range(y0, sh, 2):
            ny = y - dy
            if ny < 0 or ny >= sh:
                continue
            for x in range(0, sw, 2):
                nx = x - dx
                if nx < 0 or nx >= sw:
                    continue
                a = bp[x, y]
                b = fp[nx, ny]
                if a[3] < 24 and b[3] < 24:
                    continue
                tot += abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]) + abs(a[3] - b[3])
                cnt += 1
        return (tot / cnt) if cnt else 1e9

    best_s = score(0, 0)
    best_dx, best_dy = 0, 0
    for dy in range(-ms, ms + 1, 2):
        for dx in range(-ms, ms + 1, 2):
            sc = score(dx, dy)
            if sc < best_s:
                best_s, best_dx, best_dy = sc, dx, dy
    cx, cy = best_dx, best_dy
    for dy in range(cy - 1, cy + 2):
        for dx in range(cx - 1, cx + 2):
            if abs(dx) > ms or abs(dy) > ms:
                continue
            sc = score(dx, dy)
            if sc < best_s:
                best_s, best_dx, best_dy = sc, dx, dy

    return round(best_dx / scale), round(best_dy / scale)


def stabilize_frame(
    frame: Image.Image,
    base: Image.Image,
    threshold: int,
    blend_band: int = 16,
) -> tuple[Image.Image, float]:
    """Lock low-delta pixels (3x3 max neighborhood delta <= threshold) to base frame 0."""
    w, h = frame.size
    fp = list(frame.getdata())
    bp = list(base.getdata())
    d = [0] * (w * h)
    for i, (a, b) in enumerate(zip(fp, bp)):
        if a[3] == 0 and b[3] == 0:
            d[i] = 0
        else:
            d[i] = max(abs(a[0] - b[0]), abs(a[1] - b[1]), abs(a[2] - b[2]), abs(a[3] - b[3]))

    out = list(fp)
    opaque_cnt = 0
    locked_cnt = 0
    hi = threshold + blend_band
    for y in range(h):
        y_lo = 0 if y == 0 else y - 1
        y_hi = h - 1 if y == h - 1 else y + 1
        row_off = y * w
        for x in range(w):
            x_lo = 0 if x == 0 else x - 1
            x_hi = w - 1 if x == w - 1 else x + 1
            idx = row_off + x
            if fp[idx][3] > 0 or bp[idx][3] > 0:
                opaque_cnt += 1
            m = 0
            for yy in range(y_lo, y_hi + 1):
                ro = yy * w
                for xx in range(x_lo, x_hi + 1):
                    v = d[ro + xx]
                    if v > m:
                        m = v
            if m <= threshold:
                out[idx] = bp[idx]
                if fp[idx][3] > 0 or bp[idx][3] > 0:
                    locked_cnt += 1
            elif m < hi:
                t = (m - threshold) / blend_band
                inv = 1.0 - t
                a = bp[idx]
                b = fp[idx]
                out[idx] = (
                    round(a[0] * inv + b[0] * t),
                    round(a[1] * inv + b[1] * t),
                    round(a[2] * inv + b[2] * t),
                    round(a[3] * inv + b[3] * t),
                )
    res = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    res.putdata(out)
    pct = (locked_cnt * 100.0 / opaque_cnt) if opaque_cnt else 100.0
    return res, pct


def compute_transform(
    frames: list[Image.Image],
    ref_path: Path | None,
    tile_w: int = TILE_W,
    tile_h: int = TILE_H,
) -> tuple[float, int, int]:
    """Compute uniform scale and integer (dx, dy) destination offset inside tile_w x tile_h."""
    fw, fh = frames[0].size
    ub = union_bbox(frames, thresh=12)
    f0_bb = alpha_bbox(frames[0], thresh=24) or ub

    if ref_path is not None and ref_path.is_file():
        ref = Image.open(ref_path).convert("RGBA")
        ref_bb = alpha_bbox(ref, thresh=24)
        ref_scale_x = tile_w / max(1, ref.width)
        ref_scale_y = tile_h / max(1, ref.height)
    else:
        ref_bb = None
        ref_scale_x = 1.0
        ref_scale_y = 1.0

    if ref_bb is not None:
        ref_w = (ref_bb[2] - ref_bb[0]) * ref_scale_x
        ref_h = (ref_bb[3] - ref_bb[1]) * ref_scale_y
        ref_cx = ((ref_bb[0] + ref_bb[2]) / 2.0) * ref_scale_x
        ref_bottom = float(ref_bb[3]) * ref_scale_y

        f0_w = max(1, f0_bb[2] - f0_bb[0])
        f0_h = max(1, f0_bb[3] - f0_bb[1])
        scale = min(ref_w / f0_w, ref_h / f0_h)
        # Keep whole strip content inside tile_w x tile_h bounds
        max_scale_x = tile_w / max(1, ub[2] - ub[0])
        max_scale_y = tile_h / max(1, ub[3] - ub[1])
        scale = min(scale, max_scale_x, max_scale_y)

        f0_cx = (f0_bb[0] + f0_bb[2]) / 2.0
        f0_bottom = float(f0_bb[3])
        dx = round(ref_cx - f0_cx * scale)
        dy = round(ref_bottom - f0_bottom * scale)
    else:
        scale = min(tile_w / fw, tile_h / fh)
        dx = round((tile_w - fw * scale) / 2.0)
        dy = round((tile_h - fh * scale) / 2.0)

    # Clamp (dx, dy) so the union bounding box stays within [0, tile_w/tile_h]
    sx0 = ub[0] * scale
    sy0 = ub[1] * scale
    sx1 = ub[2] * scale
    sy1 = ub[3] * scale
    if sx0 + dx < 0:
        dx = int(-sx0)
    if sx1 + dx > tile_w:
        dx = int(tile_w - sx1)
    if sy0 + dy < 0:
        dy = int(-sy0)
    if sy1 + dy > tile_h:
        dy = int(tile_h - sy1)

    return scale, dx, dy


def build_sprite_xml(
    sprite_path: Path,
    sheet_filename: str,
    num_frames: int,
    mode: str,
    oneshot_action: str,
    delay: int,
    tile_w: int = TILE_W,
    tile_h: int = TILE_H,
    out_cols: int = 32,
) -> str:
    construction_sheet = "construction_01.png"
    destroyed_sheet = "destroyed.png"
    construction_action = (
        '\t<action name="construction">\n'
        '\t\t<frame sheetid="construction" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />\n'
        '\t</action>'
    )
    destroyed_action = (
        '\t<action name="destroyed">\n'
        '\t\t<frame sheetid="destroyed" x="256" y="0" width="128" height="128" anchorx="0" anchory="64" />\n'
        '\t</action>'
    )
    template_path = sprite_path
    if not template_path.is_file():
        fallback = sprite_path.parent.parent.parent / "data" / "structures" / sprite_path.name
        if not fallback.is_file():
            fallback = Path("data/structures") / sprite_path.name
        if fallback.is_file():
            template_path = fallback
    if template_path.is_file():
        old = template_path.read_text(encoding="utf-8")
        m_cs = re.search(r'<imagesheet[^>]*id="construction"[^>]*src="([^"]+)"', old)
        if m_cs:
            construction_sheet = m_cs.group(1)
        m_ds = re.search(r'<imagesheet[^>]*id="destroyed"[^>]*src="([^"]+)"', old)
        if m_ds:
            destroyed_sheet = m_ds.group(1)
        m_ca = re.search(r'(\s*<action[^>]*name="construction"[^>]*>.*?</action>)', old, re.S)
        if m_ca:
            construction_action = "\t" + m_ca.group(1).strip()
        m_da = re.search(r'(\s*<action[^>]*name="destroyed"[^>]*>.*?</action>)', old, re.S)
        if m_da:
            destroyed_action = "\t" + m_da.group(1).strip()

    lines = [
        '<sprite version="0.99">',
        f'\t<imagesheet id="construction" src="{construction_sheet}" />',
        f'\t<imagesheet id="main" src="{sheet_filename}" />',
        f'\t<imagesheet id="destroyed" src="{destroyed_sheet}" />',
        "",
        construction_action,
        "",
    ]

    anchor_y = tile_h // 2
    cols_eff = max(1, min(num_frames, out_cols))

    def frame_xy(i: int) -> tuple[int, int]:
        return (i % cols_eff) * tile_w, (i // cols_eff) * tile_h

    if mode == "static" or num_frames == 1:
        lines.append('\t<action name="operational">')
        lines.append(
            f'\t\t<frame sheetid="main" x="0" y="0" width="{tile_w}" height="{tile_h}" anchorx="0" anchory="{anchor_y}" />'
        )
        lines.append("\t</action>")
    elif mode == "looping":
        lines.append('\t<action name="operational">')
        for i in range(num_frames):
            fx, fy = frame_xy(i)
            lines.append(
                f'\t\t<frame sheetid="main" delay="{delay}" x="{fx}" y="{fy}" '
                f'width="{tile_w}" height="{tile_h}" anchorx="0" anchory="{anchor_y}" />'
            )
        lines.append("\t</action>")
    elif mode == "pingpong":
        order = list(range(num_frames)) + list(range(num_frames - 2, 0, -1))
        lines.append('\t<action name="operational">')
        for i in order:
            fx, fy = frame_xy(i)
            lines.append(
                f'\t\t<frame sheetid="main" delay="{delay}" x="{fx}" y="{fy}" '
                f'width="{tile_w}" height="{tile_h}" anchorx="0" anchory="{anchor_y}" />'
            )
        lines.append("\t</action>")
    else:
        lines.append('\t<action name="operational">')
        lines.append(
            f'\t\t<frame sheetid="main" x="0" y="0" width="{tile_w}" height="{tile_h}" anchorx="0" anchory="{anchor_y}" />'
        )
        lines.append("\t</action>")
        lines.append("")
        lines.append(f'\t<action name="{oneshot_action}">')
        for i in range(num_frames):
            fx, fy = frame_xy(i)
            lines.append(
                f'\t\t<frame sheetid="main" delay="{delay}" x="{fx}" y="{fy}" '
                f'width="{tile_w}" height="{tile_h}" anchorx="0" anchory="{anchor_y}" />'
            )
        # Final frame with no delay stops playback cleanly on the idle frame
        lines.append(
            f'\t\t<frame sheetid="main" x="0" y="0" width="{tile_w}" height="{tile_h}" anchorx="0" anchory="{anchor_y}" />'
        )
        lines.append("\t</action>")

    lines.extend(["", destroyed_action, "</sprite>", ""])
    return "\n".join(lines)


def refine_shadows(
    im: Image.Image,
    shadow_scale: float = 0.74,
    edge_fade_px: int = 22,
) -> Image.Image:
    """Tune Cycles ShadowCatcher alpha and gently feather shadows approaching sprite borders.

    Cycles ShadowCatcher pixels are near-black (max(R,G,B) <= 8) with alpha < 255.
    Scaling their alpha slightly keeps Mars soil grit visible inside cast shadows
    (matching legacy/Factorio grounding) and feathering near the tile border prevents
    hard vertical cutoffs on tall structures without touching opaque building geometry.
    """
    if shadow_scale >= 0.999 and edge_fade_px <= 0:
        return im
    im = im.convert("RGBA")
    w, h = im.size
    r_b, g_b, b_b, a_b = im.split()
    r_in = r_b.tobytes()
    g_in = g_b.tobytes()
    b_in = b_b.tobytes()
    a_in = a_b.tobytes()
    a_out = bytearray(a_in)

    fade = max(0, edge_fade_px)
    for y in range(h):
        row = y * w
        dy_edge = min(y, h - 1 - y)
        for x in range(w):
            i = row + x
            av = a_in[i]
            if av == 0 or av == 255:
                continue
            m = max(r_in[i], g_in[i], b_in[i])
            if m >= 18:
                continue
            # Smooth weight: 1.0 for pure shadow (m <= 8), ramping to 0.0 at m == 18
            w_sh = 1.0 if m <= 8 else (18 - m) / 10.0
            factor = 1.0 - w_sh * (1.0 - shadow_scale)
            if fade > 0:
                d_edge = min(x, w - 1 - x, dy_edge)
                if d_edge < fade:
                    t = d_edge / float(fade)
                    smooth = t * t * (3.0 - 2.0 * t)
                    factor *= 1.0 - w_sh * (1.0 - smooth)
            na = int(round(av * factor))
            a_out[i] = 0 if na < 0 else (255 if na > 255 else na)

    return Image.merge("RGBA", (r_b, g_b, b_b, Image.frombytes("L", (w, h), bytes(a_out))))


def check_border_clipping(frames: list[Image.Image]) -> tuple[tuple[int, int, int, int] | None, int]:
    """Return union opaque bbox and max alpha along the 1px outer border across all frames."""
    ub = union_bbox(frames, thresh=16)
    max_border = 0
    for f in frames:
        w, h = f.size
        a = f.split()[3]
        px = a.load()
        for x in range(w):
            max_border = max(max_border, px[x, 0], px[x, h - 1])
        for y in range(h):
            max_border = max(max_border, px[0, y], px[w - 1, y])
    return ub, max_border


def main() -> int:
    parser = argparse.ArgumentParser(description="Pack RGBA frames or strip into an OutpostHD 128x128 or 256x256 sprite sheet.")
    parser.add_argument("--input", required=True, type=Path, help="Input strip/grid PNG, single frame PNG, or directory of frame_*.png files.")
    parser.add_argument("--frames", type=int, default=0, help="Number of frames (default: infer from dir/grid/w/h).")
    parser.add_argument("--cols", type=int, default=0, help="Columns in input sheet (0 = infer).")
    parser.add_argument("--rows", type=int, default=1, help="Rows in input sheet (default: 1).")
    parser.add_argument("--frame-size", type=int, default=128, help="Output frame width/height in pixels (128 or 256).")
    parser.add_argument("--out-cols", type=int, default=0, help="Columns in output sheet (0 = auto: 4 for >=256px, 32 for 128px).")
    parser.add_argument("--reference", type=Path, default=None, help="Existing PNG to match scale/alignment.")
    parser.add_argument("--output", required=True, type=Path, help="Output packed sprite sheet PNG.")
    parser.add_argument("--sprite", type=Path, default=None, help="Optional .sprite XML file to update/create.")
    parser.add_argument("--mode", choices=["looping", "pingpong", "oneshot", "static"], default="looping")
    parser.add_argument("--oneshot-action", default="firing")
    parser.add_argument("--delay", type=int, default=150, help="Frame delay in milliseconds.")
    parser.add_argument("--colors", type=int, default=256, help="Quantize palette size (0 disables quantization).")
    parser.add_argument("--no-align-frames", action="store_true", help="Disable per-frame base registration to frame 0.")
    parser.add_argument("--stabilize", type=int, default=26, help="Lock pixels within 3x3 max delta <= threshold to frame 0 (0 disables).")
    parser.add_argument("--sharpen", type=float, default=0.0, help="Optional RGB-only unsharp mask strength after downscale (e.g. 0.9).")
    parser.add_argument("--alpha-floor", type=int, default=6, help="Minimum alpha kept after unpremultiply (default 6).")
    parser.add_argument("--shadow-scale", type=float, default=1.0, help="Scale alpha of Cycles ShadowCatcher pixels (e.g. 0.74).")
    parser.add_argument("--shadow-edge-fade", type=int, default=0, help="Feather shadow pixels within N px of sprite borders (e.g. 22).")
    parser.add_argument("--style", choices=["clean", "bc3"], default="clean", help="Optional post-render style pass (default: clean).")
    args = parser.parse_args()

    bc3_mod = None
    if args.style == "bc3":
        blender_dir = Path(__file__).resolve().parent / "blender"
        if str(blender_dir) not in sys.path:
            sys.path.insert(0, str(blender_dir))
        import bc3_style as bc3_mod  # type: ignore

    tile_w = args.frame_size
    tile_h = args.frame_size

    if args.input.is_dir():
        frame_files = sorted(args.input.glob("frame_*.png"))
        if not frame_files:
            frame_files = sorted(args.input.glob("*.png"))
        if not frame_files:
            print(f"ERROR: no PNG files found in {args.input}", file=sys.stderr)
            return 1
        if 0 < args.frames < len(frame_files):
            frame_files = frame_files[: args.frames]
        frames = [Image.open(p).convert("RGBA") for p in frame_files]
        cw, ch = frames[0].size
        w, h = cw * len(frames), ch
        in_kib = sum(p.stat().st_size for p in frame_files) / 1024
    else:
        src = Image.open(args.input).convert("RGBA")
        w, h = src.size
        rows = args.rows
        if rows <= 0 or h % rows != 0:
            print(f"ERROR: height {h} is not evenly divisible by rows={rows}", file=sys.stderr)
            return 1
        ch = h // rows
        if args.cols > 0:
            cols = args.cols
        elif args.frames > 0 and args.frames % rows == 0:
            cols = args.frames // rows
        else:
            cols = max(1, round(w / ch))
        if cols <= 0 or w % cols != 0:
            print(f"ERROR: width {w} is not evenly divisible by cols={cols}", file=sys.stderr)
            return 1
        cw = w // cols
        frames = [
            src.crop((c * cw, r * ch, (c + 1) * cw, (r + 1) * ch))
            for r in range(rows)
            for c in range(cols)
        ]
        if 0 < args.frames < len(frames):
            frames = frames[: args.frames]
        in_kib = args.input.stat().st_size / 1024

    nframes = len(frames)
    scale, dx, dy = compute_transform(frames, args.reference, tile_w=tile_w, tile_h=tile_h)
    nw = max(1, round(cw * scale))
    nh = max(1, round(ch * scale))

    default_out_cols = 4 if tile_w >= 256 else 32
    out_cols = min(nframes, args.out_cols if args.out_cols > 0 else default_out_cols)
    out_rows = (nframes + out_cols - 1) // out_cols
    strip = Image.new("RGBA", (tile_w * out_cols, tile_h * out_rows), (0, 0, 0, 0))
    shifts: list[tuple[int, int]] = [(0, 0)]
    packed_frames: list[Image.Image] = []
    base_raw = frames[0]
    for i, frame in enumerate(frames):
        if i > 0 and not args.no_align_frames:
            sx, sy = align_frame_to_base(frame, base_raw, max_shift=12)
            shifts.append((sx, sy))
            frame = shift_image(frame, sx, sy)
        pm = premultiply(frame)
        resized = pm.resize((nw, nh), Image.Resampling.LANCZOS)
        clean = unpremultiply(resized, alpha_floor=args.alpha_floor)
        if args.sharpen > 0.0:
            r, g, b, a = clean.split()
            rgb_sharp = Image.merge("RGB", (r, g, b)).filter(
                ImageFilter.UnsharpMask(radius=0.8, percent=round(args.sharpen * 100), threshold=3)
            )
            sr, sg, sb = rgb_sharp.split()
            clean = Image.merge("RGBA", (sr, sg, sb, a))
        canvas = Image.new("RGBA", (tile_w, tile_h), (0, 0, 0, 0))
        canvas.alpha_composite(clean, dest=(dx, dy))
        if args.shadow_scale < 0.999 or args.shadow_edge_fade > 0:
            canvas = refine_shadows(
                canvas,
                shadow_scale=args.shadow_scale,
                edge_fade_px=args.shadow_edge_fade,
            )
        if bc3_mod is not None:
            canvas = bc3_mod.stylize_bc3_frame(canvas)
        packed_frames.append(canvas)

    locked_pcts: list[float] = []
    if args.stabilize > 0 and nframes > 1:
        base_out = packed_frames[0]
        for i in range(1, nframes):
            stab, pct = stabilize_frame(packed_frames[i], base_out, threshold=args.stabilize, blend_band=16)
            packed_frames[i] = stab
            locked_pcts.append(pct)

    ub_out, max_border = check_border_clipping(packed_frames)

    for i, canvas in enumerate(packed_frames):
        strip.paste(canvas, ((i % out_cols) * tile_w, (i // out_cols) * tile_h))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    if bc3_mod is not None:
        bc3_mod.save_bc3_indexed_png(strip, args.output, opaque_colors=128)
    elif args.colors > 0:
        out_im = strip.quantize(
            colors=args.colors,
            method=Image.Quantize.FASTOCTREE,
            dither=Image.Dither.NONE,
        )
        out_im.save(args.output, "PNG", optimize=True)
    else:
        strip.save(args.output, "PNG", optimize=True)

    out_kib = args.output.stat().st_size / 1024
    nonzero_shifts = [(i, s) for i, s in enumerate(shifts) if s != (0, 0)]
    lock_info = f", stabilize={args.stabilize} (avg_lock={sum(locked_pcts)/len(locked_pcts):.1f}%)" if locked_pcts else ""
    shift_info = f", shifts={nonzero_shifts[:6]}" if nonzero_shifts else ""
    clip_info = f", bounds=x[{ub_out[0]}..{ub_out[2]}] y[{ub_out[1]}..{ub_out[3]}] border_a={max_border}" if ub_out else ""
    print(
        f"Packed {args.input.name} ({nframes}f @ {cw}x{ch}, {in_kib:.0f} KiB) -> "
        f"{args.output} ({strip.width}x{strip.height} [{out_cols}x{out_rows} of {tile_w}x{tile_h}], "
        f"scale={scale:.4f}, offset=({dx},{dy}), colors={args.colors}{lock_info}{shift_info}{clip_info}, {out_kib:.1f} KiB)"
    )

    if args.sprite is not None:
        args.sprite.parent.mkdir(parents=True, exist_ok=True)
        xml_text = build_sprite_xml(
            args.sprite,
            args.output.name,
            nframes,
            args.mode,
            args.oneshot_action,
            args.delay,
            tile_w=tile_w,
            tile_h=tile_h,
            out_cols=out_cols,
        )
        args.sprite.write_text(xml_text, encoding="utf-8")
        print(f"Updated sprite XML -> {args.sprite}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
