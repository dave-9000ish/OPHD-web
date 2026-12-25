#!/usr/bin/env python3
"""Generate custom visual assets for Tier 3B (Mass Driver & Victory Banner)."""

from __future__ import annotations

import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter


def generate_mass_driver_png(out_path: Path) -> None:
    """Create a 128x128 RGBA isometric electromagnetic Mass Driver sprite."""
    size = 128
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # Isometric diamond foundation matching 128x64 tile footprint (anchored at 0,64)
    # Diamond center around (64, 96)
    base_top = (64, 68)
    base_right = (120, 96)
    base_bottom = (64, 124)
    base_left = (8, 96)

    # Shadow / skirt
    skirt_depth = 6
    draw.polygon(
        [
            base_left,
            base_bottom,
            (base_bottom[0], base_bottom[1] + skirt_depth),
            (base_left[0], base_left[1] + skirt_depth),
        ],
        fill=(34, 38, 46, 255),
    )
    draw.polygon(
        [
            base_bottom,
            base_right,
            (base_right[0], base_right[1] + skirt_depth),
            (base_bottom[0], base_bottom[1] + skirt_depth),
        ],
        fill=(24, 28, 34, 255),
    )

    # Concrete / titanium pad
    draw.polygon(
        [base_top, base_right, base_bottom, base_left],
        fill=(84, 92, 102, 255),
        outline=(44, 50, 58, 255),
    )

    # Inner recessed pad
    pad_top = (64, 74)
    pad_right = (108, 96)
    pad_bottom = (64, 118)
    pad_left = (20, 96)
    draw.polygon(
        [pad_top, pad_right, pad_bottom, pad_left],
        fill=(62, 68, 78, 255),
        outline=(110, 120, 132, 255),
    )

    # Control bunker on lower-left edge
    bunker_poly = [(28, 94), (44, 86), (56, 92), (40, 100)]
    draw.polygon(
        [(28, 94), (40, 100), (40, 108), (28, 102)],
        fill=(70, 78, 90, 255),
    )
    draw.polygon(
        [(40, 100), (56, 92), (56, 100), (40, 108)],
        fill=(48, 55, 65, 255),
    )
    draw.polygon(bunker_poly, fill=(116, 126, 138, 255), outline=(42, 48, 56, 255))
    # Glowing bunker viewport
    draw.line([(33, 98), (38, 101)], fill=(90, 220, 255, 255), width=2)

    # Capacitor banks on lower-right edge
    for i in range(3):
        cx = 76 + i * 10
        cy = 96 - i * 5
        draw.rectangle([cx - 3, cy - 8, cx + 3, cy + 2], fill=(56, 66, 78, 255), outline=(30, 34, 40, 255))
        draw.rectangle([cx - 2, cy - 6, cx + 2, cy - 4], fill=(245, 180, 60, 255))
        draw.ellipse([cx - 3, cy - 10, cx + 3, cy - 6], fill=(138, 148, 160, 255))

    # Inclined railgun accelerator track rising toward upper-right
    # Rear support pylon & tall muzzle gantry
    # Back pylon
    draw.polygon([(46, 96), (52, 93), (52, 74), (46, 77)], fill=(66, 74, 86, 255))
    # Mid support
    draw.polygon([(68, 86), (76, 82), (76, 52), (68, 56)], fill=(58, 66, 78, 255))
    # Forward tall gantry
    draw.polygon([(88, 76), (98, 71), (98, 30), (88, 35)], fill=(50, 58, 70, 255))
    draw.polygon([(98, 71), (104, 74), (104, 33), (98, 30)], fill=(38, 44, 54, 255))

    # Cross bracing on forward gantry
    for y_off in (42, 54, 66):
        draw.line([(89, y_off), (97, y_off - 4)], fill=(120, 130, 142, 255), width=1)
        draw.line([(89, y_off - 5), (97, y_off + 2)], fill=(90, 98, 110, 255), width=1)

    # Twin electromagnetic launch rails (from bottom-left breech to top-right muzzle)
    breech = (34, 86)
    muzzle = (106, 20)

    # Under-beam chassis
    draw.line(
        [(breech[0], breech[1] + 5), (muzzle[0], muzzle[1] + 6)],
        fill=(40, 46, 56, 255),
        width=9,
    )
    # Main dark spine
    draw.line([breech, muzzle], fill=(96, 108, 122, 255), width=7)
    # Top rail highlight
    draw.line(
        [(breech[0] - 2, breech[1] - 3), (muzzle[0] - 2, muzzle[1] - 3)],
        fill=(188, 202, 218, 255),
        width=2,
    )
    # Bottom rail highlight
    draw.line(
        [(breech[0] + 2, breech[1] + 3), (muzzle[0] + 2, muzzle[1] + 3)],
        fill=(152, 166, 182, 255),
        width=2,
    )

    # Glowing cyan electromagnetic accelerator coils along the rails
    glow = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    gdraw = ImageDraw.Draw(glow)
    num_coils = 8
    for i in range(num_coils):
        t = (i + 0.5) / num_coils
        px = breech[0] + (muzzle[0] - breech[0]) * t
        py = breech[1] + (muzzle[1] - breech[1]) * t
        # Coil collar
        draw.line(
            [(px - 5, py - 5), (px + 5, py + 5)],
            fill=(70, 82, 98, 255),
            width=4,
        )
        # Cyan induction ring
        draw.line(
            [(px - 4, py - 4), (px + 4, py + 4)],
            fill=(85, 225, 255, 255),
            width=2,
        )
        gdraw.ellipse(
            [px - 7, py - 7, px + 7, py + 7],
            fill=(40, 200, 255, 110),
        )

    # Bright plasma tip at muzzle
    gdraw.ellipse(
        [muzzle[0] - 9, muzzle[1] - 9, muzzle[0] + 9, muzzle[1] + 9],
        fill=(120, 240, 255, 185),
    )
    draw.ellipse(
        [muzzle[0] - 3, muzzle[1] - 3, muzzle[0] + 3, muzzle[1] + 3],
        fill=(220, 250, 255, 255),
    )

    # Warning beacon on gantry apex
    draw.ellipse([98, 26, 102, 30], fill=(255, 90, 60, 255))

    glow = glow.filter(ImageFilter.GaussianBlur(radius=2.5))
    img = Image.alpha_composite(img, glow)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_path, "PNG")


def generate_mass_driver_sprite(out_path: Path) -> None:
    """Create mass_driver.sprite matching fusion_reactor.sprite XML format."""
    content = """<sprite version="0.99">
\t<imagesheet id="construction" src="construction_01.png" />
\t<imagesheet id="main" src="mass_driver.png" />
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
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(content, encoding="utf-8")


def generate_victory_banner(out_path: Path) -> None:
    """Create a 512x210 RGBA space-launch victory banner."""
    w, h = 512, 210
    img = Image.new("RGBA", (w, h), (6, 10, 22, 255))
    draw = ImageDraw.Draw(img)

    # Vertical deep-space gradient
    for y in range(h):
        t = y / (h - 1)
        r = int(5 + 22 * (t ** 2.2))
        g = int(9 + 34 * (t ** 1.8))
        b = int(24 + 58 * (t ** 1.4))
        draw.line([(0, y), (w, y)], fill=(r, g, b, 255))

    # Crisp starfield
    rng = random.Random(1994)
    for _ in range(160):
        sx = rng.randint(0, w - 1)
        sy = rng.randint(0, int(h * 0.72))
        bright = rng.randint(135, 255)
        tint = rng.choice([(bright, bright, bright), (bright - 20, bright - 10, bright), (bright, bright - 15, bright - 35)])
        r = 1 if rng.random() < 0.85 else 2
        draw.ellipse([sx, sy, sx + r, sy + r], fill=(*tint, 255))

    # Curved blue-teal planetary horizon
    planet_cx, planet_cy, planet_r = 256, 540, 385
    draw.ellipse(
        [planet_cx - planet_r, planet_cy - planet_r, planet_cx + planet_r, planet_cy + planet_r],
        fill=(28, 42, 62, 255),
    )
    # Atmospheric rim glow
    atmo = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    adraw = ImageDraw.Draw(atmo)
    adraw.ellipse(
        [planet_cx - planet_r - 4, planet_cy - planet_r - 4, planet_cx + planet_r + 4, planet_cy + planet_r + 4],
        outline=(80, 210, 255, 200),
        width=6,
    )
    adraw.ellipse(
        [planet_cx - planet_r - 12, planet_cy - planet_r - 12, planet_cx + planet_r + 12, planet_cy + planet_r + 12],
        outline=(50, 150, 235, 110),
        width=10,
    )
    atmo = atmo.filter(ImageFilter.GaussianBlur(radius=6))
    img = Image.alpha_composite(img, atmo)
    draw = ImageDraw.Draw(img)

    # Distant orbital ring / moon
    draw.ellipse([392, 28, 444, 80], fill=(165, 178, 198, 255))
    draw.ellipse([406, 22, 456, 72], fill=(9, 15, 34, 235))

    # Launch arc from surface Mass Driver into orbit
    launch_glow = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ldraw = ImageDraw.Draw(launch_glow)
    points = []
    for i in range(60):
        t = i / 59.0
        px = 112 + 295 * t
        py = 178 - 148 * (1.0 - (1.0 - t) ** 2.15)
        points.append((px, py))

    for i in range(len(points) - 1):
        t = i / len(points)
        alpha = int(50 + 200 * t)
        width = max(1, int(2 + 4 * t))
        ldraw.line([points[i], points[i + 1]], fill=(90, 230, 255, alpha), width=width)

    # Payload flare near apex
    tip = points[-1]
    ldraw.ellipse([tip[0] - 18, tip[1] - 18, tip[0] + 18, tip[1] + 18], fill=(130, 240, 255, 155))
    ldraw.ellipse([tip[0] - 8, tip[1] - 8, tip[0] + 8, tip[1] + 8], fill=(255, 255, 255, 255))

    # Mass driver muzzle flash on surface
    base = points[0]
    ldraw.ellipse([base[0] - 20, base[1] - 14, base[0] + 20, base[1] + 14], fill=(90, 220, 255, 170))
    launch_glow = launch_glow.filter(ImageFilter.GaussianBlur(radius=3.0))
    img = Image.alpha_composite(img, launch_glow)
    draw = ImageDraw.Draw(img)

    # Crisp core launch trail
    draw.line(points, fill=(215, 248, 255, 255), width=2)
    # Tiny stylized spacecraft silhouette at tip
    draw.polygon(
        [(tip[0] + 10, tip[1] - 4), (tip[0] - 6, tip[1] - 1), (tip[0] - 4, tip[1] + 5)],
        fill=(255, 255, 255, 255),
    )

    # Subtle framing border
    draw.rectangle([0, 0, w - 1, h - 1], outline=(70, 140, 190, 220), width=1)

    # Subtle star glint flare
    for ang in (0, math.pi / 2):
        dx = math.cos(ang) * 14
        dy = math.sin(ang) * 14
        draw.line([(tip[0] - dx, tip[1] - dy), (tip[0] + dx, tip[1] + dy)], fill=(230, 252, 255, 210), width=1)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_path, "PNG")


def _new_portrait(accent: tuple[int, int, int] = (64, 204, 236)) -> tuple[Image.Image, ImageDraw.ImageDraw]:
    """Create a 128x128 RGBA dark-slate framed sci-fi portrait canvas."""
    s = 128
    img = Image.new("RGBA", (s, s), (18, 24, 34, 255))
    draw = ImageDraw.Draw(img)
    # Subtle vertical background gradient
    for y in range(s):
        t = y / (s - 1)
        r = int(14 + 16 * t)
        g = int(19 + 20 * t)
        b = int(28 + 26 * t)
        draw.line([(0, y), (s - 1, y)], fill=(r, g, b, 255))
    # Subtle horizontal tech grid
    for y in range(16, s, 16):
        draw.line([(0, y), (s - 1, y)], fill=(30, 40, 56, 120), width=1)
    for x in range(16, s, 16):
        draw.line([(x, 0), (x, s - 1)], fill=(30, 40, 56, 90), width=1)
    # Top accent bar + border frame
    draw.rectangle([0, 0, s - 1, 2], fill=(*accent, 255))
    return img, draw


def _finish_portrait(img: Image.Image, out_path: Path, accent: tuple[int, int, int] = (64, 204, 236)) -> None:
    draw = ImageDraw.Draw(img)
    draw.rectangle([0, 0, 127, 127], outline=(52, 68, 88, 255), width=1)
    draw.rectangle([0, 0, 127, 2], fill=(*accent, 255))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_path, "PNG")


def _add_glow(img: Image.Image, shapes: list[tuple[tuple[int, int, int, int], tuple[int, int, int, int]]], radius: float = 4.0) -> Image.Image:
    glow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for box, color in shapes:
        gd.ellipse(box, fill=color)
    glow = glow.filter(ImageFilter.GaussianBlur(radius=radius))
    return Image.alpha_composite(img, glow)


def generate_factory_seed(out_path: Path) -> None:
    accent = (242, 188, 78)
    img, draw = _new_portrait(accent)
    # Floor platform
    draw.polygon([(8, 108), (120, 108), (127, 127), (0, 127)], fill=(40, 48, 60, 255))
    draw.line([(8, 108), (120, 108)], fill=(86, 102, 122, 255), width=2)
    # Compact automated fabricator bay arch
    draw.rectangle([20, 34, 108, 108], fill=(44, 54, 68, 255), outline=(74, 90, 110, 255), width=2)
    draw.rectangle([30, 44, 98, 98], fill=(22, 28, 38, 255), outline=(58, 72, 90, 255))
    # Overhead gantry rail
    draw.rectangle([28, 44, 100, 51], fill=(82, 96, 114, 255))
    # Robotic arm
    draw.line([(64, 51), (50, 70)], fill=(176, 192, 208, 255), width=5)
    draw.line([(50, 70), (72, 82)], fill=(142, 158, 178, 255), width=4)
    draw.ellipse([46, 66, 54, 74], fill=(242, 188, 78, 255))
    # Fabricated chassis on pedestal
    draw.rectangle([52, 86, 86, 98], fill=(70, 84, 102, 255), outline=(120, 138, 158, 255))
    draw.rectangle([60, 80, 78, 86], fill=(96, 114, 134, 255))
    # Amber status beacon & side vents
    draw.rectangle([24, 38, 32, 42], fill=(242, 188, 78, 255))
    draw.rectangle([96, 38, 104, 42], fill=(64, 204, 236, 255))
    for vy in (58, 66, 74, 82):
        draw.line([(100, vy), (105, vy)], fill=(86, 102, 122, 255), width=2)
    img = _add_glow(img, [((66, 76, 82, 90), (242, 188, 78, 150)), ((20, 34, 36, 48), (242, 188, 78, 110))], 4.0)
    _finish_portrait(img, out_path, accent)


def generate_factory_ag(out_path: Path) -> None:
    accent = (64, 204, 236)
    img, draw = _new_portrait(accent)
    # Surface horizon and ground
    draw.rectangle([0, 92, 127, 127], fill=(42, 48, 58, 255))
    draw.line([(0, 92), (127, 92)], fill=(70, 86, 108, 255), width=1)
    # Main industrial dome hall
    draw.pieslice([14, 34, 114, 128], start=180, end=360, fill=(56, 70, 88, 255), outline=(104, 126, 150, 255), width=2)
    # Dome ribs
    draw.arc([34, 36, 94, 128], start=180, end=360, fill=(84, 102, 126, 255), width=1)
    # Glowing cyan plasma forge bay window
    draw.rectangle([38, 66, 90, 96], fill=(18, 28, 40, 255), outline=(88, 114, 140, 255), width=2)
    draw.rectangle([48, 74, 80, 90], fill=(38, 182, 224, 255))
    # Conveyor rail & crates
    draw.rectangle([10, 98, 118, 105], fill=(70, 84, 100, 255))
    for cx in (18, 36, 86, 102):
        draw.rectangle([cx, 88, cx + 10, 98], fill=(116, 134, 154, 255), outline=(44, 54, 66, 255))
    # Twin exhaust stacks
    draw.rectangle([22, 26, 30, 56], fill=(64, 78, 94, 255), outline=(100, 118, 138, 255))
    draw.rectangle([98, 26, 106, 56], fill=(64, 78, 94, 255), outline=(100, 118, 138, 255))
    img = _add_glow(img, [((42, 68, 86, 96), (64, 204, 236, 150))], 5.0)
    _finish_portrait(img, out_path, accent)


def generate_factory_ug(out_path: Path) -> None:
    accent = (242, 168, 72)
    img, draw = _new_portrait(accent)
    # Rock cavern walls
    draw.polygon([(0, 0), (127, 0), (127, 46), (96, 22), (64, 16), (32, 22), (0, 46)], fill=(48, 44, 42, 255))
    draw.polygon([(0, 46), (22, 34), (18, 104), (0, 108)], fill=(42, 38, 36, 255))
    draw.polygon([(127, 46), (106, 34), (110, 104), (127, 108)], fill=(38, 34, 32, 255))
    # Reinforced floor
    draw.rectangle([0, 102, 127, 127], fill=(38, 44, 54, 255))
    draw.line([(0, 102), (127, 102)], fill=(82, 96, 114, 255), width=2)
    # Steel arch ribs
    draw.arc([16, 22, 112, 126], start=180, end=360, fill=(96, 112, 130, 255), width=4)
    # Overhead crane beam
    draw.rectangle([22, 52, 106, 59], fill=(184, 138, 52, 255), outline=(92, 70, 28, 255))
    draw.line([(64, 59), (64, 78)], fill=(180, 194, 210, 255), width=2)
    # Robotic assembly frame on floor
    draw.rectangle([42, 78, 86, 102], fill=(64, 76, 92, 255), outline=(112, 130, 150, 255), width=2)
    draw.rectangle([50, 84, 78, 94], fill=(24, 32, 42, 255))
    draw.ellipse([58, 86, 70, 92], fill=(242, 188, 78, 255))
    # Warm work lights
    img = _add_glow(img, [((36, 36, 52, 52), (255, 204, 110, 140)), ((76, 36, 92, 52), (255, 204, 110, 140)), ((56, 80, 72, 96), (242, 168, 72, 110))], 4.5)
    _finish_portrait(img, out_path, accent)


def generate_warehouse(out_path: Path) -> None:
    accent = (82, 224, 146)
    img, draw = _new_portrait(accent)
    # Floor
    draw.rectangle([0, 106, 127, 127], fill=(32, 40, 50, 255))
    draw.line([(0, 106), (127, 106)], fill=(68, 84, 104, 255), width=2)
    # Twin high-bay shelving racks
    for rx in (14, 72):
        draw.rectangle([rx, 24, rx + 42, 106], fill=(34, 42, 54, 255), outline=(74, 92, 114, 255), width=2)
        for sy in (44, 64, 84):
            draw.line([(rx, sy), (rx + 42, sy)], fill=(86, 104, 126, 255), width=2)
    # Stacked cargo crates with LED tags
    crates = [
        (18, 28, 34, 43, (64, 108, 138)), (37, 30, 52, 43, (78, 96, 116)),
        (18, 48, 36, 63, (88, 112, 132)), (39, 50, 52, 63, (58, 126, 110)),
        (18, 68, 51, 83, (72, 88, 108)), (18, 88, 33, 105, (64, 108, 138)),
        (36, 88, 52, 105, (92, 110, 128)),
        (76, 28, 92, 43, (78, 96, 116)), (95, 29, 110, 43, (58, 126, 110)),
        (76, 48, 108, 63, (64, 108, 138)), (76, 68, 93, 83, (88, 112, 132)),
        (96, 70, 110, 83, (72, 88, 108)), (76, 88, 109, 105, (58, 126, 110)),
    ]
    for x1, y1, x2, y2, col in crates:
        draw.rectangle([x1, y1, x2, y2], fill=(*col, 255), outline=(30, 38, 48, 255))
        draw.rectangle([x2 - 4, y1 + 3, x2 - 2, y1 + 5], fill=(82, 224, 146, 255))
    # Central automated lift column
    draw.rectangle([61, 22, 67, 106], fill=(96, 112, 130, 255))
    draw.rectangle([57, 62, 71, 68], fill=(82, 224, 146, 255))
    img = _add_glow(img, [((56, 56, 72, 74), (82, 224, 146, 135))], 4.0)
    _finish_portrait(img, out_path, accent)


def generate_mine(out_path: Path) -> None:
    accent = (242, 188, 78)
    img, draw = _new_portrait(accent)
    # Rocky terrain & dark mine shaft mouth
    draw.rectangle([0, 92, 127, 127], fill=(64, 52, 44, 255))
    draw.polygon([(40, 92), (88, 92), (96, 127), (32, 127)], fill=(14, 16, 22, 255))
    draw.line([(0, 92), (127, 92)], fill=(104, 86, 72, 255), width=2)
    # Steel drill derrick tower
    draw.polygon([(46, 92), (64, 18), (82, 92)], outline=(146, 162, 180, 255), width=3)
    for y, hw in ((36, 6), (52, 10), (68, 14), (82, 16)):
        draw.line([(64 - hw, y), (64 + hw, y)], fill=(116, 132, 152, 255), width=2)
        draw.line([(64 - hw, y), (64 + hw - 2, y + 12)], fill=(86, 100, 118, 255), width=1)
    # Central bore drill shaft
    draw.rectangle([61, 28, 67, 118], fill=(190, 204, 220, 255))
    for dy in range(96, 118, 6):
        draw.line([(59, dy), (69, dy + 3)], fill=(110, 124, 140, 255), width=2)
    # Ore hopper on left
    draw.polygon([(14, 68), (38, 68), (32, 92), (20, 92)], fill=(76, 88, 104, 255), outline=(128, 144, 164, 255))
    draw.polygon([(18, 68), (26, 60), (35, 68)], fill=(168, 118, 66, 255))
    # Floodlights
    img = _add_glow(img, [((42, 82, 54, 94), (255, 212, 110, 160)), ((74, 82, 86, 94), (255, 212, 110, 160))], 4.5)
    _finish_portrait(img, out_path, accent)


def generate_lab_ug(out_path: Path) -> None:
    accent = (64, 204, 236)
    img, draw = _new_portrait(accent)
    # Cleanroom floor & rear bulkhead
    draw.rectangle([0, 96, 127, 127], fill=(28, 36, 48, 255))
    draw.rectangle([10, 20, 118, 96], fill=(32, 42, 56, 255), outline=(66, 86, 110, 255), width=2)
    # Holographic planet display in center
    draw.ellipse([42, 32, 86, 76], fill=(24, 92, 132, 255), outline=(92, 224, 255, 255), width=2)
    draw.arc([34, 48, 94, 62], start=0, end=360, fill=(132, 240, 255, 220), width=1)
    # Pedestal & curved lab console
    draw.rectangle([52, 78, 76, 96], fill=(58, 72, 90, 255), outline=(104, 124, 148, 255))
    draw.polygon([(22, 96), (106, 96), (114, 114), (14, 114)], fill=(48, 60, 76, 255), outline=(88, 110, 134, 255))
    # Console screens
    draw.rectangle([28, 100, 48, 108], fill=(64, 204, 236, 255))
    draw.rectangle([54, 100, 74, 108], fill=(82, 224, 146, 255))
    draw.rectangle([80, 100, 100, 108], fill=(64, 204, 236, 255))
    img = _add_glow(img, [((36, 26, 92, 82), (64, 204, 236, 125))], 6.0)
    _finish_portrait(img, out_path, accent)


def generate_product_maintenance_parts(out_path: Path) -> None:
    accent = (82, 224, 146)
    img, draw = _new_portrait(accent)
    # Alloy backing plate
    draw.rectangle([18, 18, 110, 110], fill=(28, 36, 48, 255), outline=(66, 84, 104, 255), width=2)
    # Circuit module on bottom-left
    draw.rectangle([26, 68, 66, 102], fill=(24, 78, 66, 255), outline=(82, 224, 146, 255), width=1)
    for px in range(32, 62, 8):
        draw.line([(px, 74), (px, 96)], fill=(120, 238, 176, 220), width=1)
    draw.rectangle([38, 78, 54, 90], fill=(38, 46, 58, 255), outline=(140, 158, 176, 255))
    # Large precision gear on upper-right
    gx, gy = 76, 52
    for i in range(8):
        ang = i * math.pi / 4.0
        tx = gx + math.cos(ang) * 23
        ty = gy + math.sin(ang) * 23
        draw.ellipse([tx - 5, ty - 5, tx + 5, ty + 5], fill=(160, 176, 194, 255))
    draw.ellipse([gx - 20, gy - 20, gx + 20, gy + 20], fill=(138, 154, 174, 255), outline=(202, 216, 232, 255), width=2)
    draw.ellipse([gx - 8, gy - 8, gx + 8, gy + 8], fill=(24, 30, 40, 255), outline=(82, 224, 146, 255), width=2)
    # Smaller gear on upper-left
    gx2, gy2 = 42, 46
    draw.ellipse([gx2 - 12, gy2 - 12, gx2 + 12, gy2 + 12], fill=(116, 134, 154, 255), outline=(182, 198, 214, 255), width=2)
    draw.ellipse([gx2 - 5, gy2 - 5, gx2 + 5, gy2 + 5], fill=(24, 30, 40, 255))
    # Hydraulic wrench diagonal across bottom-right
    draw.line([(72, 98), (100, 74)], fill=(214, 226, 240, 255), width=6)
    draw.ellipse([94, 68, 108, 82], fill=(182, 196, 212, 255))
    draw.ellipse([99, 73, 106, 80], fill=(28, 36, 48, 255))
    _finish_portrait(img, out_path, accent)


def generate_product_roboexplorer(out_path: Path) -> None:
    accent = (64, 204, 236)
    img, draw = _new_portrait(accent)
    # Ground plane
    draw.rectangle([0, 96, 127, 127], fill=(42, 46, 56, 255))
    draw.line([(0, 96), (127, 96)], fill=(78, 92, 110, 255), width=1)
    # Solar wing panels
    draw.polygon([(20, 62), (56, 54), (62, 68), (26, 76)], fill=(32, 74, 126, 255), outline=(96, 168, 228, 255))
    # Rover chassis
    draw.rectangle([38, 66, 94, 84], fill=(182, 194, 208, 255), outline=(72, 86, 104, 255), width=2)
    draw.rectangle([48, 70, 82, 78], fill=(48, 60, 74, 255))
    # Camera mast
    draw.line([(84, 66), (88, 36)], fill=(154, 168, 184, 255), width=4)
    draw.rectangle([78, 28, 100, 40], fill=(198, 210, 224, 255), outline=(72, 86, 104, 255))
    draw.ellipse([91, 31, 97, 37], fill=(64, 204, 236, 255))
    # Dish antenna
    draw.arc([34, 42, 56, 62], start=180, end=330, fill=(210, 222, 236, 255), width=3)
    # 6 wheels (3 visible side profile)
    for wx in (40, 66, 92):
        draw.ellipse([wx - 9, 80, wx + 9, 98], fill=(32, 36, 44, 255), outline=(120, 134, 152, 255), width=2)
        draw.ellipse([wx - 4, 85, wx + 4, 93], fill=(94, 110, 128, 255))
    img = _add_glow(img, [((86, 26, 102, 42), (64, 204, 236, 150))], 4.0)
    _finish_portrait(img, out_path, accent)


def generate_ni_fallback(out_path: Path) -> None:
    accent = (64, 204, 236)
    img, draw = _new_portrait(accent)
    # Clean Outpost colony hexagonal emblem
    cx, cy, r = 64, 64, 34
    pts = [(cx + math.cos(i * math.pi / 3 - math.pi / 6) * r, cy + math.sin(i * math.pi / 3 - math.pi / 6) * r) for i in range(6)]
    draw.polygon(pts, fill=(28, 38, 52, 255), outline=(64, 204, 236, 255), width=2)
    r2 = 22
    pts2 = [(cx + math.cos(i * math.pi / 3 - math.pi / 6) * r2, cy + math.sin(i * math.pi / 3 - math.pi / 6) * r2) for i in range(6)]
    draw.polygon(pts2, outline=(82, 128, 162, 255), width=1)
    draw.ellipse([cx - 8, cy - 8, cx + 8, cy + 8], fill=(64, 204, 236, 255))
    img = _add_glow(img, [((cx - 14, cy - 14, cx + 14, cy + 14), (64, 204, 236, 110))], 4.0)
    _finish_portrait(img, out_path, accent)


def main() -> None:
    repo_root = Path(__file__).resolve().parent.parent
    md_png = repo_root / "assets" / "structures" / "mass_driver.png"
    md_sprite = repo_root / "assets" / "structures" / "mass_driver.sprite"
    banner_png = repo_root / "assets" / "ui" / "interface" / "victory_banner.png"
    ui_dir = repo_root / "assets" / "ui" / "interface"

    generate_mass_driver_png(md_png)
    generate_mass_driver_sprite(md_sprite)
    generate_victory_banner(banner_png)

    portraits = [
        (generate_factory_seed, ui_dir / "factory_seed.png"),
        (generate_factory_ag, ui_dir / "factory_ag.png"),
        (generate_factory_ug, ui_dir / "factory_ug.png"),
        (generate_warehouse, ui_dir / "warehouse.png"),
        (generate_mine, ui_dir / "mine.png"),
        (generate_lab_ug, ui_dir / "lab_ug.png"),
        (generate_product_maintenance_parts, ui_dir / "product_maintenance_parts.png"),
        (generate_product_roboexplorer, ui_dir / "product_roboexplorer.png"),
        (generate_ni_fallback, ui_dir / "ni.png"),
    ]
    for fn, path in portraits:
        fn(path)

    for p in (md_png, md_sprite, banner_png, *(path for _, path in portraits)):
        print(f"Generated {p.relative_to(repo_root)} ({p.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
