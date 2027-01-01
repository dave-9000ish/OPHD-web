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
) -> tuple[float, int, int]:
    """Compute uniform scale and integer (dx, dy) destination offset inside 128x128."""
    fw, fh = frames[0].size
    ub = union_bbox(frames, thresh=12)
    f0_bb = alpha_bbox(frames[0], thresh=24) or ub

    if ref_path is not None and ref_path.is_file():
        ref = Image.open(ref_path).convert("RGBA")
        ref_bb = alpha_bbox(ref, thresh=24)
    else:
        ref_bb = None

    if ref_bb is not None:
        ref_w = ref_bb[2] - ref_bb[0]
        ref_h = ref_bb[3] - ref_bb[1]
        ref_cx = (ref_bb[0] + ref_bb[2]) / 2.0
        ref_bottom = float(ref_bb[3])

        f0_w = max(1, f0_bb[2] - f0_bb[0])
        f0_h = max(1, f0_bb[3] - f0_bb[1])
        scale = min(ref_w / f0_w, ref_h / f0_h)
        # Keep whole strip content inside 128x128 bounds
        max_scale_x = TILE_W / max(1, ub[2] - ub[0])
        max_scale_y = TILE_H / max(1, ub[3] - ub[1])
        scale = min(scale, max_scale_x, max_scale_y)

        f0_cx = (f0_bb[0] + f0_bb[2]) / 2.0
        f0_bottom = float(f0_bb[3])
        dx = round(ref_cx - f0_cx * scale)
        dy = round(ref_bottom - f0_bottom * scale)
    else:
        scale = min(TILE_W / fw, TILE_H / fh)
        dx = round((TILE_W - fw * scale) / 2.0)
        dy = round((TILE_H - fh * scale) / 2.0)

    # Clamp (dx, dy) so the union bounding box stays within [0, 128]
    sx0 = ub[0] * scale
    sy0 = ub[1] * scale
    sx1 = ub[2] * scale
    sy1 = ub[3] * scale
    if sx0 + dx < 0:
        dx = int(-sx0)
    if sx1 + dx > TILE_W:
        dx = int(TILE_W - sx1)
    if sy0 + dy < 0:
        dy = int(-sy0)
    if sy1 + dy > TILE_H:
        dy = int(TILE_H - sy1)

    return scale, dx, dy


def build_sprite_xml(
    sprite_path: Path,
    sheet_filename: str,
    num_frames: int,
    mode: str,
    oneshot_action: str,
    delay: int,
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

    out_cols = min(num_frames, 32)
    def frame_xy(i: int) -> tuple[int, int]:
        return (i % out_cols) * TILE_W, (i // out_cols) * TILE_H

    if mode == "looping":
        lines.append('\t<action name="operational">')
        for i in range(num_frames):
            fx, fy = frame_xy(i)
            lines.append(
                f'\t\t<frame sheetid="main" delay="{delay}" x="{fx}" y="{fy}" '
                f'width="{TILE_W}" height="{TILE_H}" anchorx="0" anchory="64" />'
            )
        lines.append("\t</action>")
    elif mode == "pingpong":
        order = list(range(num_frames)) + list(range(num_frames - 2, 0, -1))
        lines.append('\t<action name="operational">')
        for i in order:
            fx, fy = frame_xy(i)
            lines.append(
                f'\t\t<frame sheetid="main" delay="{delay}" x="{fx}" y="{fy}" '
                f'width="{TILE_W}" height="{TILE_H}" anchorx="0" anchory="64" />'
            )
        lines.append("\t</action>")
    else:
        lines.append('\t<action name="operational">')
        lines.append(
            f'\t\t<frame sheetid="main" x="0" y="0" width="{TILE_W}" height="{TILE_H}" anchorx="0" anchory="64" />'
        )
        lines.append("\t</action>")
        lines.append("")
        lines.append(f'\t<action name="{oneshot_action}">')
        for i in range(num_frames):
            fx, fy = frame_xy(i)
            lines.append(
                f'\t\t<frame sheetid="main" delay="{delay}" x="{fx}" y="{fy}" '
                f'width="{TILE_W}" height="{TILE_H}" anchorx="0" anchory="64" />'
            )
        # Final frame with no delay stops playback cleanly on the idle frame
        lines.append(
            f'\t\t<frame sheetid="main" x="0" y="0" width="{TILE_W}" height="{TILE_H}" anchorx="0" anchory="64" />'
        )
        lines.append("\t</action>")

    lines.extend(["", destroyed_action, "</sprite>", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description="Pack a horizontal RGBA strip into a 128x128 OutpostHD sprite sheet.")
    parser.add_argument("--input", required=True, type=Path, help="Input horizontal strip or grid sprite sheet PNG.")
    parser.add_argument("--frames", type=int, default=0, help="Number of frames (default: infer from grid or w/h).")
    parser.add_argument("--cols", type=int, default=0, help="Columns in input sheet (0 = infer).")
    parser.add_argument("--rows", type=int, default=1, help="Rows in input sheet (default: 1).")
    parser.add_argument("--reference", type=Path, default=None, help="Existing 128x128 PNG to match scale/alignment.")
    parser.add_argument("--output", required=True, type=Path, help="Output packed sprite sheet PNG.")
    parser.add_argument("--sprite", type=Path, default=None, help="Optional .sprite XML file to update/create.")
    parser.add_argument("--mode", choices=["looping", "pingpong", "oneshot"], default="looping")
    parser.add_argument("--oneshot-action", default="firing")
    parser.add_argument("--delay", type=int, default=150, help="Frame delay in milliseconds.")
    parser.add_argument("--colors", type=int, default=256, help="Quantize palette size (0 disables quantization).")
    parser.add_argument("--no-align-frames", action="store_true", help="Disable per-frame base registration to frame 0.")
    parser.add_argument("--stabilize", type=int, default=26, help="Lock pixels within 3x3 max delta <= threshold to frame 0 (0 disables).")
    parser.add_argument("--sharpen", type=float, default=0.0, help="Optional RGB-only unsharp mask strength after downscale (e.g. 0.9).")
    parser.add_argument("--alpha-floor", type=int, default=6, help="Minimum alpha kept after unpremultiply (default 6).")
    args = parser.parse_args()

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
        cols = round(w / ch)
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
    nframes = len(frames)

    scale, dx, dy = compute_transform(frames, args.reference)
    nw = max(1, round(cw * scale))
    nh = max(1, round(ch * scale))

    out_cols = min(nframes, 32)
    out_rows = (nframes + out_cols - 1) // out_cols
    strip = Image.new("RGBA", (TILE_W * out_cols, TILE_H * out_rows), (0, 0, 0, 0))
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
        canvas = Image.new("RGBA", (TILE_W, TILE_H), (0, 0, 0, 0))
        canvas.alpha_composite(clean, dest=(dx, dy))
        packed_frames.append(canvas)

    locked_pcts: list[float] = []
    if args.stabilize > 0 and nframes > 1:
        base_128 = packed_frames[0]
        for i in range(1, nframes):
            stab, pct = stabilize_frame(packed_frames[i], base_128, threshold=args.stabilize, blend_band=16)
            packed_frames[i] = stab
            locked_pcts.append(pct)

    for i, canvas in enumerate(packed_frames):
        strip.paste(canvas, ((i % out_cols) * TILE_W, (i // out_cols) * TILE_H))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    if args.colors > 0:
        out_im = strip.quantize(
            colors=args.colors,
            method=Image.Quantize.FASTOCTREE,
            dither=Image.Dither.NONE,
        )
        out_im.save(args.output, "PNG", optimize=True)
    else:
        strip.save(args.output, "PNG", optimize=True)

    in_kib = args.input.stat().st_size / 1024
    out_kib = args.output.stat().st_size / 1024
    nonzero_shifts = [(i, s) for i, s in enumerate(shifts) if s != (0, 0)]
    lock_info = f", stabilize={args.stabilize} (avg_lock={sum(locked_pcts)/len(locked_pcts):.1f}%)" if locked_pcts else ""
    shift_info = f", shifts={nonzero_shifts[:6]}" if nonzero_shifts else ""
    print(
        f"Packed {args.input.name} ({w}x{h}, {nframes}f, {in_kib:.0f} KiB) -> "
        f"{args.output} ({strip.width}x{strip.height}, scale={scale:.4f}, offset=({dx},{dy}), "
        f"colors={args.colors}{lock_info}{shift_info}, {out_kib:.1f} KiB)"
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
        )
        args.sprite.write_text(xml_text, encoding="utf-8")
        print(f"Updated sprite XML -> {args.sprite}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
