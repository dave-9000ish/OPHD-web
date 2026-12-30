#!/usr/bin/env python3
"""Autonomous local curriculum trainer for Inkling playing OutpostHD.

Runs repeated same-seed attempts at each turn target (e.g. 100 -> 200 -> 300 -> 500),
evolves consolidated lessons.md with anti-regression rollback, and writes a live
leaderboard.md + state.json so you can leave it running unattended on :8088.
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent.parent
PLAY_SCRIPT = SCRIPT_DIR / "play_inkling.py"


def score_run(r: dict) -> int:
    victory = 10000 if r.get("outcome") == "VICTORY" else 0
    return (
        victory
        + int(r.get("end_turn", 0)) * 10
        + int(r.get("pop_final", 0)) * 3
        + int(r.get("morale_avg", 0))
        + int(r.get("morale_final", 0))
        - int(r.get("crime_peak", 0)) * 4
        - int(r.get("disabled_max", 0)) * 15
        + int(r.get("techs", 0)) * 40
        + int(r.get("sats", 0)) * 300
    )


def passed_stage(r: dict, target_turns: int) -> bool:
    outcome = str(r.get("outcome", ""))
    if outcome == "VICTORY":
        return True
    if outcome == "COLLAPSED":
        return False
    if int(r.get("end_turn", 0)) < target_turns:
        return False
    if target_turns < 50:
        return True
    min_pop = 100 if target_turns <= 100 else 120
    return (
        int(r.get("pop_final", 0)) >= min_pop
        and int(r.get("morale_final", 0)) >= 400
        and int(r.get("crime_final", 0)) <= 15
        and int(r.get("food_final", 0)) >= 150
        and int(r.get("disabled_max", 0)) <= 4
    )


def write_leaderboard(out_dir: Path, runs: list[dict]) -> None:
    lines = [
        "# Inkling Curriculum Leaderboard",
        "",
        "| Stage | Try | Outcome | Turn | Pop (End/Pk) | Mor (Avg/End) | Crime (Pk/End) | Food | DisMax | Techs | Sats | Score | Pass | Time |",
        "|-------|-----|---------|------|--------------|---------------|----------------|------|--------|-------|------|-------|------|------|",
    ]
    for rec in runs:
        r = rec["result"]
        lines.append(
            f"| {rec['stage']} | {rec['attempt']} | {r.get('outcome','')} | {r.get('end_turn',0)} "
            f"| {r.get('pop_final',0)}/{r.get('pop_peak',0)} | {r.get('morale_avg',0)}/{r.get('morale_final',0)} "
            f"| {r.get('crime_peak',0)}%/{r.get('crime_final',0)}% | {r.get('food_final',0)} "
            f"| {r.get('disabled_max',0)} | {r.get('techs',0)} | {r.get('sats',0)} "
            f"| **{rec['score']}** | {'YES' if rec['passed'] else 'no'} | {rec['elapsed_s']:.0f}s |"
        )
    (out_dir / "leaderboard.md").write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description="Run an autonomous multi-stage Inkling training curriculum.")
    parser.add_argument("--stages", default="100,200,300,500", help="Comma-separated turn targets.")
    parser.add_argument("--seed", type=int, default=2)
    parser.add_argument("--difficulty", choices=["beginner", "easy", "medium", "hard"], default="medium")
    parser.add_argument("--planet", choices=["mercury", "mars", "ganymede"], default="mars")
    parser.add_argument("--max-attempts", type=int, default=5, help="Max attempts per stage.")
    parser.add_argument("--streak", type=int, default=1, help="Consecutive passes needed to graduate a stage.")
    parser.add_argument("--save-every", type=int, default=50)
    parser.add_argument("--api-url", default="http://127.0.0.1:8088/v1/chat/completions")
    parser.add_argument("--model", default="inkling")
    parser.add_argument("--no-thinking", action="store_true", help="Disable model thinking tokens (e.g. Qwen3.5 non-thinking mode).")
    parser.add_argument("--reflect-api-url", default=None, help="Optional separate OpenAI-compatible URL for post-mortem reflection.")
    parser.add_argument("--reflect-model", default=None, help="Optional separate model name for post-mortem reflection.")
    parser.add_argument("--reflect-no-thinking", action="store_true", help="Disable thinking tokens during post-mortem reflection.")
    parser.add_argument("--out-dir", type=Path, default=REPO_ROOT / "scratch" / "inkling_runs" / "curriculum")
    parser.add_argument("--resume", action="store_true", help="Resume from state.json in --out-dir.")
    args = parser.parse_args()

    stages = [int(s.strip()) for s in args.stages.split(",") if s.strip()]
    args.out_dir.mkdir(parents=True, exist_ok=True)
    state_path = args.out_dir / "state.json"
    active_lessons = args.out_dir / "active_lessons.md"
    best_lessons = args.out_dir / "best_lessons.md"

    state = {
        "stage_idx": 0,
        "attempt": 0,
        "streak": 0,
        "best_score": -999999,
        "stage_best_score": -999999,
        "runs": [],
    }
    if args.resume and state_path.is_file():
        state = json.loads(state_path.read_text(encoding="utf-8"))
        print(f"Resuming curriculum at stage_idx={state['stage_idx']} ({stages[state['stage_idx']] if state['stage_idx'] < len(stages) else 'DONE'}t), prior runs={len(state['runs'])}")

    def save_state() -> None:
        state_path.write_text(json.dumps(state, indent=2) + "\n", encoding="utf-8")
        write_leaderboard(args.out_dir, state["runs"])

    t_all = time.monotonic()
    while state["stage_idx"] < len(stages):
        target = stages[state["stage_idx"]]
        state["attempt"] += 1
        attempt = state["attempt"]
        run_dir = args.out_dir / f"stage_{target}_try_{attempt}"

        cmd = [
            sys.executable,
            str(PLAY_SCRIPT),
            "--api-url", args.api_url,
            "--model", args.model,
            "--seed", str(args.seed),
            "--difficulty", args.difficulty,
            "--planet", args.planet,
            "--turns", str(target),
            "--save-every", str(args.save_every),
            "--reflect",
            "--out-dir", str(run_dir),
        ]
        if args.no_thinking:
            cmd.append("--no-thinking")
        if args.reflect_api_url:
            cmd += ["--reflect-api-url", args.reflect_api_url]
        if args.reflect_model:
            cmd += ["--reflect-model", args.reflect_model]
        if args.reflect_no_thinking:
            cmd.append("--reflect-no-thinking")
        if active_lessons.is_file() and active_lessons.stat().st_size > 0:
            cmd += ["--lessons", str(active_lessons)]

        print(f"\n=== STAGE {target}t | TRY {attempt}/{args.max_attempts} | streak={state['streak']}/{args.streak} ===", flush=True)
        res = subprocess.run(cmd, cwd=REPO_ROOT)
        summary_file = run_dir / "summary.json"
        if res.returncode != 0 or not summary_file.is_file():
            print(f"Run failed (rc={res.returncode}), continuing to next attempt...", file=sys.stderr, flush=True)
            if attempt >= args.max_attempts:
                break
            continue

        summary = json.loads(summary_file.read_text(encoding="utf-8"))
        r = summary["result"]
        sc = score_run(r)
        ok = passed_stage(r, target)

        rec = {
            "stage": target,
            "attempt": attempt,
            "score": sc,
            "passed": ok,
            "elapsed_s": summary.get("elapsed_s", 0.0),
            "result": r,
            "run_dir": str(run_dir),
        }
        state["runs"].append(rec)

        run_lessons = run_dir / "lessons.md"
        stage_best = int(state.get("stage_best_score", -999999))
        global_best = int(state.get("best_score", -999999))

        if run_lessons.is_file() and run_lessons.stat().st_size > 0:
            if ok or sc >= stage_best:
                shutil.copyfile(run_lessons, active_lessons)
                if sc >= global_best:
                    shutil.copyfile(run_lessons, best_lessons)
                    state["best_score"] = sc
                state["stage_best_score"] = max(stage_best, sc)
                print(f"  -> Promoted lessons.md (score={sc}, best={state['best_score']})", flush=True)
            elif stage_best > 0 and sc < int(stage_best * 0.8) and best_lessons.is_file():
                shutil.copyfile(best_lessons, active_lessons)
                print(f"  -> Regressed (score={sc} vs stage_best={stage_best}); reverted to best_lessons.md", flush=True)
            else:
                shutil.copyfile(run_lessons, active_lessons)
                print(f"  -> Kept updated lessons.md (score={sc})", flush=True)

        print(f"  -> outcome={r.get('outcome')} turn={r.get('end_turn')} pop={r.get('pop_final')} mor={r.get('morale_final')} cr={r.get('crime_final')}% score={sc} pass={ok}", flush=True)

        if ok:
            state["streak"] += 1
        else:
            state["streak"] = 0

        if state["streak"] >= args.streak:
            print(f"*** GRADUATED STAGE {target}t! ***", flush=True)
            state["stage_idx"] += 1
            state["attempt"] = 0
            state["streak"] = 0
            state["stage_best_score"] = -999999
        elif attempt >= args.max_attempts:
            print(f"Reached max attempts ({args.max_attempts}) for stage {target}t; stopping curriculum.", flush=True)
            save_state()
            break

        save_state()

    elapsed_all = time.monotonic() - t_all
    print(f"\nCurriculum finished in {elapsed_all:.1f}s. Leaderboard: {args.out_dir / 'leaderboard.md'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
