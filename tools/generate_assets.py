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


def main() -> None:
    repo_root = Path(__file__).resolve().parent.parent
    md_png = repo_root / "assets" / "structures" / "mass_driver.png"
    md_sprite = repo_root / "assets" / "structures" / "mass_driver.sprite"
    banner_png = repo_root / "assets" / "ui" / "interface" / "victory_banner.png"

    generate_mass_driver_png(md_png)
    generate_mass_driver_sprite(md_sprite)
    generate_victory_banner(banner_png)

    for p in (md_png, md_sprite, banner_png):
        print(f"Generated {p.relative_to(repo_root)} ({p.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
