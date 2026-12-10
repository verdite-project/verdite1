#!/usr/bin/env python3
"""The quick save's exact state (docs/verdite-port.md, "Save states"), in two checks per seed and floor.

Round trip: two seeded headless runs play the same; in the second, at one update, the quick save is
made and loaded at once, card and state. The floor's state must then step update for update as in
the first (KF_FLOOR_TRACE, compared with --compare-traces).

Fresh process: a third run, another process with the second run's saves, loads the quick save at
its first update. What it holds then must be what the second held when it saved, region by region
(the floor trace's regions, dumped by KF_STATE_SAVE and KF_STATE_LOAD).

    scripts/save_state_check.py build/linux/verdite1 [--seeds 1,2] [--floors 1,2,3,4,5]
        [--at 1500] [--ticks 16000] [--work DIR]
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run(binary, home, seed, floor, ticks, extra):
    (home / "saves").mkdir(parents=True, exist_ok=True)
    # A death with a quick save on disk reloads it, so a run that saved would part from the plain
    # run at the first death (god mode does not stop a fall); without reload on death both restart.
    user = home / "Verdite" / "Verdite1"
    user.mkdir(parents=True, exist_ok=True)
    (user / "settings.json").write_text(json.dumps({"gameplay": {"reload_on_death": False}}))
    env = dict(os.environ, XDG_DATA_HOME=str(home), KF_FUZZ=str(seed), KF_FUZZ_MACROS="0",
               KF_FUZZ_AREA=str(floor), KF_FUZZ_GODMODE="1", KF_FUZZ_TICKS=str(ticks),
               KF_FUZZ_COVERAGE="0", KF_FLOOR_TRACE=str(home / "floor.txt"),
               UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1", ASAN_OPTIONS="detect_leaks=0", **extra)
    hung = False
    with open(home / "log.txt", "w") as log:
        try:
            code = subprocess.run([binary, "--data", str(ROOT / "data/en"), "--saves", str(home / "saves"),
                                   "--skip-intro", "--headless", "--turbo"], cwd=home, env=env, stdout=log,
                                  stderr=subprocess.STDOUT, timeout=900).returncode
        except subprocess.TimeoutExpired:
            code, hung = -1, True
    notes = [line.strip().removeprefix("[KF1] ") for line in open(home / "log.txt", errors="replace")
             if "[KF1] state" in line]
    if hung:
        notes.append("hung: killed after 900 s")
    return code, notes


def regions_differing(home):
    saved = sorted(home.glob("floor.txt.saved.*"))
    if not saved:
        return ["(nothing dumped)"]
    differing = []
    for path in saved:
        region = path.name.removeprefix("floor.txt.saved.")
        loaded = home / f"floor.txt.loaded.{region}"
        if not loaded.exists() or loaded.read_bytes() != path.read_bytes():
            differing.append(region)
    return differing


def round_trip(binary, case, seed, floor, ticks, at):
    plain = run(binary, case / "plain", seed, floor, ticks, {})
    both = run(binary, case / "round", seed, floor, ticks, {"KF_STATE_SAVE": str(at), "KF_STATE_LOAD": str(at)})
    if plain[0] != 0 or both[0] != 0:
        return False, f"exit {plain[0]} and {both[0]}: {' / '.join(both[1])}"
    if not any(note.startswith("state loaded") for note in both[1]):
        return False, "no load (the run ended first)"
    differing = regions_differing(case / "round")
    if differing:
        return False, f"after the load, {', '.join(differing)} differ from the save"
    compared = subprocess.run([binary, "--compare-traces", str(case / "plain/floor.txt"),
                               str(case / "round/floor.txt")], capture_output=True, text=True)
    lines = compared.stdout.strip().splitlines()
    if not lines:
        return False, f"--compare-traces printed nothing (exit {compared.returncode}): {compared.stderr.strip()[-200:]}"
    result = json.loads(lines[-1])
    if not result.get("equal"):
        return False, f"parts at update {result.get('update')} in {result.get('region')}"
    return True, f"equal for {result['updates'] - at} updates after it"


def fresh_process(binary, case, seed, floor):
    home = case / "fresh"
    shutil.rmtree(home, ignore_errors=True)
    shutil.copytree(case / "round" / "saves", home / "saves")
    for path in (case / "round").glob("floor.txt.saved.*"):
        shutil.copy(path, home / path.name)
    # Only the load is checked: a short run (starting takes thousands of ticks), so the fuzzer has
    # little time to wander into a menu it never leaves.
    code, notes = run(binary, home, seed + 1000, floor, 8000, {"KF_STATE_LOAD": "2"})
    if code != 0:
        return False, f"exit {code}: {' / '.join(notes)}"
    if not any(note.startswith("state loaded") for note in notes):
        return False, "no load (the run ended first)"
    differing = regions_differing(home)
    if differing:
        return False, f"{', '.join(differing)} differ from the save"
    return True, "the state as saved"


def check(binary, work, seed, floor, ticks, at):
    case = work / f"seed{seed}-floor{floor}"
    name = f"seed {seed}, floor {floor}"
    passed, line = round_trip(binary, case, seed, floor, ticks, at)
    results = [(passed, f"{name}, round trip: {line}")]
    if passed:
        passed, line = fresh_process(binary, case, seed, floor)
        results.append((passed, f"{name}, fresh process: {line}"))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("binary")
    parser.add_argument("--seeds", default="1,2")
    parser.add_argument("--floors", default="1,2,3,4,5")
    parser.add_argument("--at", type=int, default=1500, help="the update of the save")
    parser.add_argument("--ticks", type=int, default=16000, help="game-clock ticks of each run")
    parser.add_argument("--work", help="where the runs go (default: a temporary folder, kept on failure)")
    args = parser.parse_args()
    if not (ROOT / "data/en").is_dir():
        print("save_state_check: skipped, no data/en")
        return 0
    work = Path(args.work) if args.work else Path(tempfile.mkdtemp(prefix="save-state-"))
    cases = [(int(seed), int(floor)) for seed in args.seeds.split(",") for floor in args.floors.split(",")]
    binary = str(Path(args.binary).resolve())
    with ThreadPoolExecutor(max_workers=min(len(cases), os.cpu_count() or 4)) as pool:
        results = [line for lines in pool.map(lambda case: check(binary, work, *case, args.ticks, args.at), cases)
                   for line in lines]
    for passed, line in results:
        print(("ok    " if passed else "FAIL  ") + line)
    failed = sum(not passed for passed, _ in results)
    print(f"save_state_check: {len(results) - failed} of {len(results)} passed ({work})")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
