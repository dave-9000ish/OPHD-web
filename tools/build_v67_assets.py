#!/usr/bin/env python3
"""Generate v67 visual assets for Planetary Terraforming & Rebel Colony:
  1. assets/structures/atmosphere_processor.png (128x128 RGBA isometric building)
  2. assets/structures/atmosphere_processor.sprite (XML sprite definition)
  3. assets/ui/guide_structures/atmosphere_processor.png (256x256 guide plate)
  4. Slot 26 in assets/ui/structures.png (46x46 picker icon, 11-col grid)
  5. Slots 61, 62, 63 in assets/ui/tech_topics.png & tech_topics_mini.png (4030, 4040, 4050)
  6. assets/ui/icons/planetary.png (32x32 RGBA Reports tab icon)
  7. assets/tsets_hd/terraform_{mars,mercury,ganymede}.png (2048x128 RGBA water + flora overlays)

Pure Python + Pillow. Never modifies data/ or nas2d-core/ submodules.
"""

from __future__ import annotations

import math
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image, ImageDraw, ImageFilter

import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_terrain_tilesets as bt  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent
ASSETS = REPO_ROOT / "assets"


def draw_atmosphere_processor() -> Image.Image:
    """Draw a crisp isometric 128x128 Atmosphere Processor aligned to OPHD's 128x55 diamond."""
    # Supersample 4x for silky anti-aliased sci-fi bevels
    scale = 4
    w, h = 128 * scale, 128 * scale
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im, "RGBA")

    def p(x: float, y: float) -> Tuple[float, float]:
        return (x * scale, y * scale)

    # Soft ground shadow
    d.polygon([p(64, 72), p(122, 99), p(64, 126), p(6, 99)], fill=(0, 0, 0, 95))

    # Base armored foundation platform (matching mass_driver anchor y=64, diamond centered ~y=97)
    base_top = [p(64, 72), p(114, 95), p(64, 118), p(14, 95)]
    base_left = [p(14, 95), p(64, 118), p(64, 125), p(14, 102)]
    base_right = [p(64, 118), p(114, 95), p(114, 102), p(64, 125)]
    d.polygon(base_left, fill=(44, 52, 64, 255), outline=(24, 30, 38, 255))
    d.polygon(base_right, fill=(64, 74, 88, 255), outline=(24, 30, 38, 255))
    d.polygon(base_top, fill=(78, 88, 102, 255), outline=(36, 44, 56, 255))

    # 4-way tube connector stubs aligned to exact isometric road axes
    stubs = [
        [(36, 82), (44, 78), (34, 73), (26, 77)],  # NW
        [(84, 78), (92, 82), (102, 77), (94, 73)], # NE
        [(36, 108), (44, 112), (34, 117), (26, 113)], # SW
        [(84, 112), (92, 108), (102, 113), (94, 117)], # SE
    ]
    for st in stubs:
        d.polygon([p(x, y) for x, y in st], fill=(108, 118, 132, 255), outline=(38, 46, 58, 255))
        # Subtle glowing orange/cyan pipe rim
        cx = sum(x for x, _ in st) / 4.0
        cy = sum(y for _, y in st) / 4.0
        d.ellipse([p(cx - 2.2, cy - 1.2), p(cx + 2.2, cy + 1.2)], fill=(64, 210, 224, 230))

    # Inner circular industrial plinth
    d.ellipse([p(30, 79), p(98, 111)], fill=(54, 62, 74, 255), outline=(30, 36, 46, 255))
    d.ellipse([p(34, 77), p(94, 107)], fill=(86, 98, 114, 255), outline=(120, 134, 152, 255))

    # Helper to draw a tall cylindrical atmospheric condenser stack
    def draw_stack(cx: float, cy_base: float, rad: float, height: float, accent: Tuple[int, int, int, int]):
        cy_top = cy_base - height
        # Cylinder body with subtle left-dark / right-lit gradient bands
        d.rectangle([p(cx - rad, cy_top), p(cx + rad, cy_base)], fill=(78, 92, 108, 255))
        d.rectangle([p(cx - rad, cy_top), p(cx - rad * 0.25, cy_base)], fill=(52, 62, 74, 255))
        d.rectangle([p(cx + rad * 0.25, cy_top), p(cx + rad * 0.78, cy_base)], fill=(116, 132, 150, 255))
        # Base ellipse
        d.ellipse([p(cx - rad, cy_base - rad * 0.45), p(cx + rad, cy_base + rad * 0.45)], fill=(64, 74, 88, 255), outline=(30, 36, 46, 255))
        # Glowing cooling coil rings
        for f in (0.28, 0.56, 0.80):
            ry = cy_base - height * f
            d.ellipse([p(cx - rad - 1.2, ry - rad * 0.42), p(cx + rad + 1.2, ry + rad * 0.42)], outline=accent, width=int(2.2 * scale))
        # Top cap & vent nozzle
        d.ellipse([p(cx - rad, cy_top - rad * 0.45), p(cx + rad, cy_top + rad * 0.45)], fill=(110, 126, 144, 255), outline=(42, 50, 62, 255))
        d.ellipse([p(cx - rad * 0.62, cy_top - rad * 0.28), p(cx + rad * 0.62, cy_top + rad * 0.28)], fill=(38, 178, 198, 255))
        d.ellipse([p(cx - rad * 0.34, cy_top - rad * 0.16), p(cx + rad * 0.34, cy_top + rad * 0.16)], fill=(185, 250, 255, 255))

    # Background secondary scrubber tank
    draw_stack(46, 86, 10, 28, (72, 212, 224, 235))
    draw_stack(82, 86, 10, 28, (72, 212, 224, 235))

    # Side cryotank pipes
    d.line([p(46, 84), p(64, 92)], fill=(215, 148, 62, 255), width=int(3.2 * scale))
    d.line([p(82, 84), p(64, 92)], fill=(215, 148, 62, 255), width=int(3.2 * scale))

    # Main central towering atmospheric condenser spire
    draw_stack(64, 96, 14, 52, (64, 228, 236, 255))

    # Subtle glowing teal vapor plume rising from central vent
    plume = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    pd = ImageDraw.Draw(plume, "RGBA")
    pd.ellipse([p(54, 24), p(74, 46)], fill=(130, 240, 248, 110))
    pd.ellipse([p(56, 12), p(78, 34)], fill=(180, 248, 255, 70))
    plume = plume.filter(ImageFilter.GaussianBlur(radius=4 * scale))
    im.alpha_composite(plume)

    # Small red aviation beacon on left stack
    d.ellipse([p(44, 54), p(48, 58)], fill=(255, 78, 78, 255))

    return im.resize((128, 128), Image.Resampling.LANCZOS)


def draw_tech_emblem(kind: str) -> Image.Image:
    """Create crisp 128x128 sci-fi tech topic emblem matching Planetary Science cyan/teal theme."""
    im = Image.new("RGBA", (128, 128), (12, 20, 32, 255))
    d = ImageDraw.Draw(im, "RGBA")
    # Subtle radial-style framed card
    d.rectangle([2, 2, 125, 125], outline=(64, 198, 212, 190), width=3)
    d.rectangle([8, 8, 119, 119], outline=(38, 86, 108, 160), width=1)

    if kind == "atmo":
        # Stylized planet horizon + rising atmospheric gas plumes & condenser tower
        d.ellipse([24, 62, 104, 142], fill=(138, 82, 54, 255), outline=(204, 134, 88, 255), width=2)
        d.arc([16, 48, 112, 144], 195, 345, fill=(78, 224, 238, 220), width=4)
        d.arc([10, 38, 118, 146], 200, 340, fill=(130, 240, 255, 110), width=2)
        # Tower
        d.rectangle([57, 46, 71, 88], fill=(92, 108, 126, 255), outline=(42, 52, 64, 255))
        for ry in (56, 68, 78):
            d.line([(54, ry), (74, ry)], fill=(78, 232, 244, 255), width=3)
        d.ellipse([54, 22, 74, 42], fill=(120, 242, 255, 120))
    elif kind == "orbital":
        # Planet globe + orbital solar mirror arrays focusing beams onto polar cap
        d.ellipse([36, 46, 92, 102], fill=(136, 80, 52, 255), outline=(218, 152, 104, 255), width=2)
        d.ellipse([34, 44, 94, 104], outline=(82, 220, 244, 120), width=2)
        # Orbital mirror top-right
        d.polygon([(82, 18), (108, 28), (98, 42), (72, 32)], fill=(195, 238, 255, 255), outline=(64, 198, 228, 255))
        # Reflected solar beam
        d.line([(86, 36), (68, 56)], fill=(255, 230, 142, 220), width=3)
        # Incoming icy comet top-left
        d.line([(16, 24), (44, 52)], fill=(130, 232, 255, 150), width=5)
        d.ellipse([38, 46, 50, 58], fill=(220, 250, 255, 255))
    else:
        # Planetary Eco-Seeding: emerald biosphere dome / leaf sprouting from wet blue basin
        d.ellipse([26, 28, 102, 104], fill=(28, 78, 118, 255), outline=(88, 230, 178, 255), width=3)
        d.pieslice([26, 28, 102, 104], 10, 170, fill=(44, 128, 178, 255))
        # Sprouting green leaf
        d.polygon([(64, 86), (42, 58), (64, 38), (86, 58)], fill=(78, 224, 146, 255), outline=(210, 255, 228, 255))
        d.line([(64, 40), (64, 90)], fill=(220, 255, 235, 255), width=2)

    return im


def draw_planetary_icon() -> Image.Image:
    """Create crisp 32x32 RGBA Reports tab icon matching research.png / spaceport.png."""
    im = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
    d = ImageDraw.Draw(im, "RGBA")
    # Outer cyan ring
    d.arc([2, 10, 30, 22], 150, 30, fill=(110, 226, 240, 230), width=2)
    # Globe split water + emerald land
    d.ellipse([7, 7, 25, 25], fill=(42, 134, 188, 255), outline=(225, 244, 255, 255), width=1)
    d.polygon([(11, 13), (17, 10), (20, 15), (16, 18), (12, 17)], fill=(86, 218, 142, 255))
    d.polygon([(17, 19), (22, 18), (21, 22), (16, 23)], fill=(86, 218, 142, 255))
    # Foreground arc
    d.arc([2, 10, 30, 22], 15, 165, fill=(150, 242, 255, 255), width=2)
    return im


def build_terraform_overlays() -> None:
    """Build lightweight 2048x128 RGBA toroidal water (row 0) & flora (row 1) overlays per planet."""
    dmask = bt.extract_diamond_mask()
    n = 256
    domain = 4.0

    preview_panels: List[Image.Image] = []

    for planet_name in ("mars", "mercury", "ganymede"):
        cfg = bt.PLANETS[planet_name]
        pal = cfg["surface"]
        seed = cfg["seed"]
        geo = cfg.get("geology", "iani_chaos")

        water_grid = [[(0, 0, 0, 0)] * n for _ in range(n)]
        flora_grid = [[(0, 0, 0, 0)] * n for _ in range(n)]

        for iy in range(n):
            v = (iy / n) * domain
            for ix in range(n):
                u = (ix / n) * domain
                macro = bt.periodic_fbm(u, v, 4, 3, seed + 11, domain)
                mid = bt.periodic_fbm(u, v, 8, 3, seed + 37, domain)
                fine = bt.periodic_value_noise((u / domain) * 64.0, (v / domain) * 64.0, 64, 64, seed + 149)
                micro = bt.periodic_value_noise((u / domain) * 128.0, (v / domain) * 128.0, 128, 128, seed + 173)

                # Basin factor: pool liquid water in lowest basins & channels
                basin = 1.0 - (macro * 0.58 + mid * 0.30 + fine * 0.12)
                water_thresh = 0.50 if planet_name == "ganymede" else (0.54 if planet_name == "mars" else 0.58)
                w_depth = bt.smoothstep(water_thresh, water_thresh + 0.18, basin)
                if w_depth > 0.02:
                    ripple = 0.5 + 0.5 * math.sin((u * 3.0 + v * 2.0) * math.pi + fine * 2.5)
                    # Deep sapphire ocean -> turquoise shallows -> pale shoreline foam
                    wr = bt.lerp(42.0, 18.0, w_depth) + ripple * 10.0
                    wg = bt.lerp(132.0, 64.0, w_depth) + ripple * 14.0
                    wb = bt.lerp(172.0, 138.0, w_depth) + ripple * 16.0
                    if w_depth < 0.22:
                        foam = (1.0 - w_depth / 0.22) * bt.smoothstep(0.45, 0.85, micro)
                        wr = bt.lerp(wr, 198.0, foam * 0.45)
                        wg = bt.lerp(wg, 224.0, foam * 0.45)
                        wb = bt.lerp(wb, 232.0, foam * 0.45)
                    wa = int(bt.clamp(w_depth * 240.0, 0.0, 240.0))
                    water_grid[iy][ix] = (int(bt.clamp(wr, 0, 255)), int(bt.clamp(wg, 0, 255)), int(bt.clamp(wb, 0, 255)), wa)

                # Flora factor: olive moss -> emerald pioneer grass growing near damp shores & sheltered slopes
                damp = bt.smoothstep(water_thresh - 0.16, water_thresh + 0.02, basin) * (1.0 - bt.smoothstep(water_thresh + 0.05, water_thresh + 0.16, basin))
                meadow = bt.smoothstep(0.42, 0.78, mid * 0.55 + macro * 0.25 + fine * 0.20)
                flora_mask = bt.clamp(damp * 0.85 + meadow * 0.58)
                if flora_mask > 0.04:
                    # Organic lichen/moss/grass variation
                    fr = bt.lerp(72.0, 38.0, flora_mask) + (micro - 0.5) * 26.0
                    fg = bt.lerp(106.0, 134.0, flora_mask) + (fine - 0.5) * 28.0
                    fb = bt.lerp(48.0, 56.0, flora_mask) + (micro - 0.5) * 16.0
                    fa = int(bt.clamp(flora_mask * 215.0, 0.0, 215.0))
                    flora_grid[iy][ix] = (int(bt.clamp(fr, 0, 255)), int(bt.clamp(fg, 0, 255)), int(bt.clamp(fb, 0, 255)), fa)

        sheet = Image.new("RGBA", (16 * 128, 2 * 64), (0, 0, 0, 0))
        px_out = sheet.load()
        for row_idx, src_grid in ((0, water_grid), (1, flora_grid)):
            y_off = row_idx * 64
            for ty in range(4):
                for tx in range(4):
                    col_idx = ty * 4 + tx
                    x_off = col_idx * 128
                    for py in range(64):
                        for px in range(128):
                            if not dmask[py][px]:
                                continue
                            u, v = bt.screen_to_uv(px, py)
                            sx = int(((tx + u) % 4.0) / 4.0 * n) % n
                            sy = int(((ty + v) % 4.0) / 4.0 * n) % n
                            rgba = src_grid[sy][sx]
                            if rgba[3] > 0:
                                px_out[x_off + px, y_off + py] = rgba
                    bt.apply_rgb_edge_bleed(sheet, col_idx, row_idx, radius=4)

        out_path = ASSETS / "tsets_hd" / f"terraform_{planet_name}.png"
        sheet.save(out_path, "PNG", optimize=True)
        print(f"Saved {out_path} ({sheet.size[0]}x{sheet.size[1]}, {out_path.stat().st_size // 1024} KiB)")

        # Build Mars 0% / 50% / 100% preview composite
        if planet_name == "mars":
            base_sheet = Image.open(ASSETS / "tsets_hd" / "mars.png").convert("RGBA")
            for pct, wa, fa in ((0, 0.0, 0.0), (50, 0.50, 0.30), (100, 1.0, 1.0)):
                canvas = Image.new("RGBA", (640, 320), (10, 12, 16, 255))
                ox, oy = 320 - 64, 24
                for y in range(6):
                    for x in range(6):
                        col = ((y & 3) * 4) + (x & 3)
                        px = ox + (x - y) * 64
                        py = oy + (x + y) * 55 // 2
                        canvas.alpha_composite(base_sheet.crop((col * 128, 64, (col + 1) * 128, 128)), (px, py))
                        if wa > 0.0:
                            wt = sheet.crop((col * 128, 0, (col + 1) * 128, 64)).copy()
                            a = wt.getchannel("A").point(lambda v, s=wa: int(v * s))
                            wt.putalpha(a)
                            canvas.alpha_composite(wt, (px, py))
                        if fa > 0.0:
                            ft = sheet.crop((col * 128, 64, (col + 1) * 128, 128)).copy()
                            a = ft.getchannel("A").point(lambda v, s=fa: int(v * s))
                            ft.putalpha(a)
                            canvas.alpha_composite(ft, (px, py))
                dr = ImageDraw.Draw(canvas, "RGBA")
                dr.text((14, 10), f"Mars Terraforming {pct}%", fill=(235, 245, 255, 255))
                preview_panels.append(canvas)

    # Save stage comparison preview into repo-local .build/ if generated
    if preview_panels:
        preview_dir = REPO_ROOT / ".build" / "v67_previews"
        preview_dir.mkdir(parents=True, exist_ok=True)
        strip = Image.new("RGBA", (640 * 3, 320), (8, 10, 14, 255))
        for i, p in enumerate(preview_panels):
            strip.alpha_composite(p, (i * 640, 0))
        sp = preview_dir / "v67_terraforming_stages.png"
        strip.save(sp, "PNG", optimize=True)
        print(f"Saved preview {sp}")


def main() -> None:
    # 1. Atmosphere Processor sprite + guide plate + picker icon slot 26
    ap_im = draw_atmosphere_processor()
    ap_out = ASSETS / "structures" / "atmosphere_processor.png"
    ap_out.parent.mkdir(parents=True, exist_ok=True)
    ap_im.save(ap_out, "PNG", optimize=True)
    print(f"Saved {ap_out} ({ap_im.size})")

    sprite_xml = """<sprite version="0.99">
\t<imagesheet id="construction" src="construction_01.png" />
\t<imagesheet id="main" src="atmosphere_processor.png" />
\t<imagesheet id="destroyed" src="destroyed.png" />

\t<action name="construction">
\t\t<frame sheetid="construction" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />
\t</action>

\t<action name="operational">
\t\t<frame sheetid="main" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />
\t</action>

\t<action name="destroyed">
\t\t<frame sheetid="destroyed" x="256" y="0" width="128" height="128" anchorx="0" anchory="64" />
\t</action>
</sprite>
"""
    (ASSETS / "structures" / "atmosphere_processor.sprite").write_text(sprite_xml, encoding="utf-8")

    # Guide plate (256x256)
    guide_im = ap_im.resize((256, 256), Image.Resampling.LANCZOS)
    guide_out = ASSETS / "ui" / "guide_structures" / "atmosphere_processor.png"
    guide_out.parent.mkdir(parents=True, exist_ok=True)
    guide_im.save(guide_out, "PNG", optimize=True)

    # Paste into structures.png slot 26 (IconGrid slices 512x512 into 46x46 cells: 11 columns)
    s_sheet_path = ASSETS / "ui" / "structures.png"
    s_sheet = Image.open(s_sheet_path).convert("RGBA")
    icon_size = 46
    cols = s_sheet.width // icon_size  # 11
    bbox = ap_im.getbbox()
    if bbox:
        pad = 2
        cropped = ap_im.crop((
            max(0, bbox[0] - pad),
            max(0, bbox[1] - pad),
            min(ap_im.width, bbox[2] + pad),
            min(ap_im.height, bbox[3] + pad),
        ))
    else:
        cropped = ap_im
    # Fit inside 42x42 centered in a 46x46 transparent canvas so it matches neighbors
    inner = 42
    scale = min(inner / cropped.width, inner / cropped.height)
    nw = max(1, int(round(cropped.width * scale)))
    nh = max(1, int(round(cropped.height * scale)))
    scaled = cropped.resize((nw, nh), Image.Resampling.LANCZOS)
    icon_46 = Image.new("RGBA", (icon_size, icon_size), (0, 0, 0, 0))
    icon_46.alpha_composite(scaled, ((icon_size - nw) // 2, (icon_size - nh) // 2))
    slot = 26
    sx, sy = (slot % cols) * icon_size, (slot // cols) * icon_size
    s_sheet.paste((0, 0, 0, 0), (sx, sy, sx + icon_size, sy + icon_size))
    s_sheet.alpha_composite(icon_46, (sx, sy))
    s_sheet.save(s_sheet_path, "PNG", optimize=True)
    print(f"Updated {s_sheet_path} slot {slot} at ({sx}, {sy})")

    # 2. Tech topic icons slots 61, 62, 63 (4030, 4040, 4050)
    t_path = ASSETS / "ui" / "tech_topics.png"
    m_path = ASSETS / "ui" / "tech_topics_mini.png"
    t_sheet = Image.open(t_path).convert("RGBA")
    m_sheet = Image.open(m_path).convert("RGBA")
    for idx, kind in ((61, "atmo"), (62, "orbital"), (63, "eco")):
        emblem = draw_tech_emblem(kind)
        tx, ty = (idx % 8) * 128, (idx // 8) * 128
        t_sheet.paste(emblem, (tx, ty))
        mx, my = (idx % 8) * 36, (idx // 8) * 36
        m_sheet.paste(emblem.resize((36, 36), Image.Resampling.LANCZOS), (mx, my))
    t_sheet.save(t_path, "PNG", optimize=True)
    m_sheet.save(m_path, "PNG", optimize=True)
    print("Updated tech_topics.png & tech_topics_mini.png slots 61..63")

    # 3. Planetary report tab icon
    p_icon = draw_planetary_icon()
    p_out = ASSETS / "ui" / "icons" / "planetary.png"
    p_icon.save(p_out, "PNG", optimize=True)
    print(f"Saved {p_out}")

    # 4. Terraforming terrain overlays
    build_terraform_overlays()

    # Save AtmosphereProcessor preview into repo-local .build/
    preview_dir = REPO_ROOT / ".build" / "v67_previews"
    preview_dir.mkdir(parents=True, exist_ok=True)
    ap_im.save(preview_dir / "v67_atmosphere_processor.png")


if __name__ == "__main__":
    main()
