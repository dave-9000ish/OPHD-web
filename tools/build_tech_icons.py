#!/usr/bin/env python3
"""Slice, normalize, and frame custom hard-sci-fi tech icons into compact atlases.

Outputs:
  assets/ui/tech_categories.png   (384x64,  6x1 of 64x64)
  assets/ui/tech_topics.png       (1024x1024, 8x8 of 128x128)
  assets/ui/tech_topics_mini.png  (288x288,   8x8 of 36x36)

Also writes a labeled contact sheet to --contact-sheet if provided.
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path
from typing import Sequence

from PIL import Image, ImageDraw, ImageFont

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = REPO_ROOT / "assets" / "ui"

# Canonical alphabetical order matching ResearchReport::mCategoryPanels
CATEGORIES: list[tuple[str, tuple[int, int, int]]] = [
    ("Astronomy", (110, 165, 255)),
    ("Computer Science & Engineering", (64, 204, 236)),
    ("Health and Wellness", (78, 224, 152)),
    ("Material Science", (246, 162, 68)),
    ("Physics", (168, 134, 255)),
    ("Planetary Science", (236, 202, 86)),
]

CAT_ACCENT: dict[str, tuple[int, int, int]] = dict(CATEGORIES)

# Canonical 59 tech IDs mapped to atlas slots 0..58 (MUST match topicAtlasIndex in ResearchReport.cpp)
CANONICAL_TECHS: list[tuple[int, str, str]] = [
    # Physics (0..7)
    (1000, "Physics", "Communications"),
    (1010, "Physics", "Signal Processing"),
    (1020, "Physics", "Radio Amplification"),
    (1030, "Physics", "Transponder Arrays"),
    (1100, "Physics", "Theoretical Physics"),
    (1110, "Physics", "Superconductivity"),
    (1120, "Physics", "Plasma Containment"),
    (1130, "Physics", "Fusion Reactor"),
    # Astronomy (8..15)
    (6000, "Astronomy", "Astrophysics"),
    (6010, "Astronomy", "Solar Physics"),
    (6020, "Astronomy", "Solar Storm Pred."),
    (6100, "Astronomy", "Basic Astronomy"),
    (6110, "Astronomy", "Celestial Mechanics"),
    (6120, "Astronomy", "Orbital Mechanics"),
    (6130, "Astronomy", "Mass Driver Systems"),
    (6140, "Astronomy", "Orbital Colony Arch"),
    # Material Science (16..28)
    (3000, "Material Science", "Plasma Physics"),
    (3010, "Material Science", "Industrial Plasma"),
    (3020, "Material Science", "Plasma Processing"),
    (3030, "Material Science", "Plasma Etching"),
    (3040, "Material Science", "Plasma Spray"),
    (3050, "Material Science", "Plasma Gasification"),
    (3060, "Material Science", "Plasma Oxidation"),
    (3070, "Material Science", "Plasma Polymer."),
    (3200, "Material Science", "Metallurgy 1"),
    (3210, "Material Science", "Adv. Materials"),
    (3220, "Material Science", "Mineral Processing"),
    (3230, "Material Science", "Smelter Mark II"),
    (3300, "Material Science", "Photovoltaic Cells"),
    # Planetary Science (29..30)
    (4000, "Planetary Science", "Geology"),
    (4010, "Planetary Science", "Mineralogy"),
    # Health and Wellness (31..38)
    (7010, "Health and Wellness", "Epidemiology"),
    (7020, "Health and Wellness", "Nano-Immunology"),
    (7030, "Health and Wellness", "Env. Psychology"),
    (7040, "Health and Wellness", "Cent. Pediatrics"),
    (7050, "Health and Wellness", "Embryology"),
    (7060, "Health and Wellness", "Offspring Enhance."),
    (7070, "Health and Wellness", "Pharmacology"),
    (8011, "Health and Wellness", "Auto Diagnostics"),
    # Computer Science & Engineering (39..58)
    (5000, "Computer Science & Engineering", "Xeno Electronics"),
    (5001, "Computer Science & Engineering", "Systems Analysis"),
    (5002, "Computer Science & Engineering", "Predictive Maint."),
    (5003, "Computer Science & Engineering", "Efficiency Eng."),
    (5004, "Computer Science & Engineering", "Researcher Optim."),
    (5005, "Computer Science & Engineering", "Admin Facility"),
    (5010, "Computer Science & Engineering", "3D Printed Circuits"),
    (5020, "Computer Science & Engineering", "Nanocircuitry"),
    (5030, "Computer Science & Engineering", "Molecular Electr."),
    (5040, "Computer Science & Engineering", "Self-Repair Circ."),
    (5050, "Computer Science & Engineering", "Robot Power Refit"),
    (5055, "Computer Science & Engineering", "Adv. Comp Guidance"),
    (5060, "Computer Science & Engineering", "Legged Robots"),
    (5069, "Computer Science & Engineering", "Artificial Gen. AI"),
    (5070, "Computer Science & Engineering", "Humanoid Workers"),
    (5080, "Computer Science & Engineering", "Virtual Assistants"),
    (5081, "Computer Science & Engineering", "Expert Systems"),
    (5082, "Computer Science & Engineering", "Cyber Teleop."),
    (5083, "Computer Science & Engineering", "Robot Image Proc."),
    (5084, "Computer Science & Engineering", "Auto Surveyor"),
    # Expansion slots (59..60)
    (3055, "Material Science", "Waste Reclamation"),
    (4020, "Planetary Science", "Deep Core Mining"),
]


def slice_grid(sheet_path: Path, cols: int, rows: int, inner_margin: float = 0.03) -> list[Image.Image]:
    im = Image.open(sheet_path).convert("RGBA")
    w, h = im.size
    cw = w / cols
    ch = h / rows
    cells: list[Image.Image] = []
    for r in range(rows):
        for c in range(cols):
            x0 = int(round((c + inner_margin) * cw))
            y0 = int(round((r + inner_margin) * ch))
            x1 = int(round((c + 1 - inner_margin) * cw))
            y1 = int(round((r + 1 - inner_margin) * ch))
            cells.append(im.crop((x0, y0, x1, y1)))
    return cells


def extract_emblem(cell: Image.Image) -> Image.Image:
    """Detect non-background emblem bbox and create soft-alpha foreground cutout."""
    rgba = cell.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()

    # Estimate background color from cell corner strips
    rs: list[int] = []
    gs: list[int] = []
    bs: list[int] = []
    band = min(6, w // 4, h // 4)
    for y in range(h):
        for x in range(w):
            if x < band or x >= w - band or y < band or y >= h - band:
                r, g, b, _ = px[x, y]
                rs.append(r)
                gs.append(g)
                bs.append(b)
    rs.sort()
    gs.sort()
    bs.sort()
    mid = len(rs) // 2
    bg_r, bg_g, bg_b = float(rs[mid]), float(gs[mid]), float(bs[mid])

    min_x, min_y = w, h
    max_x, max_y = -1, -1
    fg_count = 0
    for y in range(h):
        for x in range(w):
            r, g, b, _ = px[x, y]
            dr = r - bg_r
            dg = g - bg_g
            db = b - bg_b
            dist = math.sqrt(dr * dr + dg * dg + db * db)
            if dist > 26.0:
                fg_count += 1
                if x < min_x:
                    min_x = x
                if x > max_x:
                    max_x = x
                if y < min_y:
                    min_y = y
                if y > max_y:
                    max_y = y

    if fg_count >= 30 and max_x >= min_x and max_y >= min_y:
        pad = max(4, int(0.05 * max(max_x - min_x + 1, max_y - min_y + 1)))
        x0 = max(0, min_x - pad)
        y0 = max(0, min_y - pad)
        x1 = min(w, max_x + 1 + pad)
        y1 = min(h, max_y + 1 + pad)
    else:
        mx, my = int(w * 0.08), int(h * 0.08)
        x0, y0, x1, y1 = mx, my, w - mx, h - my

    cropped = rgba.crop((x0, y0, x1, y1))
    cw, ch = cropped.size
    cpx = cropped.load()
    for y in range(ch):
        for x in range(cw):
            r, g, b, _ = cpx[x, y]
            dr = r - bg_r
            dg = g - bg_g
            db = b - bg_b
            dist = math.sqrt(dr * dr + dg * dg + db * db)
            a_dist = max(0.0, min(1.0, (dist - 12.0) / 30.0))
            lum = max(r, g, b)
            a_lum = max(0.0, min(1.0, (lum - 36.0) / 60.0))
            alpha = int(round(max(a_dist, a_lum) * 255.0))
            cpx[x, y] = (r, g, b, alpha)
    return cropped


def make_obsidian_badge(size: int, accent: tuple[int, int, int]) -> Image.Image:
    """Create a sleek dark obsidian technical badge with subtle accent glow and chamfered frame."""
    badge = Image.new("RGBA", (size, size), (0, 0, 0, 255))
    bpx = badge.load()
    half = size * 0.5
    denom = float(max(1, size - 1))
    ar, ag, ab = accent
    for y in range(size):
        grad = y / denom
        base_r = 12.0 + (1.0 - grad) * 8.0
        base_g = 19.0 + (1.0 - grad) * 11.0
        base_b = 30.0 + (1.0 - grad) * 16.0
        ny = (y - half) / half
        for x in range(size):
            nx = (x - half) / half
            glow = math.exp(-(nx * nx + ny * ny) * 2.2) * 0.24
            rr = max(0, min(255, int(base_r + ar * glow)))
            gg = max(0, min(255, int(base_g + ag * glow)))
            bb = max(0, min(255, int(base_b + ab * glow)))
            bpx[x, y] = (rr, gg, bb, 255)

    draw = ImageDraw.Draw(badge)

    # Outer dark border & inner crisp slate frame
    draw.rectangle([0, 0, size - 1, size - 1], outline=(24, 38, 56, 255), width=1)
    if size >= 48:
        draw.rectangle([2, 2, size - 3, size - 3], outline=(42, 68, 96, 190), width=1)

    # Corner accent ticks
    tick = max(4, size // 12)
    tc = (ar, ag, ab, 210)
    # Top-left
    draw.line([(1, 1), (1 + tick, 1)], fill=tc, width=1)
    draw.line([(1, 1), (1, 1 + tick)], fill=tc, width=1)
    # Top-right
    draw.line([(size - 2 - tick, 1), (size - 2, 1)], fill=tc, width=1)
    draw.line([(size - 2, 1), (size - 2, 1 + tick)], fill=tc, width=1)
    # Bottom-left
    draw.line([(1, size - 2), (1 + tick, size - 2)], fill=tc, width=1)
    draw.line([(1, size - 2 - tick), (1, size - 2)], fill=tc, width=1)
    # Bottom-right
    draw.line([(size - 2 - tick, size - 2), (size - 2, size - 2)], fill=tc, width=1)
    draw.line([(size - 2, size - 2 - tick), (size - 2, size - 2)], fill=tc, width=1)

    return badge


def frame_icon(raw_cell: Image.Image, size: int, accent: tuple[int, int, int], fill_ratio: float = 0.80) -> Image.Image:
    emblem = extract_emblem(raw_cell)
    badge = make_obsidian_badge(size, accent)

    max_dim = max(8, int(round(size * fill_ratio)))
    ew, eh = emblem.size
    scale = min(max_dim / max(1, ew), max_dim / max(1, eh))
    nw = max(1, int(round(ew * scale)))
    nh = max(1, int(round(eh * scale)))
    resized = emblem.resize((nw, nh), Image.Resampling.LANCZOS)

    px = (size - nw) // 2
    py = (size - nh) // 2
    badge.alpha_composite(resized, (px, py))
    return badge


def build_contact_sheet(
    cat_icons: Sequence[Image.Image],
    topic_icons: Sequence[Image.Image],
    out_path: Path,
) -> None:
    cols = 8
    tile_w, tile_h = 152, 162
    header_h = 120
    rows = (len(topic_icons) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * tile_w + 24, header_h + rows * tile_h + 24), (8, 12, 20, 255))
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.load_default()

    draw.text((14, 10), "TECH CATEGORIES (64x64)", fill=(180, 220, 255, 255), font=font)
    for i, (name, accent) in enumerate(CATEGORIES):
        x = 14 + i * 200
        y = 30
        sheet.alpha_composite(cat_icons[i], (x, y))
        short = name[:18]
        draw.text((x + 70, y + 18), f"[{i}] {short}", fill=(accent[0], accent[1], accent[2], 255), font=font)
        if len(name) > 18:
            draw.text((x + 70, y + 32), name[18:36], fill=(170, 185, 205, 255), font=font)

    for i, (tech_id, cat, label) in enumerate(CANONICAL_TECHS):
        r = i // cols
        c = i % cols
        x = 14 + c * tile_w
        y = header_h + r * tile_h
        sheet.alpha_composite(topic_icons[i], (x + 12, y + 4))
        accent = CAT_ACCENT[cat]
        draw.text((x + 10, y + 135), f"{i:02d} {tech_id} {label[:14]}", fill=(accent[0], accent[1], accent[2], 255), font=font)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.convert("RGB").save(out_path, "PNG", optimize=True)
    print(f"Saved contact sheet: {out_path}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--batches-dir", type=Path, required=True)
    parser.add_argument("--contact-sheet", type=Path, default=None)
    args = parser.parse_args()

    bdir: Path = args.batches_dir
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    # 1. Categories (3x2 = 6 icons)
    raw_cats = slice_grid(bdir / "batch_0_categories.png", 3, 2, inner_margin=0.03)
    cat_strip = Image.new("RGBA", (6 * 64, 64), (0, 0, 0, 0))
    cat_icons: list[Image.Image] = []
    for i, (_, accent) in enumerate(CATEGORIES):
        icon = frame_icon(raw_cats[i], 64, accent, fill_ratio=0.80)
        cat_strip.alpha_composite(icon, (i * 64, 0))
        cat_icons.append(icon)
    cat_out = OUT_DIR / "tech_categories.png"
    cat_strip.save(cat_out, "PNG", optimize=True)
    print(f"Saved {cat_out} ({cat_strip.size[0]}x{cat_strip.size[1]}, {cat_out.stat().st_size // 1024} KiB)")

    # 2. Topic sheets -> exact 59 canonical slots
    phys_astro = slice_grid(bdir / "batch_1_phys_astro.png", 4, 4, inner_margin=0.03)
    mat_plan = slice_grid(bdir / "batch_2_mat_plan.png", 4, 4, inner_margin=0.03)
    health_cs1 = slice_grid(bdir / "batch_3_health_cs1.png", 4, 4, inner_margin=0.03)
    cs2 = slice_grid(bdir / "batch_4_cs2.png", 4, 3, inner_margin=0.03)

    # Map batch cells directly into CANONICAL_TECHS order
    raw_topics: dict[int, Image.Image] = {
        # Physics
        1000: phys_astro[0], 1010: phys_astro[1], 1020: phys_astro[2], 1030: phys_astro[3],
        1100: phys_astro[4], 1110: phys_astro[5], 1120: phys_astro[6], 1130: phys_astro[7],
        # Astronomy
        6000: phys_astro[8], 6010: phys_astro[9], 6020: phys_astro[10], 6100: phys_astro[11],
        6110: phys_astro[12], 6120: phys_astro[13], 6130: phys_astro[14], 6140: phys_astro[15],
        # Material Science
        3000: mat_plan[0], 3010: mat_plan[1], 3020: mat_plan[2], 3030: mat_plan[3],
        3040: mat_plan[4], 3050: mat_plan[5], 3060: mat_plan[6], 3070: mat_plan[7],
        3200: mat_plan[8], 3210: mat_plan[9], 3220: mat_plan[10], 3230: mat_plan[11],
        3300: mat_plan[12],
        # Planetary Science
        4000: mat_plan[13], 4010: mat_plan[14],
        # Health and Wellness
        7010: health_cs1[0], 7020: health_cs1[1], 7030: health_cs1[2], 7040: health_cs1[3],
        7050: health_cs1[4], 7060: health_cs1[5], 7070: health_cs1[6], 8011: health_cs1[7],
        # CS & Engineering Part 1
        5000: health_cs1[8], 5001: health_cs1[9], 5002: health_cs1[10], 5003: health_cs1[11],
        5004: health_cs1[12], 5005: health_cs1[13], 5010: health_cs1[14], 5020: health_cs1[15],
        # CS & Engineering Part 2
        5030: cs2[0], 5040: cs2[1], 5050: cs2[2], 5055: cs2[3],
        5060: cs2[4], 5069: cs2[5], 5070: cs2[6], 5080: cs2[7],
        5081: cs2[8], 5082: cs2[9], 5083: cs2[10], 5084: cs2[11],
    }

    atlas = Image.new("RGBA", (8 * 128, 8 * 128), (10, 16, 24, 255))
    mini_atlas = Image.new("RGBA", (8 * 36, 8 * 36), (10, 16, 24, 255))
    framed_topics: list[Image.Image] = []

    for i, (tech_id, cat, _) in enumerate(CANONICAL_TECHS):
        accent = CAT_ACCENT[cat]
        icon_128 = frame_icon(raw_topics[tech_id], 128, accent, fill_ratio=0.80)
        icon_36 = icon_128.resize((36, 36), Image.Resampling.LANCZOS)
        r = i // 8
        c = i % 8
        atlas.alpha_composite(icon_128, (c * 128, r * 128))
        mini_atlas.alpha_composite(icon_36, (c * 36, r * 36))
        framed_topics.append(icon_128)

    topics_out = OUT_DIR / "tech_topics.png"
    mini_out = OUT_DIR / "tech_topics_mini.png"
    atlas.save(topics_out, "PNG", optimize=True)
    mini_atlas.save(mini_out, "PNG", optimize=True)
    print(f"Saved {topics_out} ({atlas.size[0]}x{atlas.size[1]}, {topics_out.stat().st_size // 1024} KiB)")
    print(f"Saved {mini_out} ({mini_atlas.size[0]}x{mini_atlas.size[1]}, {mini_out.stat().st_size // 1024} KiB)")

    if args.contact_sheet is not None:
        build_contact_sheet(cat_icons, framed_topics, args.contact_sheet)


if __name__ == "__main__":
    main()
