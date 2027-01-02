#!/usr/bin/env python3
"""Rebuild assets/ui/structures.png (512x512, 11x11 of 46x46) and assets/ui/robots.png
(256x256, 3x 46x46) from fresh 512x512 Blender Cycles hero renders.

Processing:
  - Suppress faint Cycles shadow-catcher matte (alpha < 95 or very dark low-alpha pixels)
    before computing the tight non-shadow crop box so icons pop crisply on #151C28 tray.
  - Premultiplied-alpha LANCZOS resize to fit 42x42 (44x44 for wide/flat tiles) centered in 46x46.
  - Subtle crisp unsharp pass.
  - Crisp white-with-1px-black-outline pixel Mk2 / Mk3 badges on the 16 upgraded slots.
"""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
FRAMES_ROOT = REPO_ROOT / ".build" / "blender_frames"
OUT_STRUCTURES = REPO_ROOT / "assets" / "ui" / "structures.png"
OUT_ROBOTS = REPO_ROOT / "assets" / "ui" / "robots.png"
ICON_SIZE = 46
COLS = 11

# Verified 56-slot map from MapObjectPicker.cpp, FactoryListBox.cpp, data/StructureTypes.xml
# (slot_index, relative_path_under_FRAMES_ROOT, badge_text_or_None, fit_box)
STRUCTURE_SLOTS: list[tuple[int, str, str | None, int]] = [
    (0, "seed_0/frame_000.png", None, 42),
    (1, "lander_0/frame_000.png", None, 42),
    (2, "lander_1/frame_000.png", None, 42),
    (3, "chap/frame_000.png", None, 42),
    (4, "smelter/frame_000.png", None, 42),
    (5, "agridome/frame_000.png", None, 42),
    (6, "agridome/frame_000.png", "2", 42),
    (7, "agridome/frame_000.png", "3", 42),
    (8, "storage_tanks/frame_000.png", None, 42),
    (9, "warehouse/frame_000.png", None, 42),
    (10, "solar_plant/frame_000.png", None, 42),
    (11, "factory_surface/frame_000.png", None, 42),
    (12, "factory_surface/frame_000.png", "2", 42),
    (13, "factory_surface/frame_000.png", "3", 42),
    (14, "robot_control/frame_000.png", None, 42),
    (15, "robot_control/frame_000.png", "2", 42),
    (16, "recycling/frame_000.png", None, 42),
    (17, "recycling/frame_000.png", "2", 42),
    (18, "labo_surface/frame_000.png", None, 42),
    (19, "labo_surface/frame_000.png", "2", 42),
    (21, "fusion_reactor/frame_000.png", None, 42),
    (22, "communications_tower/frame_000.png", None, 42),
    (23, "police_surface/frame_000.png", None, 42),
    (24, "roads_hd/intact_intersection.png", None, 44),
    (25, "mass_driver/frame_000.png", None, 42),
    (26, "atmosphere_processor/frame_000.png", None, 42),
    (33, "solar_array1/frame_000.png", None, 44),
    (54, "maintenance/frame_000.png", None, 42),
    (55, "residential_1/frame_000.png", None, 42),
    (56, "residential_1/frame_000.png", "2", 42),
    (57, "residential_1/frame_000.png", "3", 42),
    (58, "laboratory_underground/frame_000.png", None, 42),
    (59, "laboratory_underground/frame_000.png", "2", 42),
    (60, "laboratory_underground/frame_000.png", "3", 42),
    (61, "police_underground/frame_000.png", None, 42),
    (62, "medical/frame_000.png", None, 42),
    (63, "university/frame_000.png", None, 42),
    (64, "university/frame_000.png", "2", 42),
    (65, "university/frame_000.png", "3", 42),
    (66, "commercial/frame_000.png", None, 42),
    (69, "factory_underground/frame_000.png", None, 42),
    (70, "factory_underground/frame_000.png", "2", 42),
    (71, "factory_underground/frame_000.png", "3", 42),
    (73, "recreation_center/frame_000.png", None, 42),
    (74, "recreation_center/frame_000.png", "2", 42),
    (75, "park/frame_000.png", None, 42),
    (76, "red_light_district/frame_000.png", None, 42),
    (77, "nursery_01/frame_000.png", None, 42),
    (97, "destroyed/frame_000.png", None, 42),
    (98, "seed_factory/frame_000.png", None, 42),
    (110, "tubes_hd/surf_intersection.png", None, 44),
    (111, "tubes_hd/surf_right.png", None, 44),
    (112, "tubes_hd/surf_left.png", None, 44),
    (113, "tubes_hd/ug_intersection.png", None, 44),
    (114, "tubes_hd/ug_right.png", None, 44),
    (115, "tubes_hd/ug_left.png", None, 44),
]

ROBOT_SLOTS: list[tuple[int, str]] = [
    (0, "robot_icons/robodozer.png"),
    (1, "robot_icons/robodigger.png"),
    (2, "robot_icons/robominer.png"),
]

# Crisp 5x7 pixel font for Mk2/Mk3 badges ("M", "k", "2", "3")
GLYPHS: dict[str, list[str]] = {
    "2": [
        "1110",
        "0001",
        "0010",
        "0100",
        "1000",
        "1111",
    ],
    "3": [
        "1110",
        "0001",
        "0110",
        "0001",
        "0001",
        "1110",
    ],
    "M": [
        "10001",
        "11011",
        "10101",
        "10001",
        "10001",
        "10001",
    ],
    "k": [
        "100",
        "101",
        "110",
        "110",
        "101",
        "101",
    ],
}


def draw_badge(img: Image.Image, text: str) -> None:
    """Draw crisp white-with-1px-black-outline badge in the bottom-right corner."""
    px = img.load()
    w, h = img.size
    chars = list(text)
    total_w = sum(len(GLYPHS[c][0]) for c in chars) + max(0, len(chars) - 1)
    gh = len(GLYPHS[chars[0]])
    ox = w - total_w - 2
    oy = h - gh - 2

    pts = set()
    cx = ox
    for c in chars:
        g = GLYPHS[c]
        gw = len(g[0])
        for ry, row in enumerate(g):
            for rx, ch in enumerate(row):
                if ch == "1":
                    pts.add((cx + rx, oy + ry))
        cx += gw + 1

    # 1px dark outline
    for x, y in pts:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx == 0 and dy == 0:
                    continue
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and 0 <= ny < h and (nx, ny) not in pts:
                    px[nx, ny] = (8, 12, 18, 235)
    # Crisp bright white glyph fill (slight gold tint for Mk3)
    fill = (255, 232, 128, 255) if text.endswith("3") else (255, 255, 255, 255)
    for x, y in pts:
        if 0 <= x < w and 0 <= y < h:
            px[x, y] = fill


def clean_and_fit_icon(src_path: Path, fit_box: int = 42, cell_size: int = ICON_SIZE) -> Image.Image:
    im = Image.open(src_path).convert("RGBA")
    w, h = im.size
    data = bytearray(im.tobytes())

    # Suppress faint Cycles shadow-catcher matte (keep only crisp object silhouette)
    x0, y0, x1, y1 = w, h, 0, 0
    for y in range(h):
        row = y * w * 4
        for x in range(w):
            i = row + x * 4
            r, g, b, a = data[i], data[i + 1], data[i + 2], data[i + 3]
            if a < 95 or (a < 210 and (r + g + b) < 42):
                data[i] = 0
                data[i + 1] = 0
                data[i + 2] = 0
                data[i + 3] = 0
            else:
                if x < x0:
                    x0 = x
                if y < y0:
                    y0 = y
                if x > x1:
                    x1 = x
                if y > y1:
                    y1 = y

    cleaned = Image.frombytes("RGBA", (w, h), bytes(data))
    if x1 < x0 or y1 < y0:
        return Image.new("RGBA", (cell_size, cell_size), (0, 0, 0, 0))

    cropped = cleaned.crop((max(0, x0 - 2), max(0, y0 - 2), min(w, x1 + 3), min(h, y1 + 3)))
    cw, ch = cropped.size
    scale = min(fit_box / float(cw), fit_box / float(ch))
    nw = max(1, int(round(cw * scale)))
    nh = max(1, int(round(ch * scale)))

    # Premultiplied alpha LANCZOS resize to eliminate dark fringes
    pre = cropped.convert("RGBa").resize((nw, nh), Image.Resampling.LANCZOS).convert("RGBA")
    # Gentle unsharp crispness on RGB channels only
    r_c, g_c, b_c, a_c = pre.split()
    rgb_sharp = Image.merge("RGB", (r_c, g_c, b_c)).filter(ImageFilter.UnsharpMask(radius=0.8, percent=55, threshold=2))
    rs, gs, bs = rgb_sharp.split()
    pre = Image.merge("RGBA", (rs, gs, bs, a_c))

    cell = Image.new("RGBA", (cell_size, cell_size), (0, 0, 0, 0))
    cell.alpha_composite(pre, ((cell_size - nw) // 2, (cell_size - nh) // 2))
    return cell


def resolve_source_image(rel: str) -> Path | None:
    p = FRAMES_ROOT / rel
    if p.is_file():
        return p
    if p.parent.is_dir() and p.name.startswith("frame_"):
        cands = sorted(p.parent.glob("frame_*.png"))
        if cands:
            return cands[0]
    return None


def build_all() -> None:
    # Start from clean transparent 512x512 sheet
    sheet = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
    for slot, rel, badge, fit in STRUCTURE_SLOTS:
        src = resolve_source_image(rel)
        if src is None:
            raise FileNotFoundError(f"Missing raw render for slot {slot}: {FRAMES_ROOT / rel}")
        icon = clean_and_fit_icon(src, fit_box=fit, cell_size=ICON_SIZE)
        if badge:
            draw_badge(icon, f"Mk{badge}")
        sx = (slot % COLS) * ICON_SIZE
        sy = (slot // COLS) * ICON_SIZE
        sheet.paste(icon, (sx, sy))
    OUT_STRUCTURES.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(OUT_STRUCTURES, "PNG", optimize=True)
    print(f"Saved {OUT_STRUCTURES} ({len(STRUCTURE_SLOTS)} slots, {OUT_STRUCTURES.stat().st_size // 1024} KiB)")

    # Robot selector sheet: 256x256, 3x 46x46 slots at (0,0), (46,0), (92,0)
    rsheet = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    for slot, rel in ROBOT_SLOTS:
        src = FRAMES_ROOT / rel
        if not src.is_file():
            raise FileNotFoundError(f"Missing robot icon render for slot {slot}: {src}")
        icon = clean_and_fit_icon(src, fit_box=42, cell_size=ICON_SIZE)
        rsheet.paste(icon, (slot * ICON_SIZE, 0))
    rsheet.save(OUT_ROBOTS, "PNG", optimize=True)
    print(f"Saved {OUT_ROBOTS} ({len(ROBOT_SLOTS)} slots, {OUT_ROBOTS.stat().st_size // 1024} KiB)")


if __name__ == "__main__":
    build_all()
