# Inkling LLM Player (`tools/llm_player`)

Drives OutpostHD's real C++ simulation interactively via `headless_driver --interactive` (`BRIDGE_JSON` protocol) using a local OpenAI-compatible LLM (e.g. Inkling 2 Mini on `http://127.0.0.1:8088`).

## Quick Start

1. Build the driver binary:
   ```bash
   make -j$(nproc) driver
   ```
2. Run a single game with Inkling (writes `.xml` snapshots, `final.xml`, `summary.json`, `transcript.jsonl`, and consolidated `lessons.md`):
   ```bash
   python3 tools/llm_player/play_inkling.py \
     --seed 2 --difficulty medium --planet mars --turns 100 \
     --save-every 50 --reflect \
     --out-dir scratch/inkling_runs/run1
   ```
3. Run the **autonomous local curriculum** (`100 -> 200 -> 300 -> 500` turns on the same seed, zero cloud tokens, automatic `lessons.md` hill-climbing & anti-regression rollback):
   ```bash
   nohup python3 tools/llm_player/evolve_inkling.py \
     --seed 2 --difficulty medium --planet mars \
     --stages 100,200,300,500 --max-attempts 5 --streak 2 \
     --out-dir scratch/inkling_runs/curriculum \
     > scratch/inkling_runs/curriculum.log 2>&1 &
   ```
   Check progress anytime:
   ```bash
   cat scratch/inkling_runs/curriculum/leaderboard.md
   cat scratch/inkling_runs/curriculum/best_lessons.md
   ```
   Resume if stopped:
   ```bash
   python3 tools/llm_player/evolve_inkling.py --resume --out-dir scratch/inkling_runs/curriculum
   ```
4. Inspect any saved `.xml` (`turn_50.xml`, `final.xml`, etc.) directly in the browser via **Import Save** on `outpost.9000ish.uk`.

## Notes

- Uses Inkling-safe sampling (`temperature=1.0, top_p=1.0, top_k=0, min_p=0.0`).
- Reflection uses `max_tokens=4096` with automatic retry if `finish_reason == "length"` so `lessons.md` never truncates mid-sentence.
- Zero external Python dependencies (stdlib only).
