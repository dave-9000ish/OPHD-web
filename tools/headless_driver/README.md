# Headless Playthrough Driver (`tools/headless_driver/`)

A deterministic, rule-based C++ playthrough bot linked directly against the real OutpostHD simulation (`appOPHD` + `libOPHD` + `libControls` + `NAS2D` using `RendererNull` and `MixerNull`). No LLM is in the loop — a full 500-turn Mars run typically completes in ~10–15 seconds.

## Build

```sh
WARN_EXTRA="-Werror" make -j$(nproc) --keep-going driver
```

Outputs `.build/Linux/x86_64/Debug/headless_driver/headless_driver`.

## Gameplay tests

Run `WARN_EXTRA="-Werror" make -j$(nproc) checkGameplay` from the repository root to run the GoogleTest scenarios in `testGameplay/` and the original 30-turn Mars playthrough on medium difficulty with seed 1. The playthrough must reach victory or finish all 30 turns with a living colony. Both checks also run under `make check`.

Use `make checkGameplay GTEST_OPTIONS=--gtest_filter=Colony.*Maintenance*` to select individual GoogleTest cases. The seeded playthrough still runs. The sweep runner reports outcomes for exploratory runs and accepts `--require-survival` for the same failure conditions as CI.

## Single Run Examples

Run from the repository root so `data/`, `assets/`, and `audio/` mount cleanly:

```sh
# Deterministic 500-turn seeded run
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  .build/Linux/x86_64/Debug/headless_driver/headless_driver \
  --seed 42 --turns 500 --planet mars --difficulty medium

# Continue from an existing XML save for 100 turns
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  .build/Linux/x86_64/Debug/headless_driver/headless_driver \
  --seed 42 --load-save path/to/save.xml --turns 100
```

Run `--help` for all options (`--seed`, `--turns`, `--difficulty`, `--planet`, `--style`, `--load-save`, `--profile`). All flags also accept `BENCH_*` environment-variable fallbacks.

## Parallel Multi-Seed Sweep

```sh
python3 tools/headless_driver/run_sweep.py \
  --seeds 1 2 3 4 --difficulties medium hard --planet mars --turns 500 \
  --out /tmp/ophd_sweep.json
```

Prints a compact table summarizing `Seed`, `Diff`, `Planet`, `Outcome`, `Turn`, `Pop(Pk/End)`, `Mor(Min/Avg/End)`, `CrimePk`, `Techs`, `Sats`, `TF%`, and runtime.

## `RESULT_JSON` Output

Each run emits one machine-readable `RESULT_JSON:{...}` line containing:
- Run identity: `seed`, `profile`, `planet`, `difficulty`, `style`, `outcome` (`VICTORY`, `SURVIVED_<N>`, `COLLAPSED`, or `CONTINUED_OK`), `start_turn`, `end_turn`
- Colony health: `start_pop`, `pop_final`, `pop_w`, `pop_s`, `pop_peak`, `start_morale`, `morale_min`, `morale_avg`, `morale_final`, `crime_peak`, `crime_final`, `police`, `chaps`, `disabled_max`
- Economy & progression: `enriched_diet`, `pop_per_food`, `food_final`, `res_final` (`[CM, CMn, RM, RMn]`), `start_techs`, `techs`, `sats`, `terraforming_pct`, `rebel_status`
- `milestones`: per-100-turn snapshot array
