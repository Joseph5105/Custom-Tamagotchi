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
ICONS = ["Feed", "Play", "Clean", "Sleep", "Stats"]  # action bar, left to right
STATE = re.compile(r"\[state\] (.*)")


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
            st = dict(field.split("=", 1) for field in m[1].split())
            st["bright"] = int(st["bright"].rstrip("%"))
            return st
    raise Fail("no [state] line")


def step(values, current, n=1):
    return values[(values.index(current) + n) % len(values)]


def press(s, c, *want, never=()):
    """Send one button char and check the lines the firmware prints in the next 0.6 s."""
    s.pending.clear()
    s.send(c)
    s.wait(0.2)
    lines = list(s.pending)
    s.pending.clear()
    for text in want:
        if not any(text in line for line in lines):
            raise Fail(f"{c!r} never printed {text!r}")
    for text in never:
        if any(text in line for line in lines):
            raise Fail(f"{c!r} printed {text!r}")


def bar_is(s, want):
    got = state(s).get("bar")
    if got != want:
        raise Fail(f"bar={got}, want bar={want}")


def pet_actions(s):
    boot(s)
    for c, line in (("a", "BtnA: hop"), ("p", "BtnPWR: squeak")):
        s.send(c)
        need(s, line)
    st = state(s)
    if (st["mode"], st.get("bar")) != ("pet", "hidden"):
        raise Fail(f"want mode=pet bar=hidden, got {st}")


def action_bar(s):
    boot(s)
    bar_is(s, "hidden")
    press(s, "b", "Bar: show", never=["BtnB: blink"])
    bar_is(s, "Feed")
    for name in ICONS[1:] + ICONS[:1]:  # Play to Stats, then wrap to Feed
        press(s, "b", f"Bar: {name}")
    bar_is(s, "Feed")
    # A does the selected action and hides the bar. B reopens it on the same icon.
    for i, name in enumerate(ICONS):
        if i:
            press(s, "b", "Bar: show")
            press(s, "b", f"Bar: {name}")
        press(s, "a", f"Action: {name}", "Bar: hide (action)", never=["BtnA: hop"])
        bar_is(s, "hidden")
    press(s, "b", "Bar: show")
    press(s, "p", "Bar: hide (pwr)", never=["BtnPWR: squeak"])
    bar_is(s, "hidden")
    # Hold A still opens Settings, and the bar is gone when the pet screen comes back
    press(s, "b", "Bar: show")
    press(s, "A", "Bar: hide (leave)", "Open settings")
    press(s, "p", "Close settings")
    st = state(s)
    if (st["mode"], st.get("bar")) != ("pet", "hidden"):
        raise Fail(f"after Settings want mode=pet bar=hidden, got {st}")


def action_bar_timeout(s):
    boot(s)
    press(s, "b", "Bar: show")
    s.wait(3)
    press(s, "b", "Bar: Play")  # restarts the 5 s timer
    s.wait(3)                   # 6.6 s after the show, 3.6 s after the last B
    bar_is(s, "Play")
    need(s, "Bar: hide (timeout)", 2)  # due 5 s after the last B, about 1 s from now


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
                         ("action-bar", lambda: action_bar(s)),
                         ("action-bar-timeout", lambda: action_bar_timeout(s)),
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
