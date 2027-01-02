#!/usr/bin/env python3
"""Build OutpostHD WebAssembly bundle (Emscripten + WebGL / GLES2) for Cloudflare Workers."""

from __future__ import annotations

import concurrent.futures
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
STAGE_DIR = REPO_ROOT / ".build" / "web_stage"
OBJ_DIR = REPO_ROOT / ".build" / "web_obj"
OUT_DIR = REPO_ROOT / "web" / "public"
EMSDK_ENV = Path.home() / ".emsdk" / "emsdk_env.sh"

MAX_CLOUDFLARE_BYTES = 24 * 1024 * 1024  # Strictly under 25 MiB per-asset limit


def split_terrain_sheets() -> None:
    # Some WebGL contexts limit textures to 2048 pixels per side.
    terrain = STAGE_DIR / "assets" / "tsets_hd"
    if not terrain.is_dir():
        return
    for path in sorted(terrain.glob("*.png")):
        with Image.open(path) as sheet:
            w, h = sheet.size
            if (w, h) == (4096, 2048):
                left = sheet.crop((0, 0, 2048, 2048))
                right = sheet.crop((2048, 0, 4096, 2048))
                left.save(path, optimize=True)
                right.save(terrain / f"{path.stem}_hi.png", optimize=True)
            elif w > 2048 or h > 2048:
                raise ValueError(f"Terrain sheet {path} exceeds WebGL 2048px limit: {w}x{h}")


def stage_assets() -> None:
    print("[1/3] Staging and optimizing web assets...")
    if STAGE_DIR.exists():
        shutil.rmtree(STAGE_DIR)
    STAGE_DIR.mkdir(parents=True, exist_ok=True)

    def ignore_data(directory: str, names: list[str]) -> set[str]:
        ignored = set()
        if ".git" in names:
            ignored.add(".git")
        if Path(directory) == REPO_ROOT / "data":
            for unused in ("topicicons.png", "categoryicons.png"):
                if unused in names:
                    ignored.add(unused)
        return ignored

    shutil.copytree(REPO_ROOT / "data", STAGE_DIR / "data", ignore=ignore_data)
    shutil.copytree(REPO_ROOT / "assets", STAGE_DIR / "assets")
    shutil.copytree(REPO_ROOT / "audio", STAGE_DIR / "audio")
    split_terrain_sheets()

    # Re-encode large upstream music tracks for web delivery (data/ submodule stays untouched)
    for track in ("mars.ogg", "menu.ogg"):
        src = STAGE_DIR / "data" / "music" / track
        if src.exists():
            tmp = src.with_suffix(".tmp.ogg")
            subprocess.run(
                ["ffmpeg", "-y", "-i", str(src), "-c:a", "libvorbis", "-q:a", "1", "-ar", "44100", str(tmp)],
                check=True,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            tmp.replace(src)
            print(f"  Re-encoded data/music/{track} -> {src.stat().st_size // 1024} KiB")

    # Quantize the 5 largest PNGs while preserving exact pixel dimensions
    big_pngs = [
        STAGE_DIR / "data" / "planets" / "planet_c.png",
        STAGE_DIR / "data" / "planets" / "planet_d.png",
        STAGE_DIR / "data" / "planets" / "planet_e.png",
        STAGE_DIR / "data" / "sys" / "mainmenu.png",
        STAGE_DIR / "data" / "sys" / "ophd_large.png",
        STAGE_DIR / "assets" / "ui" / "tech_topics.png",
    ]
    for path in big_pngs:
        if not path.exists():
            continue
        before = path.stat().st_size
        im = Image.open(path).convert("RGBA")
        quantized = im.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.FLOYDSTEINBERG)
        quantized.save(path, "PNG", optimize=True)
        after = path.stat().st_size
        print(f"  Quantized {path.relative_to(STAGE_DIR)}: {before // 1024} KiB -> {after // 1024} KiB")

    # Generate favicons from data/sys/ophd_large.png
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    icon_src = REPO_ROOT / "data" / "sys" / "ophd_large.png"
    if icon_src.exists():
        icon = Image.open(icon_src).convert("RGBA")
        icon.resize((32, 32), Image.Resampling.LANCZOS).save(OUT_DIR / "favicon-32.png", "PNG", optimize=True)
        icon.resize((180, 180), Image.Resampling.LANCZOS).save(OUT_DIR / "apple-touch-icon.png", "PNG", optimize=True)
        icon.resize((32, 32), Image.Resampling.LANCZOS).save(OUT_DIR / "favicon.ico", format="ICO", sizes=[(16, 16), (32, 32)])

    total_bytes = sum(p.stat().st_size for p in STAGE_DIR.rglob("*") if p.is_file())
    print(f"  Total staged assets: {total_bytes / (1024 * 1024):.2f} MiB")


def collect_sources() -> list[Path]:
    sources: list[Path] = []
    for p in sorted((REPO_ROOT / "nas2d-core" / "NAS2D").rglob("*.cpp")):
        if p.name == "RendererOpenGL.cpp":
            continue
        sources.append(p)
    for folder in ("libOPHD", "libControls", "appOPHD"):
        sources.extend(sorted((REPO_ROOT / folder).rglob("*.cpp")))
    sources.append(REPO_ROOT / "web" / "RendererWebGL.cpp")
    return sources


def emcc_command_env() -> dict[str, str]:
    env = os.environ.copy()
    if EMSDK_ENV.exists():
        out = subprocess.check_output(
            ["bash", "-c", f"source '{EMSDK_ENV}' >/dev/null 2>&1 && env -0"],
            text=False,
        )
        env = {}
        for item in out.split(b"\0"):
            if b"=" in item:
                k, v = item.split(b"=", 1)
                env[k.decode()] = v.decode()
    return env


def is_up_to_date(src: Path, obj: Path, dep: Path) -> bool:
    if not obj.exists() or not dep.exists():
        return False
    obj_mtime = obj.stat().st_mtime
    if src.stat().st_mtime > obj_mtime:
        return False
    try:
        raw = dep.read_text(encoding="utf-8", errors="replace").replace("\\\n", " ")
        if ":" not in raw:
            return False
        deps_part = raw.split(":", 1)[1]
        for token in deps_part.split():
            p = Path(token)
            if not p.exists() or p.stat().st_mtime > obj_mtime:
                return False
    except OSError:
        return False
    return True


def compile_one(args: tuple[Path, Path, dict[str, str], list[str]]) -> Path:
    src, obj, env, flags = args
    obj.parent.mkdir(parents=True, exist_ok=True)
    dep = obj.with_suffix(".d")
    # Incremental skip only when source and all header dependencies are unchanged
    if is_up_to_date(src, obj, dep):
        return obj
    cmd = ["em++", *flags, "-MMD", "-MP", "-MF", str(dep), "-c", str(src), "-o", str(obj)]
    res = subprocess.run(cmd, env=env, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"Failed compiling {src.relative_to(REPO_ROOT)}:\n{res.stderr}")
    return obj


def build_wasm() -> None:
    print("[2/3] Compiling C++23 sources to WebAssembly...")
    env = emcc_command_env()
    sources = collect_sources()

    flags = [
        "-O3",
        "-std=c++23",
        "-DNDEBUG",
        f"-I{REPO_ROOT / 'web' / 'shims'}",
        f"-I{REPO_ROOT}",
        f"-I{REPO_ROOT / 'nas2d-core'}",
        "-sUSE_SDL=2",
        "-sUSE_SDL_IMAGE=2",
        "-sUSE_SDL_TTF=2",
        "-sUSE_SDL_MIXER=2",
        "-sDISABLE_EXCEPTION_CATCHING=0",
        "-Wno-deprecated-declarations",
    ]

    OBJ_DIR.mkdir(parents=True, exist_ok=True)
    tasks: list[tuple[Path, Path, dict[str, str], list[str]]] = []
    for src in sources:
        rel = src.relative_to(REPO_ROOT)
        obj = OBJ_DIR / rel.with_suffix(".o")
        tasks.append((src, obj, env, flags))

    jobs = max(1, os.cpu_count() or 4)
    print(f"  Compiling {len(tasks)} translation units with {jobs} workers...")
    objs: list[Path] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        for i, obj in enumerate(pool.map(compile_one, tasks), 1):
            objs.append(obj)
            if i % 25 == 0 or i == len(tasks):
                print(f"    {i}/{len(tasks)}")

    print("[3/3] Linking web/public/ophd.{js,wasm,data}...")
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    link_cmd = [
        "em++",
        "-O3",
        *[str(o) for o in objs],
        "-o", str(OUT_DIR / "ophd.js"),
        "-sUSE_SDL=2",
        "-sUSE_SDL_IMAGE=2",
        "-sSDL2_IMAGE_FORMATS=[\"png\"]",
        "-sUSE_SDL_TTF=2",
        "-sUSE_SDL_MIXER=2",
        "-sSDL2_MIXER_FORMATS=[\"ogg\"]",
        "-sFULL_ES2=1",
        "-sALLOW_MEMORY_GROWTH=1",
        "-sINITIAL_MEMORY=134217728",
        "-sSTACK_SIZE=2097152",
        "-sDISABLE_EXCEPTION_CATCHING=0",
        "-lidbfs.js",
        "-sEXPORTED_RUNTIME_METHODS=[\"FS\",\"IDBFS\"]",
        "--preload-file", f"{STAGE_DIR / 'data'}@/data",
        "--preload-file", f"{STAGE_DIR / 'assets'}@/assets",
        "--preload-file", f"{STAGE_DIR / 'audio'}@/audio",
    ]
    res = subprocess.run(link_cmd, env=env, capture_output=True, text=True)
    if res.returncode != 0:
        print(res.stdout)
        print(res.stderr, file=sys.stderr)
        sys.exit(res.returncode)

    print("Build outputs:")
    for name in ("ophd.js", "ophd.wasm", "ophd.data"):
        p = OUT_DIR / name
        size = p.stat().st_size
        print(f"  {p.relative_to(REPO_ROOT)}: {size / (1024 * 1024):.2f} MiB")
        if size >= MAX_CLOUDFLARE_BYTES:
            raise RuntimeError(f"{name} ({size} bytes) exceeds 24 MiB safety limit!")


def main() -> None:
    if "--skip-stage" not in sys.argv:
        stage_assets()
    build_wasm()
    print("WebAssembly build complete.")


if __name__ == "__main__":
    main()
