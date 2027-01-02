#!/usr/bin/env python3
"""Pack rendered 512x512 HD Blender tube and road frames into compact 256x128 atlases
and update assets/structures/{tubes,tubes_ug,roads}.sprite.

- assets/structures/tubes_hd.png: 1024x768 (4x6 grid of 256x128, 22 frames: 11 surface + 11 ug)
- assets/structures/roads_hd.png: 1536x1024 (6x8 grid of 256x128, 45 frames: 15x3 wear states)
"""

from __future__ import annotations

from pathlib import Path
import sys
from PIL import Image, ImageFilter

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import bc3_style

REPO_ROOT = SCRIPT_DIR.parent.parent
TUBE_FRAMES = REPO_ROOT / ".build" / "blender_frames" / "tubes_hd"
ROAD_FRAMES = REPO_ROOT / ".build" / "blender_frames" / "roads_hd"
STRUCT_DIR = REPO_ROOT / "assets" / "structures"

TUBE_VARIANTS = [
    "intersection",
    "right",
    "left",
    "bend-ne",
    "bend-es",
    "bend-sw",
    "bend-wn",
    "tee-nes",
    "tee-esw",
    "tee-swn",
    "tee-wne",
]

ROAD_VARIANTS = [
    "intersection",
    "right",
    "left",
    "bend-ne",
    "bend-es",
    "bend-sw",
    "bend-wn",
    "diagonal-ne",
    "diagonal-es",
    "diagonal-sw",
    "diagonal-wn",
    "tee-nes",
    "tee-esw",
    "tee-swn",
    "tee-wne",
]


def load_and_downscale_tile(path: Path, sharpen_percent: int = 105, shadow_scale: float = 1.0) -> Image.Image:
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    if (w, h) != (512, 512):
        raise ValueError(f"Expected 512x512 render for {path}, got {w}x{h}")

    # Verify non-transparent pixels fit inside the bottom half y=[256..512]
    bbox = im.getbbox()
    if bbox and bbox[1] < 252:
        print(f"WARNING: {path.name} extends above bottom half: min_y={bbox[1]} (clamping crop to 256..512)")

    cropped = im.crop((0, 256, 512, 512))
    down = cropped.resize((256, 128), Image.Resampling.LANCZOS)

    # Sharpen RGB without ringing alpha channel
    r, g, b, a = down.split()
    rgb = Image.merge("RGB", (r, g, b)).filter(
        ImageFilter.UnsharpMask(radius=1.0, percent=sharpen_percent, threshold=2)
    )
    a_clean = a.point(lambda v: 0 if v < 6 else v)
    tile = Image.merge("RGBA", (*rgb.split(), a_clean))
    if shadow_scale < 0.999:
        px = tile.load()
        for y in range(128):
            for x in range(256):
                tr, tg, tb, ta = px[x, y]
                if 0 < ta < 165 and tr < 22 and tg < 22 and tb < 22:
                    px[x, y] = (tr, tg, tb, int(round(ta * shadow_scale)))
    return bc3_style.stylize_bc3_frame(tile)


def save_quantized_atlas(atlas: Image.Image, out_path: Path) -> int:
    return bc3_style.save_bc3_indexed_png(atlas, out_path, opaque_colors=128)


def pack_tubes() -> None:
    cols, rows = 4, 6
    atlas = Image.new("RGBA", (cols * 256, rows * 128), (0, 0, 0, 0))
    coords: dict[tuple[str, str], tuple[int, int]] = {}

    idx = 0
    for layer in ("surf", "ug"):
        for v in TUBE_VARIANTS:
            src = TUBE_FRAMES / f"{layer}_{v}.png"
            tile = load_and_downscale_tile(src, sharpen_percent=65)
            gx = (idx % cols) * 256
            gy = (idx // cols) * 128
            atlas.paste(tile, (gx, gy))
            coords[(layer, v)] = (gx, gy)
            idx += 1

    out_png = STRUCT_DIR / "tubes_hd.png"
    size_b = save_quantized_atlas(atlas, out_png)
    print(f"Packed {out_png.name}: {atlas.size[0]}x{atlas.size[1]}, {size_b / 1024:.1f} KiB")

    # Write tubes.sprite and tubes_ug.sprite
    for layer, sprite_name in (("surf", "tubes.sprite"), ("ug", "tubes_ug.sprite")):
        ix, iy = coords[(layer, "intersection")]
        lines = [
            '<sprite version="0.99">',
            '\t<imagesheet id="main" src="tubes_hd.png" />',
            "",
            '\t<action name="construction">',
            f'\t\t<frame sheetid="main" x="{ix}" y="{iy}" width="256" height="128" anchorx="0" anchory="0" />',
            "\t</action>",
            "",
            '\t<action name="operational">',
            f'\t\t<frame sheetid="main" x="{ix}" y="{iy}" width="256" height="128" anchorx="0" anchory="0" />',
            "\t</action>",
        ]
        for v in TUBE_VARIANTS:
            vx, vy = coords[(layer, v)]
            lines.extend([
                "",
                f'\t<action name="{v}">',
                f'\t\t<frame sheetid="main" x="{vx}" y="{vy}" width="256" height="128" anchorx="0" anchory="0" />',
                "\t</action>",
            ])
        lines.append("</sprite>\n")
        (STRUCT_DIR / sprite_name).write_text("\n".join(lines), encoding="utf-8")
        print(f"Updated {sprite_name}")


def pack_roads() -> None:
    cols, rows = 6, 8
    atlas = Image.new("RGBA", (cols * 256, rows * 128), (0, 0, 0, 0))
    coords: dict[tuple[str, str], tuple[int, int]] = {}

    idx = 0
    for state in ("intact", "decayed", "destroyed"):
        for v in ROAD_VARIANTS:
            src = ROAD_FRAMES / f"{state}_{v}.png"
            tile = load_and_downscale_tile(src, sharpen_percent=80, shadow_scale=0.72)
            gx = (idx % cols) * 256
            gy = (idx // cols) * 128
            atlas.paste(tile, (gx, gy))
            coords[(state, v)] = (gx, gy)
            idx += 1

    out_png = STRUCT_DIR / "roads_hd.png"
    size_b = save_quantized_atlas(atlas, out_png)
    print(f"Packed {out_png.name}: {atlas.size[0]}x{atlas.size[1]}, {size_b / 1024:.1f} KiB")

    ix, iy = coords[("intact", "intersection")]
    dx, dy = coords[("destroyed", "intersection")]
    lines = [
        '<sprite version="0.99">',
        '\t<imagesheet id="main" src="roads_hd.png" />',
        '\t<imagesheet id="construction" src="construction_01.png" />',
        "",
        '\t<action name="construction">',
        '\t\t<frame sheetid="construction" x="0" y="0" width="128" height="128" anchorx="0" anchory="64" />',
        "\t</action>",
        "",
        '\t<action name="operational">',
        f'\t\t<frame sheetid="main" x="{ix}" y="{iy}" width="256" height="128" anchorx="0" anchory="0" />',
        "\t</action>",
        "",
        '\t<action name="destroyed">',
        f'\t\t<frame sheetid="main" x="{dx}" y="{dy}" width="256" height="128" anchorx="0" anchory="0" />',
        "\t</action>",
    ]
    for state, suffix in (("intact", ""), ("decayed", "-decayed"), ("destroyed", "-destroyed")):
        for v in ROAD_VARIANTS:
            vx, vy = coords[(state, v)]
            lines.extend([
                "",
                f'\t<action name="{v}{suffix}">',
                f'\t\t<frame sheetid="main" x="{vx}" y="{vy}" width="256" height="128" anchorx="0" anchory="0" />',
                "\t</action>",
            ])
    lines.append("</sprite>\n")
    (STRUCT_DIR / "roads.sprite").write_text("\n".join(lines), encoding="utf-8")
    print("Updated roads.sprite")


if __name__ == "__main__":
    pack_tubes()
    pack_roads()
