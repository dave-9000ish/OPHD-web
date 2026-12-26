#!/usr/bin/env python3
"""Generate 1200x630 Open Graph / Twitter social share title card for OutpostHD Web Edition."""

from __future__ import annotations

from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_PATH = REPO_ROOT / "web" / "public" / "og-card.png"

WIDTH, HEIGHT = 1200, 630

BG_DARK = (11, 15, 22)
SURFACE = (18, 25, 36, 220)
BORDER = (48, 66, 92, 235)
ACCENT = (64, 204, 236)
GREEN = (82, 224, 146)
TEXT = (238, 244, 252)
MUTED = (162, 180, 204)


def load_font(filename: str, size: int) -> ImageFont.FreeTypeFont:
    font_path = REPO_ROOT / "data" / "fonts" / filename
    return ImageFont.truetype(str(font_path), size)


def cover_crop(im: Image.Image, target_w: int, target_h: int) -> Image.Image:
    src_w, src_h = im.size
    scale = max(target_w / src_w, target_h / src_h)
    new_w, new_h = int(round(src_w * scale)), int(round(src_h * scale))
    resized = im.resize((new_w, new_h), Image.Resampling.LANCZOS)
    left = (new_w - target_w) // 2
    top = (new_h - target_h) // 2
    return resized.crop((left, top, left + target_w, top + target_h))


def draw_pill(
    draw: ImageDraw.ImageDraw,
    x: int,
    y: int,
    text: str,
    font: ImageFont.FreeTypeFont,
    fill: tuple[int, int, int, int],
    outline: tuple[int, int, int, int],
    text_color: tuple[int, int, int],
    pad_x: int = 16,
    pad_y: int = 8,
) -> int:
    bbox = draw.textbbox((0, 0), text, font=font)
    tw = bbox[2] - bbox[0]
    th = bbox[3] - bbox[1]
    w = tw + pad_x * 2
    h = th + pad_y * 2
    draw.rounded_rectangle([x, y, x + w, y + h], radius=h // 2, fill=fill, outline=outline, width=2)
    draw.text((x + pad_x, y + pad_y - bbox[1]), text, font=font, fill=text_color)
    return w


def main() -> None:
    canvas = Image.new("RGBA", (WIDTH, HEIGHT), BG_DARK + (255,))

    # Subtle blended backdrop from mainmenu.png
    bg_path = REPO_ROOT / "data" / "sys" / "mainmenu.png"
    if bg_path.exists():
        bg = cover_crop(Image.open(bg_path).convert("RGBA"), WIDTH, HEIGHT)
        bg = bg.filter(ImageFilter.GaussianBlur(radius=3))
        dark_overlay = Image.new("RGBA", (WIDTH, HEIGHT), (8, 12, 18, 165))
        canvas = Image.alpha_composite(canvas, bg)
        canvas = Image.alpha_composite(canvas, dark_overlay)

    # Single Mars globe frame cropped from 16x16 sprite sheet on the right with subtle atmospheric glow
    planet_path = REPO_ROOT / "data" / "planets" / "planet_c.png"
    if planet_path.exists():
        sheet = Image.open(planet_path).convert("RGBA")
        frame_size = sheet.width // 16
        mars_frame = sheet.crop((frame_size * 2, 0, frame_size * 3, frame_size))
        globe_size = 460
        planet = mars_frame.resize((globe_size, globe_size), Image.Resampling.LANCZOS)
        planet = planet.filter(ImageFilter.UnsharpMask(radius=1.2, percent=65, threshold=3))
        px, py = 748, (HEIGHT - globe_size) // 2 + 8

        # Soft cyan-amber rim glow
        glow = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow)
        gd.ellipse(
            [px - 28, py - 28, px + globe_size + 28, py + globe_size + 28],
            fill=(64, 204, 236, 44),
        )
        gd.ellipse(
            [px + 10, py + 10, px + globe_size + 36, py + globe_size + 36],
            fill=(235, 130, 72, 40),
        )
        glow = glow.filter(ImageFilter.GaussianBlur(radius=38))
        canvas = Image.alpha_composite(canvas, glow)
        canvas.alpha_composite(planet, (px, py))

    # Left-to-right scrim so typography has strong contrast over any backdrop
    scrim = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    sd = ImageDraw.Draw(scrim)
    for x in range(WIDTH):
        t = min(1.0, max(0.0, (x - 420) / 560.0))
        alpha = int(232 * (1.0 - t) + 55 * t)
        sd.line([(x, 0), (x, HEIGHT)], fill=(10, 14, 21, alpha))
    canvas = Image.alpha_composite(canvas, scrim)

    draw = ImageDraw.Draw(canvas, "RGBA")

    # Outer obsidian border + top accent bar
    draw.rectangle([0, 0, WIDTH - 1, HEIGHT - 1], outline=(46, 62, 86, 255), width=2)
    draw.rectangle([0, 0, WIDTH, 6], fill=ACCENT + (255,))

    # Fonts
    f_eyebrow = load_font("opensans-bold.ttf", 17)
    f_title = load_font("opensans-bold.ttf", 84)
    f_sub = load_font("opensans.ttf", 28)
    f_pill = load_font("opensans-bold.ttf", 17)
    f_footer = load_font("opensans-bold.ttf", 24)
    f_footer_sub = load_font("opensans.ttf", 18)

    left_x = 72

    # Eyebrow pill
    draw_pill(
        draw,
        left_x,
        118,
        "WEB EDITION  •  PLAY IN BROWSER",
        f_eyebrow,
        fill=(16, 40, 56, 225),
        outline=ACCENT + (200,),
        text_color=ACCENT,
        pad_x=18,
        pad_y=9,
    )

    # Main title
    draw.text((left_x - 2, 178), "OUTPOST HD", font=f_title, fill=TEXT)

    # Accent underline bar
    draw.rounded_rectangle([left_x, 286, left_x + 128, 293], radius=3, fill=ACCENT + (255,))

    # Subtitle
    sub_lines = [
        "Colonize a hostile world — from",
        "Seed Lander to Mass Driver.",
    ]
    for i, line in enumerate(sub_lines):
        draw.text((left_x, 316 + i * 38), line, font=f_sub, fill=MUTED)

    # Feature pills
    pill_y = 424
    cx = left_x
    pills = [
        ("Space Program & Mass Driver", (20, 42, 34, 225), GREEN + (185,), GREEN),
        ("Colony Events", (20, 34, 48, 225), ACCENT + (175,), TEXT),
        ("Ambient Soundtrack", (20, 34, 48, 225), BORDER, MUTED),
    ]
    for label, fill, outline, tcol in pills:
        w = draw_pill(draw, cx, pill_y, label, f_pill, fill, outline, tcol, pad_x=16, pad_y=8)
        cx += w + 12

    # Bottom footer bar
    draw.line([(left_x, 514), (710, 514)], fill=(48, 66, 92, 200), width=2)
    draw.ellipse([left_x, 540, left_x + 12, 552], fill=ACCENT + (255,))
    draw.text((left_x + 22, 531), "outpost.9000ish.uk", font=f_footer, fill=TEXT)
    draw.text((left_x + 286, 536), "WebAssembly + WebGL  ·  Mobile & Desktop", font=f_footer_sub, fill=MUTED)

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    canvas.convert("RGB").save(OUT_PATH, "PNG", optimize=True)
    size_kb = OUT_PATH.stat().st_size / 1024
    print(f"Generated {OUT_PATH.relative_to(REPO_ROOT)} ({WIDTH}x{HEIGHT}, {size_kb:.1f} KiB)")


if __name__ == "__main__":
    main()
