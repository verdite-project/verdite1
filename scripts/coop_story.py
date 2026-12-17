#!/usr/bin/env python3
"""Headless instances in coop rooms on a local service (online/README.md: npm run dev), for the
story: a flag raised on one floor reaches every player's world, whatever floor it is read on. The
fairy freed on floor 2 after the party has been to floor 5 waits there for everyone, at once on a
floor 5 already loaded; a world that lost her flag is mended. docs/COOP_PLAN.md, "The story is the
world's".

    scripts/coop_story.py build/linux/verdite1 [--room R] [--service URL] [--work DIR]
"""
import argparse
import random
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import coop_pair  # noqa: E402
from coop_floors import wait_part  # noqa: E402

PORTS = (27961, 27962, 27963)  # not the other coop scripts'


def story(game):
    return game.run("story")


def wait_story(game, test, seconds=15):
    """Whether the game's story passes `test` within `seconds`."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if test(story(game)):
            return True
        time.sleep(0.25)
    print(f"{game.name}'s story: {story(game)}")
    return False


def arrived(s):
    return "fairy_arrived" in s["flags"]


def waiting(s):
    return arrived(s) and s["fairyWaiting"]


def warp(game, floor, seconds=60):
    """On `floor` once its arrival has played: until then nothing runs between updates."""
    game.run(f"warp {floor}")
    game.wait(f"floor {floor}", lambda s: s["floor"] == floor)
    deadline = time.monotonic() + seconds
    while game.run("state")["state"]["context"] != "gameplay":
        if time.monotonic() > deadline:
            raise RuntimeError(f"{game.name}: floor {floor}'s arrival never ended")
        time.sleep(0.25)


def main():
    checks = []

    def check(what, ok):
        checks.append((what, ok))
        print(("PASS " if ok else "FAIL ") + what)

    games = []

    def start(name, port, room=""):
        game = coop_pair.Game(name, port, room=room)
        games.append(game)
        return game

    try:
        a = start("a", PORTS[0])
        a.wait("the host's world", lambda s: s["inPlay"])
        b = start("b", PORTS[1])
        b.wait("the guest's arrival", lambda s: s["inPlay"])

        # The party goes to floor 5 before the fairy is freed: the host keeps a floor-5 record
        # with her flag down.
        warp(b, 5)
        wait_part(b, "running", 5)
        check("before she is freed, the fairy does not wait on floor 5", not waiting(story(b)))
        warp(b, 2)
        wait_part(b, "running", 2)
        warp(a, 5)
        wait_part(a, "running", 5)
        check("the host on floor 5 has no fairy yet", not waiting(story(a)))

        print("B frees the fairy on floor 2")
        b.run("fairy free")
        check("the host's world has her arrived", wait_story(a, arrived))
        check("she waits on the host's floor 5 at once, with no reload", wait_story(a, waiting))

        warp(b, 1)
        warp(b, 5)
        wait_part(b, "watching", 5)
        check("B, back on floor 5, finds her waiting", wait_story(b, waiting))
        warp(a, 1)
        wait_part(b, "running", 5)
        check("B, running floor 5 when the host walks off, still has her", wait_story(b, waiting))
        check("the host, gone from floor 5, keeps her arrived", arrived(story(a)))

        # A world from before the story was the room's: floor 2 has her freed, her flag is down.
        c = start("c", PORTS[2], room=coop_pair.ROOM + "mend")
        c.wait("the second room's world", lambda s: s["inPlay"])
        warp(c, 2)
        c.run("fairy lost")
        time.sleep(1)
        check("a lost fairy's flag is down while floor 2 is loaded", not arrived(story(c)))
        warp(c, 5)
        check("once floor 2's record has her gone, she waits on floor 5", wait_story(c, waiting))
    finally:
        for game in games:
            game.quit()

    coop_pair.check_nothing_refused(check)
    failed = [what for what, ok in checks if not ok]
    if failed:
        for log in sorted(coop_pair.WORK.glob("*/log.txt")):
            print(f"--- {log.parent.name}'s log, last lines:")
            print("".join(log.read_text(errors="replace").splitlines(keepends=True)[-20:]))
    print("FAIL" if failed else "PASS", f"({len(checks) - len(failed)} of {len(checks)})")
    return 1 if failed else 0


def parse():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("binary")
    parser.add_argument("--room", default=f"storytest{random.randrange(1 << 30)}")
    parser.add_argument("--service", default="http://127.0.0.1:8787")
    parser.add_argument("--work", help="a new folder for the instances' files and logs, kept")
    args = parser.parse_args()
    coop_pair.BINARY, coop_pair.ROOM, coop_pair.SERVICE = args.binary, args.room, args.service
    return args.work


if __name__ == "__main__":
    kept = parse()
    with tempfile.TemporaryDirectory() as work:
        coop_pair.WORK = Path(kept or work)
        try:
            sys.exit(main())
        finally:
            coop_pair.kill_all()
