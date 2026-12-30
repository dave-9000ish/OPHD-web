#!/usr/bin/env python3
"""Play OutpostHD using a local OpenAI-compatible LLM (e.g. Inkling on :8088)."""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent.parent
DEFAULT_BIN = REPO_ROOT / ".build" / "Linux" / "x86_64" / "Debug" / "headless_driver" / "headless_driver"
DEFAULT_MANUAL = SCRIPT_DIR / "colony_manual.md"


def call_llm(
    api_url: str,
    model: str,
    messages: list[dict[str, str]],
    max_tokens: int,
    timeout_s: int = 120,
    no_thinking: bool = False,
    temperature: float | None = None,
    top_p: float | None = None,
    top_k: int | None = None,
    min_p: float | None = None,
) -> tuple[str, str, dict, str]:
    """Call OpenAI-compatible chat completions with model-appropriate sampling."""
    payload = {
        "model": model,
        "messages": messages,
        "temperature": (0.7 if no_thinking else 1.0) if temperature is None else temperature,
        "top_p": (0.9 if no_thinking else 1.0) if top_p is None else top_p,
        "top_k": 0 if top_k is None else top_k,
        "min_p": 0.0 if min_p is None else min_p,
        "max_tokens": max_tokens,
        "chat_template_kwargs": {"enable_thinking": False} if no_thinking else {"reasoning_effort": "low"},
    }
    req = urllib.request.Request(
        api_url,
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    with urllib.request.urlopen(req, timeout=timeout_s) as resp:
        data = json.loads(resp.read().decode("utf-8"))
    choice = data["choices"][0]
    msg = choice["message"]
    content = msg.get("content") or ""
    reasoning = msg.get("reasoning_content") or ""
    timings = data.get("timings") or {}
    finish_reason = str(choice.get("finish_reason") or "")
    return content, reasoning, timings, finish_reason


def extract_json_object(text: str) -> dict | None:
    """Robustly parse a JSON object from model output."""
    text = text.strip()
    if not text:
        return None
    # Strip markdown code fences if present
    fenced = re.search(r"```(?:json)?\s*(\{.*?\})\s*```", text, re.S)
    candidates = [fenced.group(1)] if fenced else []
    candidates.append(text)
    start = text.find("{")
    end = text.rfind("}")
    if start != -1 and end > start:
        candidates.append(text[start : end + 1])

    for cand in candidates:
        try:
            obj = json.loads(cand)
            if isinstance(obj, dict):
                return obj
        except json.JSONDecodeError:
            continue
    return None


def normalize_action(item: object) -> str | None:
    """Convert an action dict or string into a single bridge stdin line."""
    if isinstance(item, str):
        cmd = item.strip()
        return cmd if cmd else None
    if isinstance(item, dict):
        cmd = str(item.get("cmd") or item.get("command") or "").strip()
        if not cmd:
            return None
        args = item.get("args") or []
        if not isinstance(args, list):
            args = [args]
        parts = [cmd] + [str(a).strip() for a in args if str(a).strip()]
        return " ".join(parts)
    return None


def format_state_for_llm(state: dict, last_results: list[dict], recent_history: list[str], target_turn: int) -> str:
    """Render a compact, high-signal colony state summary with action masking."""
    pop = state["pop"]
    cap = state["cap"]
    mor = state["morale"]
    res = state["res"]
    food = state["food"]
    pwr = state["power"]
    cr = state["crime"]
    rsh = state["research"]
    wh = state["warehouse"]
    structs = state["structures"]

    def s_count(name: str, idx: int = 0) -> int:
        arr = structs.get(name)
        return int(arr[idx]) if arr else 0

    def s_total(name: str) -> int:
        arr = structs.get(name)
        return int(arr[0] + arr[1] + arr[2] + arr[3]) if arr else 0

    # HUD warnings & diagnostics (computed purely from visible bridge state)
    warnings: list[str] = []
    if pop["total"] > 0:
        if cap["housing"] == 0 or pop["total"] > cap["housing"]:
            warnings.append(f"HOUSING_OVERFLOW ({pop['total']}/{cap['housing']})")
        elif cap["housing"] > 0 and pop["total"] * 100 >= cap["housing"] * 80:
            warnings.append(f"HOUSING_CROWDED ({pop['total']}/{cap['housing']})")
        food_turns = food["stock"] // max(1, food["need"]) if food["need"] > 0 else 999
        if food_turns <= 25:
            warnings.append(f"FOOD_LOW (~{food_turns}t left, Agridomes op={s_count('Agridome', 0)} build={s_count('Agridome', 1)})")
    if res[0] < 12 and state["turn"] >= 7:
        warnings.append(f"CM_LOW ({res[0]} - reserve >=10 for CHAP upkeep!)")
    if pwr["prod"] > 0 and pwr["avail"] < 12:
        warnings.append(f"POWER_TIGHT ({pwr['avail']}/{pwr['prod']})")
    if cr["mean"] >= 8:
        warnings.append(f"CRIME_RISING ({cr['mean']}%)")
    landers_on_ground = s_count("SeedLander", 0) + s_count("CargoLander", 0) + s_count("ColonistLander", 0)
    if s_count("StorageTanks", 0) >= 1 and landers_on_ground > 0 and state["robots"]["dozers"] > 0:
        warnings.append(f"SALVAGE_READY ({landers_on_ground} spent lander(s) -> run DOZE_BROKEN for free CM/CN/RM/RN)")

    # Action masking: only show structures affordable NOW while protecting CM>=10 reserve
    can_build: list[str] = []
    for entry in state["buildable_surface"] + state["buildable_underground"]:
        name, cost = entry[0], entry[1]
        if not all(res[i] >= cost[i] for i in range(4)):
            continue
        is_emergency_core = (name in ("Chap", "Agridome", "StorageTanks") and s_total(name) == 0)
        if not is_emergency_core and (res[0] - cost[0] < 10):
            continue
        can_build.append(f"{name}{cost}")

    # Action masking: only list special commands that can succeed right now
    special: list[str] = []
    if state["cargo_landers"] > 0 and state["turn"] >= 5:
        special.append(f"DEPLOY_CARGO ({state['cargo_landers']} left)")
    if state["colonist_landers"] > 0 and state["turn"] >= 5:
        special.append(f"DEPLOY_COLONISTS ({state['colonist_landers']} left)")
    if state["robots"]["dozers"] > 0 and state["robots"]["cmd_used"] < state["robots"]["cmd_cap"] and (landers_on_ground > 0 or state["disabled"]):
        special.append("DOZE_BROKEN")
    if state["robots"]["miners"] > 0 and state["robots"]["cmd_used"] < state["robots"]["cmd_cap"]:
        special.append("DEPLOY_MINER")
    if wh["trucks"] > 0 and state["mines"]:
        special.append(f"ASSIGN_TRUCK ({wh['trucks']} in WH)")
    need_ext = any(m["can_ext"] and not m["ext"] and (m["exh"] or m["vein"][0] < 150) for m in state["mines"])
    if need_ext:
        special.append("EXTEND_MINE (low/exhausted vein)")
    if s_count("MaintenanceFacility", 0) > 0:
        special.append("MAINT_CREW 4")
    if rsh["active_std"] is None and rsh["avail_std"]:
        special.append("RESEARCH <id from AVAIL_STD>")
    if rsh["active_hot"] is None and rsh["avail_hot"]:
        special.append("RESEARCH <id from AVAIL_HOT>")
    if s_count("Warehouse", 0) > 0:
        special.append("FACTORY_SET surface truck|miner <1..4>")
    if state["disabled"] and s_count("Smelter", 0) > 0 and res[0] >= 25:
        special.append("SET_IDLE Smelter 1 (free workers for survival)")

    lines = [
        f"TURN {state['turn']}/{target_turn} | {state['planet'].upper()} {state['difficulty'].upper()} | Orbit: {state['orbit_turns_left']}t | Landers: cargo={state['cargo_landers']} col={state['colonist_landers']}",
        f"POP: {pop['total']} (w={pop['workers']} s={pop['scientists']} ch={pop['children']} st={pop['students']} freeW={pop['free_workers']} freeS={pop['free_scientists']}) | Housing {pop['total']}/{cap['housing']} | CHAP {pop['total']}/{cap['chap']}",
        f"MORALE: {mor['cur']} (delta {mor['delta']:+d}) | reasons: {json.dumps(mor['reasons'])}",
        f"RES: CM={res[0]} CN={res[1]} RM={res[2]} RN={res[3]} | FOOD: {food['stock']}/{cap['food_storage']} (need {food['need']}/t) | POWER: {pwr['avail']}/{pwr['prod']} | CRIME: mean={cr['mean']}% peak={cr['peak']}% | TF={state['tf_pct']}% | Aging<=25t: {state['aging_soon']}",
        f"ROBOTS: doz={state['robots']['dozers']} dig={state['robots']['diggers']} min={state['robots']['miners']} cmd={state['robots']['cmd_used']}/{state['robots']['cmd_cap']} | WH: trucks={wh['trucks']} miners={wh['miners']} doz={wh['dozers']} maint={wh['maint']}",
        f"STRUCTURES [op,build,dis,idle]: {json.dumps(structs)}",
    ]
    if warnings:
        lines.append("WARNINGS: " + " | ".join(warnings))
    if state["disabled"]:
        lines.append(f"DISABLED: {json.dumps(state['disabled'])}")
    if state["mines"]:
        lines.append(f"MINES: {json.dumps(state['mines'])}")
    if state["factories"]:
        lines.append(f"FACTORIES: {json.dumps(state['factories'])}")
    lines.append(
        f"RESEARCH (done={rsh['done']}, std={rsh['std_pts']}pt/t, hot={rsh['hot_pts']}pt/t): "
        f"active_std={json.dumps(rsh['active_std'])} active_hot={json.dumps(rsh['active_hot'])}"
    )
    if rsh["active_std"] is None and rsh["avail_std"]:
        lines.append(f"AVAIL_STD [id,name,rp_needed] (FREE to start, 0 CM): {json.dumps(rsh['avail_std'])}")
    if rsh["active_hot"] is None and rsh["avail_hot"]:
        lines.append(f"AVAIL_HOT [id,name,rp_needed] (FREE to start, 0 CM): {json.dumps(rsh['avail_hot'])}")
    lines.append("CAN_BUILD_NOW: " + (", ".join(can_build) if can_build else "(none - keep CM>=10 reserve, advance turns for ore)"))
    lines.append("VALID_SPECIAL_NOW: " + (", ".join(special) if special else "(none - just advance)"))
    if state["alerts"]:
        lines.append(f"ALERTS: {json.dumps(state['alerts'])}")
    if recent_history:
        lines.append("RECENT_TURNS:\n" + "\n".join("  " + h for h in recent_history[-4:]))
    if last_results:
        lines.append("LAST_RESULTS: " + "; ".join(f"{r['cmd']} -> {'OK' if r['ok'] else 'FAIL'} ({r['msg']})" for r in last_results))
    lines.append('Reply ONLY JSON: {"plan": "short sentence", "actions": [...], "advance": 1..5}')
    return "\n".join(lines)


class Bridge:
    def __init__(self, binary: Path, args: argparse.Namespace) -> None:
        cmd = [
            str(binary),
            "--interactive",
            "--seed", str(args.seed),
            "--difficulty", args.difficulty,
            "--planet", args.planet,
            "--turns", str(args.turns),
            "--profile", "inkling",
        ]
        if args.load_save:
            cmd += ["--load-save", args.load_save]
        env = os.environ.copy()
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        env.setdefault("SDL_AUDIODRIVER", "dummy")
        self.proc = subprocess.Popen(
            cmd,
            cwd=REPO_ROOT,
            env=env,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1,
        )

    def read_state(self) -> dict:
        assert self.proc.stdout is not None
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise RuntimeError("Bridge process exited unexpectedly")
            if line.startswith("BRIDGE_JSON:"):
                return json.loads(line[len("BRIDGE_JSON:") :])

    def send(self, command: str) -> dict:
        assert self.proc.stdin is not None
        self.proc.stdin.write(command.strip() + "\n")
        self.proc.stdin.flush()
        return self.read_state()

    def quit(self) -> dict | None:
        assert self.proc.stdin is not None and self.proc.stdout is not None
        try:
            self.proc.stdin.write("QUIT\n")
            self.proc.stdin.flush()
            while True:
                line = self.proc.stdout.readline()
                if not line:
                    return None
                if line.startswith("RESULT_JSON:"):
                    return json.loads(line[len("RESULT_JSON:") :])
        finally:
            self.proc.wait(timeout=10)


def main() -> int:
    parser = argparse.ArgumentParser(description="Play OutpostHD with a local Inkling LLM over the headless commander bridge.")
    parser.add_argument("--api-url", default="http://127.0.0.1:8088/v1/chat/completions")
    parser.add_argument("--model", default="inkling")
    parser.add_argument("--bin", type=Path, default=DEFAULT_BIN)
    parser.add_argument("--seed", type=int, default=2)
    parser.add_argument("--difficulty", choices=["beginner", "easy", "medium", "hard"], default="medium")
    parser.add_argument("--planet", choices=["mercury", "mars", "ganymede"], default="mars")
    parser.add_argument("--turns", type=int, default=120)
    parser.add_argument("--load-save", default=None)
    parser.add_argument("--lessons", type=Path, default=None, help="Optional lessons.md to inject into the system prompt.")
    parser.add_argument("--reflect", action="store_true", help="Write post-mortem lessons.md after the run finishes.")
    parser.add_argument("--reflect-api-url", default=None, help="Optional separate OpenAI-compatible URL for post-mortem reflection.")
    parser.add_argument("--reflect-model", default=None, help="Optional separate model name for post-mortem reflection.")
    parser.add_argument("--reflect-no-thinking", action="store_true", help="Disable thinking tokens during post-mortem reflection.")
    parser.add_argument("--out-dir", type=Path, default=REPO_ROOT / "scratch" / "inkling_runs" / "run_latest")
    parser.add_argument("--save-every", type=int, default=40)
    parser.add_argument("--max-tokens", type=int, default=4096)
    parser.add_argument("--no-thinking", action="store_true", help="Pass enable_thinking=false (for Qwen3.5 non-thinking models).")
    parser.add_argument("--max-decisions", type=int, default=None, help="Defaults to max(80, turns).")
    args = parser.parse_args()
    if args.max_decisions is None:
        args.max_decisions = max(80, args.turns)

    binary = args.bin.resolve()
    if not binary.is_file():
        print(f"ERROR: bridge binary not found at {binary}\nBuild with: make driver", file=sys.stderr)
        return 1

    args.out_dir.mkdir(parents=True, exist_ok=True)
    transcript_path = args.out_dir / "transcript.jsonl"
    manual_text = DEFAULT_MANUAL.read_text(encoding="utf-8")
    system_prompt = manual_text
    if args.lessons and args.lessons.is_file():
        prev_lessons_text = args.lessons.read_text(encoding="utf-8").strip()
        if prev_lessons_text:
            system_prompt += "\n\n## Lessons From Previous Runs\n\n" + prev_lessons_text
    else:
        prev_lessons_text = ""

    print(f"Starting Inkling run: planet={args.planet} diff={args.difficulty} seed={args.seed} turns={args.turns}")
    print(f"Outputs -> {args.out_dir}")
    bridge = Bridge(binary, args)
    state = bridge.read_state()
    start_turn = state["turn"]
    target_turn = start_turn + args.turns
    next_save_turn = start_turn + args.save_every
    last_results: list[dict] = []
    history_summaries: list[str] = []
    total_decisions = 0
    parse_failures = 0
    t_run_start = time.monotonic()

    try:
        with transcript_path.open("w", encoding="utf-8") as logf:
            while state["turn"] < target_turn and not state["game_over"] and total_decisions < args.max_decisions:
                total_decisions += 1
                user_prompt = format_state_for_llm(state, last_results, history_summaries, target_turn)
                messages = [
                    {"role": "system", "content": system_prompt},
                    {"role": "user", "content": user_prompt},
                ]

                t0 = time.monotonic()
                parsed = None
                content = ""
                reasoning = ""
                timings: dict = {}
                for attempt in range(2):
                    try:
                        content, reasoning, timings, _ = call_llm(args.api_url, args.model, messages, args.max_tokens, no_thinking=args.no_thinking)
                        parsed = extract_json_object(content)
                        if parsed is not None:
                            break
                    except urllib.error.URLError as exc:
                        print(f"  [LLM ERROR] {exc}", file=sys.stderr)
                        break
                    messages.append({"role": "assistant", "content": content})
                    messages.append({"role": "user", "content": 'Please reply with ONLY a valid JSON object: {"plan": "...", "actions": [...], "advance": 2}'})

                dt = time.monotonic() - t0
                tps = float(timings.get("predicted_per_second") or 0.0)

                if parsed is None:
                    parse_failures += 1
                    plan = "(parse fallback -> advance 2)"
                    actions_raw = []
                    advance = 2
                else:
                    plan = str(parsed.get("plan") or "").strip()
                    actions_raw = parsed.get("actions") or []
                    if not isinstance(actions_raw, list):
                        actions_raw = []
                    try:
                        advance = int(parsed.get("advance", 3))
                    except (TypeError, ValueError):
                        advance = 3
                    advance = max(1, min(5, advance))

                last_results = []
                for item in actions_raw[:6]:
                    cmd_line = normalize_action(item)
                    if not cmd_line:
                        continue
                    low = cmd_line.lower()
                    if low.startswith(("quit", "exit", "advance", "save")):
                        continue
                    if low in ("set_idle chap 1", "set_idle agridome 1"):
                        last_results.append({"cmd": cmd_line, "ok": False, "msg": "blocked: never idle life support"})
                        continue
                    state = bridge.send(cmd_line)
                    last_results.append({"cmd": cmd_line, "ok": state["ok"], "msg": state["msg"]})
                    if state["game_over"]:
                        break

                if not state["game_over"]:
                    remaining = max(1, target_turn - state["turn"])
                    adv = min(advance, remaining)
                    state = bridge.send(f"ADVANCE {adv}")
                    last_results.append({"cmd": f"ADVANCE {adv}", "ok": state["ok"], "msg": state["msg"]})

                pop = state["pop"]["total"]
                mor = state["morale"]["cur"]
                cr = state["crime"]["mean"]
                res = state["res"]
                act_str = ", ".join(f"{r['cmd']}[{'ok' if r['ok'] else 'X'}]" for r in last_results)
                summary = (
                    f"T{state['turn']:3d} | pop={pop:3d} mor={mor:3d} cr={cr:2d}% "
                    f"food={state['food']['stock']:4d} pwr={state['power']['avail']:3d} "
                    f"CM={res[0]:3d} | {dt:4.1f}s {tps:4.1f}tok/s | {plan[:70]} || {act_str}"
                )
                print(summary, flush=True)
                history_summaries.append(
                    f"T{state['turn']}: pop={pop} mor={mor} cr={cr}% food={state['food']['stock']} pwr={state['power']['avail']} res={res} acts=[{act_str}]"
                )

                logf.write(json.dumps({
                    "decision": total_decisions,
                    "turn": state["turn"],
                    "dt_s": round(dt, 2),
                    "tok_s": round(tps, 1),
                    "plan": plan,
                    "reasoning": reasoning,
                    "raw_content": content,
                    "results": last_results,
                    "pop": pop,
                    "morale": mor,
                    "crime": cr,
                    "food": state["food"]["stock"],
                    "power": state["power"]["avail"],
                    "res": res,
                    "alerts": state["alerts"],
                }) + "\n")
                logf.flush()

                if state["turn"] >= next_save_turn and not state["game_over"]:
                    snap = args.out_dir / f"turn_{state['turn']}.xml"
                    bridge.send(f"SAVE {snap}")
                    print(f"  [saved {snap.name}]", flush=True)
                    next_save_turn += args.save_every

        final_xml = args.out_dir / "final.xml"
        bridge.send(f"SAVE {final_xml}")
        result = bridge.quit() or {}
    except Exception:
        try:
            bridge.quit()
        except Exception:
            pass
        raise

    elapsed = time.monotonic() - t_run_start
    summary_payload = {
        "result": result,
        "elapsed_s": round(elapsed, 1),
        "decisions": total_decisions,
        "parse_fallbacks": parse_failures,
        "final_xml": str(final_xml),
    }
    (args.out_dir / "summary.json").write_text(json.dumps(summary_payload, indent=2) + "\n", encoding="utf-8")

    print("\n=== RUN SUMMARY ===")
    print(f"Elapsed: {elapsed:.1f}s | Decisions: {total_decisions} | Parse fallbacks: {parse_failures}")
    print("RESULT_JSON:" + json.dumps(result))
    print(f"Final save: {final_xml}")

    if args.reflect:
        print("\nAsking Inkling for post-mortem lessons...", flush=True)
        reflect_url = args.reflect_api_url or args.api_url
        reflect_model = args.reflect_model or args.model
        reflect_no_thinking = args.reflect_no_thinking or args.no_thinking
        prev_block = f"PREVIOUS LESSONS:\n{prev_lessons_text}\n\n" if prev_lessons_text else ""
        reflect_prompt = (
            "You just played OutpostHD. Here is your run summary:\n"
            f"RESULT: {json.dumps(result)}\n\n"
            f"{prev_block}"
            "TIMELINE (sampled):\n" + "\n".join(history_summaries[-25:]) + "\n\n"
            "Write 6-8 sharp, non-contradictory markdown bullet points for your NEXT run to survive longer and reach victory. "
            "Consolidate and fix any flawed or nonsensical previous lessons. "
            "Use ONLY real OutpostHD commands and structures: BUILD (Chap, Agridome, Residence, StorageTanks, Warehouse, "
            "SolarPanel1, Smelter, Laboratory, MaintenanceFacility, SurfacePolice, UndergroundPolice, UndergroundFactory, Park), "
            "DEPLOY_CARGO, DEPLOY_COLONISTS, DOZE_BROKEN, DEPLOY_MINER, FACTORY_SET surface truck/miner, ASSIGN_TRUCK, RESEARCH, MAINT_CREW. "
            "Do NOT invent game mechanics, factories making food/power, or vague jargon. "
            "Anchor every rule on concrete turn numbers, exact observed failure causes, CM>=10 reserve, power/food margins, crime, research, and mine trucks. "
            "Keep total output under 200 words. Output markdown bullets only."
        )
        r_messages = [
            {"role": "system", "content": "You are an OutpostHD strategist writing crisp, literal post-mortem notes. Never invent mechanics or jargon. Output plain markdown bullets only."},
            {"role": "user", "content": reflect_prompt},
        ]
        try:
            r_content = ""
            for attempt in range(2):
                cand, _, _, finish_reason = call_llm(
                    reflect_url,
                    reflect_model,
                    r_messages,
                    max_tokens=4096,
                    no_thinking=reflect_no_thinking,
                    temperature=0.75,
                    top_p=0.9,
                    top_k=40,
                    min_p=0.05,
                )
                cand = cand.strip()
                if cand and finish_reason != "length":
                    r_content = cand
                    break
                r_content = cand or r_content
                r_messages.append({"role": "assistant", "content": cand})
                r_messages.append({"role": "user", "content": "Your reply was cut off or empty. Output ONLY 6 short markdown bullet points under 150 words total."})
            lessons_path = args.out_dir / "lessons.md"
            lessons_path.write_text(r_content.strip() + "\n", encoding="utf-8")
            print(f"Saved lessons -> {lessons_path}\n{r_content.strip()}")
        except Exception as exc:
            print(f"Reflection failed: {exc}", file=sys.stderr)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
