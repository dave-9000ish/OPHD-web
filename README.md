# OutpostHD Web Edition (`OPHD-web`)

Playable browser edition of **OutpostHD** (compiled to WebAssembly + WebGL via Emscripten), extended with seamless procedural planetary terrain, Colony Telemetry, an interactive Tech Tree, Colony Events, Space Program & Mass Driver victory, Planetary Terraforming, and Rebel Colony diplomacy.

- **Play live:** https://outpost.9000ish.uk
- **Canonical repo (forks, issues, PRs):** https://github.com/dave-9000ish/OPHD-web
- **Companion procedural asset toolkit:** https://github.com/dave-9000ish/ophd-asset-tools

> **Upstream attribution:** OutpostHD is created and maintained by Leeor Dicker and the Outpost Universe team at **[OutpostUniverse/OPHD](https://github.com/OutpostUniverse/OPHD)**. This is an unofficial community edition preserving full git history under the [BSD 3-Clause License](LICENSE.md). Clean engine bugfixes are tracked separately for upstream PRs via [dave-9000ish/OPHD](https://github.com/dave-9000ish/OPHD).

---

## Key Additions vs. Upstream

- **Browser Port (`web/`, Emscripten + WebGL2/GLES2):** Persistent IndexedDB saves, `.xml` / `.zip` export & import, touch inspect & zoom support, top-right Colony Guide button, and fullscreen viewport.
- **Seamless Procedural Terrain (`assets/tsets_hd/`):** `2048x1024` toroidal tilesets for Mars (*Iani Chaos*), Ganymede (*Uruk Sulcus / Galileo Regio*), and Mercury (*Ray Crater Plains*) with organic 4-bitmask edge blending and a live **Seamless / Classic** toggle.
- **Colony UX & Analytics:** Colony Telemetry charts & sparklines, interactive Tech Tree visualization, drag-build placement for Dozers / Tubes / Roads, round-trip animated ore haulers (wheeled + hexapod walkers), structure aging/damage indicators, and Colony Guide handbook.
- **Extended Gameplay & Endgame:** Colony Events, Space Program & Mass Driver victory, Planetary Terraforming & crater-lake hydrology (with hard sci-fi seawalls and reforestation), Rebel Colony diplomacy, CHAP air rationing, and Smelter intake caps.
- **Procedural Audio (`audio/`):** 5 ambient stereo Ogg Vorbis tracks + 17 tactile gameplay SFX.

---

## Getting Started

### Clone (including submodules)

```sh
git clone --recursive https://github.com/dave-9000ish/OPHD-web.git
cd OPHD-web
```

If you cloned without `--recursive`:

```sh
git submodule update --init
```

### Native Linux Build & Tests

Dependencies: `build-essential`, `pkg-config`, `libsdl2-dev`, `libsdl2-image-dev`, `libsdl2-ttf-dev`, `libsdl2-mixer-dev`, `libglew-dev`, `libgl-dev`, `libgtest-dev`, `libgmock-dev` (or run `make --directory nas2d-core/ install-dependencies` plus `libgtest-dev libgmock-dev`).

```sh
WARN_EXTRA="-Werror" make -j$(nproc) --keep-going check
make run
```

`make check` requires Python 3. It runs the unit tests, [gameplay scenarios](testGameplay/Colony.test.cpp), and a 30-turn Mars playthrough. Use `make checkGameplay` to run just the scenarios and playthrough.

### Headless Playthrough & Balance Driver

For longer balance tests, run a [multi-seed sweep](tools/headless_driver/README.md#parallel-multi-seed-sweep). Skip the build step if you just ran `make check`.

```sh
WARN_EXTRA="-Werror" make -j$(nproc) --keep-going driver
python3 tools/headless_driver/run_sweep.py --seeds 1 2 3 --planet mars --turns 500
```

### WebAssembly Build

Requires [Emscripten SDK](https://emscripten.org/) (sourced or at `~/.emsdk/emsdk_env.sh`), Python 3 with `Pillow`, and `ffmpeg` (with `libvorbis`):

```sh
python3 tools/build_web.py
```

Outputs `web/public/ophd.{js,wasm,data}` (gitignored). When deploying or testing web changes, keep `ophd.data` strictly below Cloudflare Workers' 25 MiB per-asset limit (target <= 24 MiB) and bump the `?v=N` cache-buster in `web/public/index.html`.

---

## Contributing & AI Agents

Fork **[dave-9000ish/OPHD-web](https://github.com/dave-9000ish/OPHD-web)**, branch from `main`, and open pull requests against `dave-9000ish/OPHD-web:main`.

Before opening a PR (human or AI coding agent), please read **[AGENTS.md](AGENTS.md)** for repository boundaries, `-Werror` verification rules, pure-ASCII C++ requirements, and asset guardrails.
