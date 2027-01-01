# Headless Playthrough Driver (`tools/headless_driver/`)

The driver runs the OutpostHD simulation without a display or audio device. By default, a rule-based bot plays the colony. Use a fixed seed to reproduce a run. The [LLM player](../llm_player/README.md) uses the separate `--interactive` mode.

## Build

Run commands from the repository root so the game can find its assets. Both `make check` and `make checkGameplay` build the driver. Use the following command to build it separately.

```sh
WARN_EXTRA="-Werror" make -j$(nproc) --keep-going driver
```

The default Linux x86-64 debug build writes `.build/Linux/x86_64/Debug/headless_driver/headless_driver`.

## Gameplay tests

CI runs `make check`. To run only the [gameplay scenarios](../../testGameplay/Colony.test.cpp) and the seeded playthrough, use `WARN_EXTRA="-Werror" make -j$(nproc) checkGameplay`. The playthrough starts on Mars at medium difficulty with seed 1. The colony must survive 30 turns or win earlier.

To select scenarios by name, run `make checkGameplay GTEST_OPTIONS='--gtest_filter=Colony.*Maintenance*'`. The filter applies only to GoogleTest. The seeded playthrough still runs.

## Single Run Examples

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

Run the driver with `--help` to see the available `BENCH_*` environment variables. Command-line options take precedence. The driver defaults to 500 turns for a new game and 100 turns for a loaded save.

## Parallel Multi-Seed Sweep

The Python 3 runner starts one game for each combination of seed and difficulty. Use `--seeds` and `--difficulties` for sweeps, and `--seed` and `--difficulty` for a single driver run. Both accept `--style human_326` (default) or `--style casual_underpoliced`.

```sh
python3 tools/headless_driver/run_sweep.py \
  --seeds 1 2 3 4 --difficulties medium hard --planet mars --turns 500 \
  --out /tmp/ophd_sweep.json
```

This example prints a table of eight runs and saves their full results as JSON. Use `--bin` if your driver is outside the default build path. The runner defaults to 500 turns even with `--load-save`.

By default, a collapsed colony counts as a valid result. Add `--require-survival` to use the CI rules. Every colony must either win or survive the requested number of turns with at least one colonist. If any run fails this check, the runner reports its seed and difficulty and exits with an error.

## `RESULT_JSON` Output

Each rule-based run emits one `RESULT_JSON:{...}` line with the following fields.

- Run identity: `seed`, `profile`, `planet`, `difficulty`, `style`, `outcome` (`VICTORY`, `SURVIVED_<N>`, `COLLAPSED`, or `CONTINUED_OK`), `start_turn`, `end_turn`
- Colony health: `start_pop`, `pop_final`, `pop_w`, `pop_s`, `pop_peak`, `start_morale`, `morale_min`, `morale_avg`, `morale_final`, `crime_peak`, `crime_final`, `police`, `chaps`, `disabled_max`
- Economy & progression: `enriched_diet`, `pop_per_food`, `food_final`, `res_final` (`[CM, CMn, RM, RMn]`), `start_techs`, `techs`, `sats`, `terraforming_pct`, `rebel_status`
- `milestones`: per-100-turn snapshot array
