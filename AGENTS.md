# AGENTS.md — Contributor & Coding Agent Guide

Canonical repo: **`dave-9000ish/OPHD-web`** (`main` branch).
If you are pointing an AI agent at this repository, fork `dave-9000ish/OPHD-web` and open pull requests against **`dave-9000ish/OPHD-web:main`** (never against `OutpostUniverse/OPHD`).

## 1. Repository Boundaries

- **Do NOT modify submodules** (`data/` or `nas2d-core/`). Put all custom art in `assets/` and custom audio in `audio/` so upstream submodules stay clean and syncable.
- **Do NOT commit generated web binaries** (`web/public/ophd.js`, `web/public/ophd.wasm`, `web/public/ophd.data`) or local `.xml` savegames.
- **Do NOT hardcode local user paths** (e.g., `/home/<user>/...`) in any script or source file. Use `Path(__file__).resolve().parent` or CLI flags.
- **Cloudflare deployments are maintainer-only.** Do not add secrets or deploy steps targeting production/staging in PRs.

## 2. Required Verification Before Opening a PR

1. **Native build and tests with `-Werror` (required for all C++ changes)**
   ```sh
   WARN_EXTRA="-Werror" make -j$(nproc) --keep-going check
   ```
   `make check` runs the unit tests and `checkGameplay`, including the gameplay scenarios and a 30-turn Mars survival check. The sweep runner requires Python 3. All tests must pass and the build must produce zero warnings or errors.
2. **WebAssembly build (required if touching `web/`, `#ifdef __EMSCRIPTEN__`, `tools/build_web.py`, or `assets/`/`audio/`):**
   ```sh
   python3 tools/build_web.py
   ```
   - Confirm `web/public/ophd.data` stays strictly under **24 MiB** (Cloudflare Workers enforces a 25 MiB per-asset cap).
   - Bump the `?v=N` cache-buster query string in `web/public/index.html` (`locateFile` and `<script async src="/ophd.js?v=N">`) when shipping web or asset changes.
3. **Longer headless simulations (recommended for balance, turn-loop, or save changes)**

   `make check` builds the driver. This example runs two Mars colonies for up to 120 turns each.
   ```sh
   python3 tools/headless_driver/run_sweep.py --seeds 1 2 --turns 120
   ```
   Add `--require-survival` to apply the same pass criteria as CI. See the [driver guide](tools/headless_driver/README.md) for single runs, sweeps, and save loading.
4. **Pure ASCII in C++ files:** Keep all `.h` and `.cpp` files under `appOPHD/`, `libOPHD/`, `libControls/`, `testGameplay/`, and `tools/headless_driver/` strictly ASCII (upstream `©` `U+00A9` in existing headers is tolerated by CI).

## 3. Code & PR Conventions

- **Keep PRs focused and small** — one fix or feature per PR, with a clear description of how it was tested.
- **Check `git status` and `git submodule status`** before committing to ensure no untracked save files, scratch renders, or submodule changes slipped in.
- **UI & rendering:** Test layout changes against narrow viewports (`~375px` mobile width) as well as desktop (`1280x800`), especially when modifying `web/public/index.html`.
- **Procedural asset tools:** Standalone math-based generators live in [dave-9000ish/ophd-asset-tools](https://github.com/dave-9000ish/ophd-asset-tools).
- **Upstream-worthy bugfixes:** If a fix applies cleanly to vanilla OutpostHD with zero Web Edition dependencies, note that in the PR description so it can also be cherry-picked to `OutpostUniverse/OPHD`.
