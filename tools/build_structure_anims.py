#!/usr/bin/env python3
"""Build subtle multi-frame Tier 3 animated hero sprites for Comm Tower & Mine Facility.

Reads base frames from data/structures/ (never modifies data/ submodule) and writes:
  assets/structures/communications_tower_anim.png (1024x128, 8 frames)
  assets/structures/communications_tower.sprite
  assets/structures/mine_facility_anim.png        (768x128, 6 frames)
  assets/structures/mine_facility.sprite
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path

from PIL import Image, ImageDraw

REPO_ROOT = Path(__file__).resolve().parent.parent
DATA_STRUCT = REPO_ROOT / "data" / "structures"
OUT_STRUCT = REPO_ROOT / "assets" / "structures"


def build_comm_tower_anim() -> list[Image.Image]:
    base = Image.open(DATA_STRUCT / "communications_tower.png").convert("RGBA")
    frames: list[Image.Image] = []
    num_frames = 8
    w, h = base.size  # 128x128

    for fi in range(num_frames):
        phase = fi / num_frames
        frame = base.copy()
        overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(overlay)
        px = frame.load()

        # 1. Subtle green signal pulse climbing up the central helical coil (x=54..74, y=54..80)
        pulse_y = 80.0 - phase * 28.0
        for y in range(52, 82):
            dist = abs(y - pulse_y)
            if dist < 5.0:
                boost = (1.0 - dist / 5.0)
                for x in range(55, 74):
                    r, g, b, a = px[x, y]
                    if a > 120 and g > r + 15 and g > b + 15:
                        nr = min(255, int(r + 55 * boost))
                        ng = min(255, int(g + 85 * boost))
                        nb = min(255, int(b + 55 * boost))
                        px[x, y] = (nr, ng, nb, a)

        # 2. Pixel-masked specular scan strictly on the actual silver dish pixels
        for x0, x1, y0, y1 in ((51, 61, 73, 86), (66, 76, 76, 90)):
            sweep_x = x0 + phase * (x1 - x0)
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    r, g, b, a = px[x, y]
                    if a > 180 and r > 110 and abs(r - g) < 20 and abs(g - b) < 20:
                        dist = abs(x - sweep_x)
                        if dist < 3.0:
                            boost = (1.0 - dist / 3.0) * 42.0
                            px[x, y] = (
                                min(255, int(r + boost * 0.85)),
                                min(255, int(g + boost * 0.95)),
                                min(255, int(b + boost)),
                                a,
                            )

        # 3. Soft pulsing top red-orange beacon (around x=63, y=46)
        beacon = 0.5 + 0.5 * math.sin(phase * 2.0 * math.pi)
        halo_a = int(35 + beacon * 85)
        core_a = int(120 + beacon * 130)
        d.ellipse([59, 41, 68, 50], fill=(255, 92, 54, halo_a))
        d.ellipse([62, 44, 65, 47], fill=(255, 178, 120, core_a))

        # 4. Subtle cyan data blink on ground relay box (x=88..104, y=92..100)
        if fi in (1, 2, 5):
            d.rectangle([90 + (fi % 3) * 3, 94, 92 + (fi % 3) * 3, 96], fill=(140, 232, 255, 180))

        frame.alpha_composite(overlay)
        frames.append(frame)

    return frames


def build_mine_facility_anim() -> list[Image.Image]:
    base = Image.open(DATA_STRUCT / "mine_facility.png").convert("RGBA")
    frames: list[Image.Image] = []
    num_frames = 6
    w, h = base.size  # 128x128

    for fi in range(num_frames):
        phase = fi / num_frames
        frame = base.copy()
        overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(overlay)
        px = frame.load()

        # 1. Rising cyan energy extraction pulse up the central blue shaft (x=54..72, y=96..115)
        pulse_y = 115.0 - phase * 22.0
        for y in range(92, 116):
            dist = abs(y - pulse_y)
            if dist < 4.5:
                boost = 1.0 - dist / 4.5
                for x in range(54, 72):
                    r, g, b, a = px[x, y]
                    if a > 120 and b > r + 20:
                        px[x, y] = (
                            min(255, int(r + 80 * boost)),
                            min(255, int(g + 95 * boost)),
                            min(255, int(b + 100 * boost)),
                            a,
                        )

        # 2. Warm breathing amber-yellow cab window ring (y=80..86, x=52..76)
        breathe = 0.5 + 0.5 * math.sin(phase * 2.0 * math.pi)
        for y in range(79, 86):
            for x in range(52, 76):
                r, g, b, a = px[x, y]
                if a > 120 and r > 170 and g > 160 and b < 90:
                    gain = 0.88 + 0.24 * breathe
                    px[x, y] = (
                        min(255, int(r * gain)),
                        min(255, int(g * gain)),
                        min(255, int(b * gain)),
                        a,
                    )

        # 3. Chasing green gantry LED pips on the left hopper & deck
        hopper_pts = [(19, 98), (22, 100), (26, 98)]
        hx, hy = hopper_pts[fi % len(hopper_pts)]
        d.ellipse([hx - 1, hy - 1, hx + 1, hy + 1], fill=(160, 255, 160, 210))

        deck_pts = [(52, 92), (56, 93), (62, 95), (68, 93)]
        dx, dy = deck_pts[fi % len(deck_pts)]
        d.ellipse([dx - 1, dy - 1, dx + 1, dy + 1], fill=(130, 255, 170, 185))

        # 4. Subtle crimson strobe on tallest antenna tip (around x=60, y=52)
        if fi in (0, 1):
            a_halo = 95 if fi == 0 else 45
            a_core = 240 if fi == 0 else 130
            d.ellipse([58, 49, 63, 54], fill=(255, 72, 62, a_halo))
            d.ellipse([59, 50, 61, 52], fill=(255, 180, 160, a_core))

        frame.alpha_composite(overlay)
        frames.append(frame)

    return frames


def build_smelter_anim() -> list[Image.Image]:
    base = Image.open(DATA_STRUCT / "smelter.png").convert("RGBA")
    frames: list[Image.Image] = []
    num_frames = 6
    w, h = base.size  # 128x128

    for fi in range(num_frames):
        phase = fi / num_frames
        frame = base.copy()
        overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(overlay)
        px = frame.load()

        # 1. Pixel-accurate breathing glow on ALL molten furnace mouth & side-vent pixels
        for y in range(56, 114):
            for x in range(28, 102):
                r, g, b, a = px[x, y]
                if a <= 120:
                    continue
                # Warm red/orange furnace & side vents (staggered slightly across X for lifelike flicker)
                if r > 130 and r > b + 55:
                    local_phase = (phase + (x * 0.037)) % 1.0
                    flicker = 0.5 + 0.5 * math.sin(local_phase * 2.0 * math.pi)
                    gain = 0.80 + 0.36 * flicker
                    px[x, y] = (
                        min(255, int(r * gain + 18 * flicker)),
                        min(255, int(g * (0.76 + 0.48 * flicker) + 22 * flicker)),
                        min(255, int(b + 8 * flicker)),
                        a,
                    )
                # Subtle breathing pulse on lower blue-cyan vent lights
                elif b > 140 and b > r + 50:
                    bpulse = 0.5 + 0.5 * math.sin((phase + 0.25) * 2.0 * math.pi)
                    bgain = 0.82 + 0.32 * bpulse
                    px[x, y] = (
                        min(255, int(r * bgain + 16 * bpulse)),
                        min(255, int(g * bgain + 22 * bpulse)),
                        min(255, int(b * bgain)),
                        a,
                    )

        # 2. Delicate rounded translucent steam wisps rising from the twin smokestack tips
        for stack_x, stack_y, s_off in ((79, 58, 0.0), (87, 54, 0.5)):
            for p in range(2):
                u = (phase + s_off + p * 0.5) % 1.0
                wx = stack_x + math.sin(u * 4.2 + p) * 2.5 + u * 2.0
                wy = stack_y - 2.0 - u * 16.0
                alpha_outer = int((1.0 - u) * 34)
                alpha_inner = int((1.0 - u) * 52)
                rx = 2 + int(u * 3)
                ry = 1 + int(u * 2)
                d.ellipse([wx - rx, wy - ry, wx + rx, wy + ry], fill=(210, 200, 190, alpha_outer))
                d.ellipse([wx - 1, wy - 1, wx + 1, wy + 1], fill=(235, 224, 212, alpha_inner))

        frame.alpha_composite(overlay)
        frames.append(frame)

    return frames


def build_seed_smelter_anim() -> list[Image.Image]:
    base = Image.open(OUT_STRUCT / "seed_smelter.png").convert("RGBA")
    frames: list[Image.Image] = []
    num_frames = 6
    w, h = base.size  # 128x128

    for fi in range(num_frames):
        phase = fi / num_frames
        frame = base.copy()
        px = frame.load()

        # Pixel-accurate furnace glow & blue indicator pulse (zero rectangular overlays)
        for y in range(54, 114):
            for x in range(44, 102):
                r, g, b, a = px[x, y]
                if a <= 120:
                    continue
                if r > 130 and r > b + 55:
                    local_phase = (phase + (x * 0.043)) % 1.0
                    flicker = 0.5 + 0.5 * math.sin(local_phase * 2.0 * math.pi)
                    gain = 0.80 + 0.36 * flicker
                    px[x, y] = (
                        min(255, int(r * gain + 18 * flicker)),
                        min(255, int(g * (0.76 + 0.48 * flicker) + 22 * flicker)),
                        min(255, int(b + 8 * flicker)),
                        a,
                    )
                elif b > 140 and b > r + 50:
                    bpulse = 0.5 + 0.5 * math.sin((phase + 0.33) * 2.0 * math.pi)
                    bgain = 0.82 + 0.34 * bpulse
                    px[x, y] = (
                        min(255, int(r * bgain + 14 * bpulse)),
                        min(255, int(g * bgain + 22 * bpulse)),
                        min(255, int(b * bgain)),
                        a,
                    )

        frames.append(frame)

    return frames


def save_strip(frames: list[Image.Image], out_png: Path) -> None:
    strip = Image.new("RGBA", (len(frames) * 128, 128), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        strip.alpha_composite(f, (i * 128, 0))
    strip.save(out_png, "PNG", optimize=True)
    print(f"Saved {out_png} ({strip.size[0]}x{strip.size[1]}, {out_png.stat().st_size // 1024} KiB)")


def write_sprite_xml(out_xml: Path, sheet_name: str, num_frames: int, delay_ms: int, destroyed_x: int = 0) -> None:
    lines = [
        '<sprite version="0.99">',
        '\t<imagesheet id="construction" src="construction_01.png" />',
        f'\t<imagesheet id="main" src="{sheet_name}" />',
        '\t<imagesheet id="destroyed" src="destroyed.png" />',
        '',
        '\t<action name="construction">',
        '\t\t<frame sheetid="construction" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />',
        '\t</action>',
        '',
        '\t<action name="operational">',
    ]
    for i in range(num_frames):
        lines.append(
            f'\t\t<frame sheetid="main" delay="{delay_ms}" x="{i * 128}" y="0" width="128" height="128" anchorx="0" anchory="64" />'
        )
    lines += [
        '\t</action>',
        '',
        '\t<action name="destroyed">',
        f'\t\t<frame sheetid="destroyed" x="{destroyed_x}" y="0" width="128" height="128" anchorx="0" anchory="64" />',
        '\t</action>',
        '</sprite>',
        '',
    ]
    out_xml.write_text("\n".join(lines), encoding="utf-8")
    print(f"Saved {out_xml}")


def save_preview(
    comm_frames: list[Image.Image],
    mine_frames: list[Image.Image],
    smelter_frames: list[Image.Image],
    seed_smelter_frames: list[Image.Image],
    out_path: Path,
) -> None:
    cols = max(len(comm_frames), len(mine_frames), len(smelter_frames), len(seed_smelter_frames))
    sheet = Image.new("RGBA", (cols * 136 + 16, 620), (14, 20, 30, 255))
    d = ImageDraw.Draw(sheet)
    rows = [
        ("Comm Tower (8 frames @ 140ms)", (100, 210, 255, 255), comm_frames),
        ("Mine Facility (6 frames @ 160ms)", (100, 235, 165, 255), mine_frames),
        ("Smelter (6 frames @ 160ms)", (255, 168, 86, 255), smelter_frames),
        ("SEED Smelter (6 frames @ 170ms)", (255, 198, 108, 255), seed_smelter_frames),
    ]
    for ri, (label, col, frames) in enumerate(rows):
        y = 6 + ri * 152
        d.text((10, y), label, fill=col)
        for i, f in enumerate(frames):
            sheet.alpha_composite(f, (8 + i * 136, y + 18))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.convert("RGB").save(out_path, "PNG", optimize=True)
    print(f"Saved preview: {out_path}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview", type=Path, default=None)
    args = parser.parse_args()

    OUT_STRUCT.mkdir(parents=True, exist_ok=True)

    comm_frames = build_comm_tower_anim()
    save_strip(comm_frames, OUT_STRUCT / "communications_tower_anim.png")
    write_sprite_xml(OUT_STRUCT / "communications_tower.sprite", "communications_tower_anim.png", len(comm_frames), 140, 0)

    mine_frames = build_mine_facility_anim()
    save_strip(mine_frames, OUT_STRUCT / "mine_facility_anim.png")
    write_sprite_xml(OUT_STRUCT / "mine_facility.sprite", "mine_facility_anim.png", len(mine_frames), 160, 0)

    smelter_frames = build_smelter_anim()
    save_strip(smelter_frames, OUT_STRUCT / "smelter_anim.png")
    write_sprite_xml(OUT_STRUCT / "smelter.sprite", "smelter_anim.png", len(smelter_frames), 160, 256)

    seed_smelter_frames = build_seed_smelter_anim()
    save_strip(seed_smelter_frames, OUT_STRUCT / "seed_smelter_anim.png")
    write_sprite_xml(OUT_STRUCT / "seed_smelter.sprite", "seed_smelter_anim.png", len(seed_smelter_frames), 170, 256)

    if args.preview is not None:
        save_preview(comm_frames, mine_frames, smelter_frames, seed_smelter_frames, args.preview)


if __name__ == "__main__":
    main()
