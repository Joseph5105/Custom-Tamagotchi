#!/usr/bin/env python3
"""Run every recipe in features/ against the Stick and restore the user's settings.

Usage (outside the sandbox, test build flashed):
  ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/regress.py [--port P]

Writes one transcript to .claude/verify-evidence/regress-<timestamp>.log.
Exit 0 = every recipe passed and settings are back to where they started.
"""
import argparse, os, re, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from drive import Session, find_port  # noqa: E402

BRIGHT = [20, 40, 60, 80, 100]
VOLUME = ["Off", "Low", "Med", "High"]
STATE = re.compile(r"\[state\] mode=(\w+) bright=(\d+)% vol=(\w+) sel=(\w+)")


class Fail(Exception):
    pass


def boot(s):
    s.reset()
    need(s, "Booted: kitty!", 8)
    s.wait(0.5)


def need(s, text, timeout=3):
    if not s.expect(text, timeout):
        raise Fail(f"never saw {text!r}")


def state(s):
    s.pending.clear()
    s.send("?")

    def lines():
        yield from list(s.pending)
        yield from s.read_lines(time.time() + 3)

    for line in lines():
        m = STATE.search(line)
        if m:
            s.pending.clear()
            return {"mode": m[1], "bright": int(m[2]), "vol": m[3], "sel": m[4]}
    raise Fail("no [state] line")


def step(values, current, n=1):
    return values[(values.index(current) + n) % len(values)]


def pet_actions(s):
    boot(s)
    for c, line in (("a", "BtnA: hop"), ("b", "BtnB: blink"), ("p", "BtnPWR: squeak")):
        s.send(c)
        need(s, line)
    if state(s)["mode"] != "pet":
        raise Fail("left the pet screen")


def settings_cycle(s, start):
    boot(s)
    s.send("A")
    need(s, "Open settings")
    need(s, "[settings]")
    st = state(s)
    if (st["mode"], st["sel"]) != ("settings", "bright"):
        raise Fail(f"open state wrong: {st}")
    s.send("a")
    if state(s)["bright"] != step(BRIGHT, start["bright"]):
        raise Fail("A on Bright did not step brightness")
    s.send("b")
    if state(s)["sel"] != "volume":
        raise Fail("B did not move to Volume")
    s.send("a")
    if state(s)["vol"] != step(VOLUME, start["vol"]):
        raise Fail("A on Volume did not step volume")
    s.send("b")
    if state(s)["sel"] != "bright":
        raise Fail("B did not wrap to Bright")
    s.send("p")
    need(s, "Close settings")
    if state(s)["mode"] != "pet":
        raise Fail("PWR did not return to pet")


def persistence(s, start):
    boot(s)  # the previous recipe saved one step on each item
    st = state(s)
    want = (step(BRIGHT, start["bright"]), step(VOLUME, start["vol"]))
    if (st["bright"], st["vol"]) != want:
        raise Fail(f"after reset got {st}, want bright={want[0]} vol={want[1]}")


def hold_a_closes(s):
    boot(s)
    s.send("A")
    need(s, "Open settings")
    s.send("A")
    need(s, "Close settings")


def restore(s, start):
    boot(s)
    s.send("A")
    need(s, "Open settings")
    s.send("a" * (len(BRIGHT) - 1))
    s.send("b")
    s.send("a" * (len(VOLUME) - 1))
    s.send("p")
    need(s, "Close settings")
    boot(s)
    st = state(s)
    if (st["bright"], st["vol"]) != (start["bright"], start["vol"]):
        raise Fail(f"restore failed: now {st}, started {start}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    args = ap.parse_args()
    port = args.port or find_port()
    if not port:
        print("no Stick found", file=sys.stderr)
        return 2
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    path = time.strftime(".claude/verify-evidence/regress-%Y%m%d-%H%M%S.log")
    with open(path, "a") as log:
        s = Session(port, log)
        boot(s)
        start = state(s)
        s.note("--", f"start {start}")
        results = []
        for name, fn in (("pet-actions", lambda: pet_actions(s)),
                         ("settings", lambda: settings_cycle(s, start)),
                         ("settings-persistence", lambda: persistence(s, start)),
                         ("settings-hold-a-closes", lambda: hold_a_closes(s))):
            try:
                fn()
                results.append((name, "PASS", ""))
            except Fail as e:
                results.append((name, "FAIL", str(e)))
        try:
            restore(s, start)
            results.append(("restore", "PASS", ""))
        except Fail as e:
            results.append(("restore", "FAIL", str(e)))
        for name, verdict, why in results:
            s.note("==", f"{verdict} {name} {why}")
    print(f"evidence: {path}")
    return 0 if all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
