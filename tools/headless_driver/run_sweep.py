#!/usr/bin/env python3
"""Parallel multi-seed sweep runner for OutpostHD's headless C++ playthrough driver.

Uses Python 3 standard library only and runs the driver from the repository root
so data/, assets/, and audio/ mount cleanly.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_BIN = REPO_ROOT / ".build" / "Linux" / "x86_64" / "Debug" / "headless_driver" / "headless_driver"


def run_one(
    binary: Path,
    seed: int,
    difficulty: str,
    planet: str,
    turns: int,
    style: str,
    profile: str,
    load_save: str | None,
) -> dict:
    cmd = [
        str(binary),
        "--seed", str(seed),
        "--difficulty", difficulty,
        "--planet", planet,
        "--turns", str(turns),
        "--style", style,
        "--profile", profile,
    ]
    if load_save:
        cmd.extend(["--load-save", load_save])

    env = os.environ.copy()
    env.setdefault("SDL_VIDEODRIVER", "dummy")
    env.setdefault("SDL_AUDIODRIVER", "dummy")

    t0 = time.monotonic()
    res = subprocess.run(cmd, cwd=REPO_ROOT, env=env, capture_output=True, text=True)
    elapsed = time.monotonic() - t0

    if res.returncode != 0:
        raise RuntimeError(
            f"seed={seed} diff={difficulty} planet={planet} exited {res.returncode}:\n"
            f"{res.stderr.strip() or res.stdout.strip()}"
        )

    for line in res.stdout.splitlines():
        if line.startswith("RESULT_JSON:"):
            payload = json.loads(line[len("RESULT_JSON:"):])
            payload["elapsed_s"] = round(elapsed, 2)
            return payload

    raise RuntimeError(
        f"seed={seed} diff={difficulty} planet={planet} did not emit RESULT_JSON:\n{res.stdout[-500:]}"
    )


def print_table(results: list[dict]) -> None:
    headers = [
        "Seed", "Diff", "Planet", "Outcome", "Turn",
        "Pop(Pk/End)", "Mor(Min/Avg/End)", "CrimePk", "Techs", "Sats", "TF%", "Time",
    ]
    rows: list[list[str]] = []
    for r in results:
        rows.append([
            str(r.get("seed", "")),
            str(r.get("difficulty", "")),
            str(r.get("planet", "")),
            str(r.get("outcome", "")),
            str(r.get("end_turn", "")),
            f"{r.get('pop_peak', 0)}/{r.get('pop_final', 0)}",
            f"{r.get('morale_min', 0)}/{r.get('morale_avg', 0)}/{r.get('morale_final', 0)}",
            str(r.get("crime_peak", 0)),
            str(r.get("techs", 0)),
            str(r.get("sats", 0)),
            str(r.get("terraforming_pct", 0)),
            f"{r.get('elapsed_s', 0.0):.1f}s",
        ])

    widths = [len(h) for h in headers]
    for row in rows:
        for i, cell in enumerate(row):
            widths[i] = max(widths[i], len(cell))

    def fmt(vals: list[str]) -> str:
        return "  ".join(v.ljust(widths[i]) for i, v in enumerate(vals))

    print(fmt(headers))
    print("  ".join("-" * w for w in widths))
    for row in rows:
        print(fmt(row))


def main() -> int:
    parser = argparse.ArgumentParser(description="Run parallel multi-seed OutpostHD headless playthrough sweeps.")
    parser.add_argument("--bin", type=Path, default=DEFAULT_BIN, help=f"Path to headless_driver binary (default: {DEFAULT_BIN}).")
    parser.add_argument("--seeds", nargs="+", type=int, default=[1, 2, 3], help="PRNG seeds to run (default: 1 2 3).")
    parser.add_argument("--difficulties", nargs="+", default=["medium"], help="Difficulty levels (default: medium).")
    parser.add_argument("--planet", choices=["mercury", "mars", "ganymede"], default="mars", help="Planet type (default: mars).")
    parser.add_argument("--turns", type=int, default=500, help="Max turns per run (default: 500).")
    parser.add_argument("--style", choices=["human_326", "casual_underpoliced"], default="human_326", help="Heuristic playstyle (default: human_326).")
    parser.add_argument("--profile", default="sweep", help="Profile label echoed in RESULT_JSON (default: sweep).")
    parser.add_argument("--load-save", default=None, help="Optional XML save path to continue instead of starting fresh.")
    parser.add_argument("--jobs", type=int, default=None, help="Parallel workers (default: min(runs, cpu_count)).")
    parser.add_argument("--out", type=Path, default=None, help="Optional path to write full JSON results.")
    parser.add_argument("--require-survival", action="store_true", help="Fail if a colony collapses or stops before the requested turns.")
    args = parser.parse_args()

    binary = args.bin.resolve()
    if not binary.is_file():
        print(f"ERROR: headless_driver binary not found at {binary}\nBuild it first with: make driver", file=sys.stderr)
        return 1

    combos = [(seed, diff) for diff in args.difficulties for seed in args.seeds]
    jobs = args.jobs or max(1, min(len(combos), os.cpu_count() or 1))

    results: list[dict] = []
    errors: list[str] = []

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        future_map = {
            pool.submit(
                run_one, binary, seed, diff, args.planet, args.turns, args.style, args.profile, args.load_save
            ): (seed, diff)
            for seed, diff in combos
        }
        for fut in concurrent.futures.as_completed(future_map):
            try:
                result = fut.result()
                results.append(result)
                if args.require_survival and result["outcome"] != "VICTORY":
                    elapsed_turns = result["end_turn"] - result["start_turn"]
                    if result["outcome"] == "COLLAPSED" or elapsed_turns < args.turns or result["pop_final"] <= 0:
                        seed, diff = future_map[fut]
                        errors.append(f"seed={seed} diff={diff}: {result['outcome']} after {elapsed_turns} turns, population {result['pop_final']}")
            except Exception as exc:
                errors.append(str(exc))

    results.sort(key=lambda r: (str(r.get("difficulty", "")), int(r.get("seed", 0))))
    if results:
        print_table(results)

    if args.out is not None:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
        print(f"\nWrote {len(results)} result(s) to {args.out}")

    if errors:
        print("\nFAILED RUNS:", file=sys.stderr)
        for err in errors:
            print(err, file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
