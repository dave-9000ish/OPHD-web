#!/usr/bin/env python3
"""Manifest-driven 256x256 HD sprite pipeline for OutpostHD Blender assets.

Usage:
  python3 tools/blender/build_pipeline.py --status
  python3 tools/blender/build_pipeline.py --pack fusion_reactor agridome
  python3 tools/blender/build_pipeline.py --pack-ready
  python3 tools/blender/build_pipeline.py --compare fusion_reactor agridome --out /tmp/hd_compare.png
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent.parent
MANIFEST_PATH = SCRIPT_DIR / "manifest.json"
PACK_SCRIPT = REPO_ROOT / "tools" / "pack_sprite_sheet.py"
FRAMES_ROOT = REPO_ROOT / ".build" / "blender_frames"


def load_manifest() -> dict:
    return json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))


def sprite_frame_size(sprite_path: Path) -> tuple[int, int] | None:
    if not sprite_path.is_file():
        return None
    txt = sprite_path.read_text(encoding="utf-8", errors="replace")
    m_op = re.search(r'<action\s+name="operational">(.*?)</action>', txt, re.S)
    if not m_op:
        return None
    m_f = re.search(r'width="(\d+)"\s+height="(\d+)"', m_op.group(1))
    if not m_f:
        return None
    return int(m_f.group(1)), int(m_f.group(2))


def cmd_status(manifest: dict) -> int:
    target = manifest["target_frame_size"]
    entries = manifest["structures"]
    hd_done = 0
    scripts_ready = 0
    total_hd_kib = 0.0

    print(f"{'ID':24s} {'Mode':8s} {'F':>2s} {'Script':6s} {'Sprite':9s} {'Size':>8s}")
    print("-" * 64)
    for item in entries:
        sid = item["id"]
        has_script = (REPO_ROOT / item["script"]).is_file()
        if has_script:
            scripts_ready += 1
        sp_path = REPO_ROOT / item["sprite"]
        out_path = REPO_ROOT / item["output_png"]
        fs = sprite_frame_size(sp_path)
        if fs and fs[0] >= target:
            sp_str = f"{fs[0]}x{fs[1]} HD"
            hd_done += 1
            kib = out_path.stat().st_size / 1024 if out_path.is_file() else 0.0
            total_hd_kib += kib
            size_str = f"{kib:5.1f} KiB"
        elif fs:
            sp_str = f"{fs[0]}x{fs[1]} 1x"
            kib = out_path.stat().st_size / 1024 if out_path.is_file() else 0.0
            size_str = f"{kib:5.1f} KiB" if kib else "      -"
        else:
            sp_str = "legacy 1x"
            size_str = "      -"
        print(
            f"{sid:24s} {item['mode']:8s} {item['frames']:2d} "
            f"{'YES' if has_script else '-':6s} {sp_str:9s} {size_str:>9s}"
        )

    print("-" * 64)
    print(
        f"Summary: {hd_done}/{len(entries)} structures at {target}x{target} HD, "
        f"{scripts_ready}/{len(entries)} Blender scripts present, "
        f"HD sheets total {total_hd_kib:.1f} KiB ({total_hd_kib/1024:.2f} MiB)"
    )
    return 0


def pack_one(item: dict, frame_size: int) -> int:
    sid = item["id"]
    frames_dir = FRAMES_ROOT / sid
    if not frames_dir.is_dir():
        print(f"ERROR: missing rendered frames directory {frames_dir}", file=sys.stderr)
        return 1

    cmd = [
        sys.executable,
        str(PACK_SCRIPT),
        "--input",
        str(frames_dir),
        "--frames",
        str(item["frames"]),
        "--frame-size",
        str(frame_size),
        "--mode",
        item["mode"],
        "--output",
        str(REPO_ROOT / item["output_png"]),
        "--sprite",
        str(REPO_ROOT / item["sprite"]),
        "--no-align-frames",
        "--colors",
        str(item.get("colors", 256)),
        "--sharpen",
        str(min(0.55, float(item.get("sharpen", 0.55)))),
        "--alpha-floor",
        str(min(6, int(item.get("alpha_floor", 6)))),
        "--shadow-scale",
        str(item.get("shadow_scale", 0.74)),
        "--shadow-edge-fade",
        str(item.get("shadow_edge_fade", 22)),
        "--style",
        str(item.get("style", "bc3")),
        "--stabilize",
        str(item.get("stabilize", 0 if item["frames"] == 1 else 4)),
    ]
    if "delay" in item:
        cmd.extend(["--delay", str(item["delay"])])
    if "oneshot_action" in item:
        cmd.extend(["--oneshot-action", str(item["oneshot_action"])])

    res = subprocess.run(cmd)
    return res.returncode


def make_compare_sheet(items: list[dict], out_path: Path, frame_size: int) -> int:
    """Create a 3-column comparison sheet: Guide HD Ref | Legacy 128px (2x) | Blender 256px HD."""
    pad = 16
    label_h = 24
    cell = frame_size
    cols = 3
    row_h = cell + label_h + pad
    w = pad + cols * (cell + pad)
    h = pad + len(items) * row_h

    # Warm Mars soil backdrop matching OutpostHD surface palette
    bg = Image.new("RGBA", (w, h), (96, 52, 34, 255))
    draw = ImageDraw.Draw(bg)

    for row_idx, item in enumerate(items):
        y0 = pad + row_idx * row_h
        guide_rel = item.get("guide_ref")
        guide_path = (REPO_ROOT / guide_rel) if guide_rel else None
        ref_path = REPO_ROOT / item["reference"]
        new_path = REPO_ROOT / item["output_png"]

        titles = (
            f"{item['id']} | Guide HD Ref" if guide_path and guide_path.is_file() else f"{item['id']} | No Guide Ref",
            f"{item['id']} | Legacy 128px (2x)",
            f"{item['id']} | Blender {cell}px HD",
        )
        for c_idx, title in enumerate(titles):
            x0 = pad + c_idx * (cell + pad)
            if c_idx == 0:
                draw.rectangle([x0, y0, x0 + cell - 1, y0 + cell - 1], fill=(16, 22, 32, 255), outline=(48, 62, 82, 255))
            else:
                draw.rectangle([x0, y0, x0 + cell - 1, y0 + cell - 1], fill=(108, 58, 38, 255), outline=(64, 34, 22, 255))
                # Draw calibrated isometric ground diamond (64,73)-(128,100.5)-(64,128)-(0,100.5) scaled to cell
                s = cell / 128.0
                diamond = [
                    (x0 + 64 * s, y0 + 73 * s),
                    (x0 + 128 * s, y0 + 100.5 * s),
                    (x0 + 64 * s, y0 + 128 * s),
                    (x0 + 0 * s, y0 + 100.5 * s),
                ]
                draw.polygon(diamond, outline=(140, 82, 54, 255))
            draw.text((x0 + 4, y0 + cell + 4), title, fill=(240, 232, 220, 255))

        if guide_path and guide_path.is_file():
            gim = Image.open(guide_path).convert("RGBA")
            # Fit cleanly inside cell preserving aspect ratio (1:1 or slight upscale to fill comfortably)
            scale = min((cell - 12) / gim.width, (cell - 12) / gim.height)
            gw, gh = max(1, int(round(gim.width * scale))), max(1, int(round(gim.height * scale)))
            gim_s = gim.resize((gw, gh), Image.Resampling.LANCZOS)
            gx = pad + (cell - gw) // 2
            gy = y0 + (cell - gh) // 2
            bg.alpha_composite(gim_s, dest=(gx, gy))

        if ref_path.is_file():
            ref = Image.open(ref_path).convert("RGBA").crop((0, 0, 128, 128))
            ref_up = ref.resize((cell, cell), Image.Resampling.NEAREST)
            bg.alpha_composite(ref_up, dest=(pad + cell + pad, y0))

        if new_path.is_file():
            new_im = Image.open(new_path).convert("RGBA")
            fw = min(cell, new_im.width)
            fh = min(cell, new_im.height)
            frame0 = new_im.crop((0, 0, fw, fh))
            if (fw, fh) != (cell, cell):
                frame0 = frame0.resize((cell, cell), Image.Resampling.NEAREST)
            bg.alpha_composite(frame0, dest=(pad + 2 * (cell + pad), y0))

    out_path.parent.mkdir(parents=True, exist_ok=True)
    bg.convert("RGB").save(out_path, "PNG", optimize=True)
    print(f"Saved comparison sheet -> {out_path} ({w}x{h})")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="OutpostHD 256x256 Blender sprite pipeline manager.")
    parser.add_argument("--status", action="store_true", help="Show conversion progress across all structures.")
    parser.add_argument("--pack", nargs="+", metavar="ID", help="Pack rendered frames for specific structure IDs.")
    parser.add_argument("--pack-ready", action="store_true", help="Pack all structures with frames in .build/blender_frames/.")
    parser.add_argument("--compare", nargs="+", metavar="ID", help="Generate side-by-side comparison PNG.")
    parser.add_argument("--out", type=Path, default=None, help="Output path for --compare PNG.")
    args = parser.parse_args()

    manifest = load_manifest()
    by_id = {item["id"]: item for item in manifest["structures"]}
    frame_size = int(manifest["target_frame_size"])

    if args.status:
        return cmd_status(manifest)

    if args.pack:
        rc = 0
        for sid in args.pack:
            if sid not in by_id:
                print(f"ERROR: unknown structure id '{sid}'", file=sys.stderr)
                return 1
            rc |= pack_one(by_id[sid], frame_size)
        return rc

    if args.pack_ready:
        rc = 0
        for item in manifest["structures"]:
            if (FRAMES_ROOT / item["id"]).is_dir():
                rc |= pack_one(item, frame_size)
        return rc

    if args.compare:
        items = []
        for sid in args.compare:
            if sid not in by_id:
                print(f"ERROR: unknown structure id '{sid}'", file=sys.stderr)
                return 1
            items.append(by_id[sid])
        out_path = args.out or (REPO_ROOT / ".build" / "hd_compare.png")
        return make_compare_sheet(items, out_path, frame_size)

    parser.print_help()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
