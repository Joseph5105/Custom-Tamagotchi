#!/usr/bin/env python3
"""Run every recipe in features/ against the Stick, then put back the user's settings and pet.

Usage (outside the sandbox, test build flashed):
  ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/regress.py [--port P]

Writes one transcript to .claude/verify-evidence/regress-<timestamp>.log, starting with the git
commit it ran against, and a copy of the Stick's NVS partition next to it (-nvs.bin).
Exit 0 = every recipe passed and the settings and the pet are back to where they started.

The pet is saved from milestone 5 on. Before any recipe runs, esptool copies the NVS partition
(settings and pet save) to the -nvs.bin file. Every recipe starts a new pet with the test hook's
`n`, and at the end esptool writes the copy back, so the user's pet returns and catches up on
the minutes the run took. Recipes that check exact pet stats finish well inside a minute of
their `n`, before the first real-time tick. They check `age` too, so a stray tick fails loudly.

From milestone 7 a new pet is an Egg. boot() hatches it with five of the hook's one-minute
warps (`m`), so most recipes start from a Baby aged HATCH minutes. Since the 2026-12-22 scan a
new egg is held in its box: it lives no real time until the first A, B or PWR press or phone
action. Warps still tick it, and most recipes press a button soon after boot(). A recipe that
counts real minutes before any press releases the pet first.

From milestone 8, if the user left Wi-Fi on, the run turns it off first, so every recipe starts
from the same Stick, and the NVS write-back turns it on again. The HTTP side of the web app has
its own script, web_check.py, because it needs this Mac to join the Stick's network.

From 10a, Wi-Fi has three modes: off, local (M8's access point) and online (the home Wi-Fi). The
recipes that need a home Wi-Fi save one that doesn't exist with the test hook's `h`. The ntp
recipe checks the clock over NTP only when the Stick holds the user's own home Wi-Fi. After the
NVS write-back, esptool reads the partition again, before any boot, and its sha1 must match the
copy's.
"""
import argparse, calendar, hashlib, os, re, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from drive import Session, find_port, mask  # noqa: E402

BRIGHT = [20, 40, 60, 80, 100]
VOLUME = ["Off", "Low", "Med", "High"]
ICONS = ["Feed", "Play", "Clean", "Sleep", "Stats"]  # action bar, left to right, healthy pet
PET_NUMBERS = ("full", "happy", "hyg", "energy", "poops", "asleep", "sick", "age", "mistakes",
               "epoch", "last", "board", "usb", "usb_ma", "bat_ma", "sound", "bob_ms", "loop_ms",
               "sta", "heap", "heap_min", "heap_block", "fps", "held")
PET_FIELDS = ("stage", "form", "full", "happy", "hyg", "energy", "poops", "asleep", "sick", "age",
              "mistakes", "last")
STATE = re.compile(r"\[state\] (.*)")
ESPTOOL = os.path.expanduser("~/.platformio/packages/tool-esptool/esptool")
NVS = ("0x9000", "0x5000")  # the nvs partition, the same in the default and min_spiffs tables
HOLD_S = 130                # save-catchup keeps the Stick in reset this long: over 2 minutes
HATCH = 5                   # minutes from a new egg to a Baby (ARCHITECTURE.md section 8)
DAY = 24                    # hours, for the hook's t
LOOP_MS = 100               # the longest gap between two loops that counts as not stalled
BOB_MS = (500, 560)         # the bob's gap: every 500 ms, plus a loop or two
WAKE_S = 75                 # the test hook's f makes the timer wake come after 60 s, plus the boot
HEAP_FLOOR = 60 * 1024      # Part C row 8: free heap stays above 60 KB with Wi-Fi on
AP_IP = "192.168.4.1"
LOCAL_ON = re.compile(r"Wi-Fi: local (Tamagotchi-[0-9A-F]{4}) 192\.168\.4\.1(?: pass ([a-z0-9]+))?")
PASSWORD = re.compile(r"[a-km-np-z2-9]{10}")  # 10 chars, no l, o, 0 or 1
MODES = ("off", "local", "online")
MODE_LINE = {"off": "Wi-Fi: off", "local": "Wi-Fi: local", "online": "Wi-Fi: online"}
TEST_SSID = "tama-test-nonexistent"
JOINING = re.compile(r"Wi-Fi: online, joining (.+)$")
JOIN_STALL_MS = 400
BROKER_TIMEOUT_MS = 3000    # BROKER_TIMEOUT_S in src/net.cpp caps each of the TCP connect, the TLS
CONNECT_STALL_MS = 3 * BROKER_TIMEOUT_MS + JOIN_STALL_MS  # handshake and CONNACK in one loop
JOIN_FAIL_S = 25
RETRY_FIRST_S = 15
NTP_S = 30
SHOT_S = 3                  # Part C 9a: a shot takes under 3 s over serial
SHOT_LOOP_MS = 60
BG = 0x1907                 # BG in src/screens/pet_screen.cpp, color565(30, 35, 60)
ACCENT = 0xFC60             # ACCENT in src/screens/setup_prompt.cpp, color565(255, 140, 0)
PROMPT_BG = 0x10A4          # BOX there, color565(20, 22, 35)
EYE = 0x1882                # CAT_PALETTE[7] in include/sprites.h
LID = 0x5162                # CAT_PALETTE[1]: a blink draws the eyes' middle row as outline
CAT_W, CAT_H = 32, 40       # CAT_PIXELS
BABY_PX = 2
EYES = ((8, 13), (23, 13))  # each eye's center in CAT_PIXELS, (column, row)
SHOT_TRIES = 2              # a blink lasts 300 ms, and the next comes 3 s or more later
SCENE_S = {"Feed": 1.5, "Snack": 1.0, "Play": 1.5, "Clean": 1.5, "Sleep": 1.2, "Wake": 1.2,
           "Medicine": 1.2}  # each action's scene length (src/anim.cpp)
REFUSED_S = 0.6             # a refused action's scene, except on an Egg
SCENE_FPS = 20              # Part C 9b: a scene redraws at least 20 times a second
SCENE_LOOP_MS = 60
FISH_BLUE = 0x447B          # the fish's body color in PROP_PALETTE, include/sprites.h
FISH_PX = 4                 # a shot shows the fish within 4 px of where sceneAt() put it
FISHES = ("fish", "bitten")
KEY_COLORS = {"ball": 0xE146, "sponge": 0xF645, "moon": 0xF754, "sun": 0xFD43, "pill": 0xEA8F,
              "plus": 0x3E4B, "cross": 0xD8E3}  # PROP_PALETTE colors no other sprite uses
BONE = 0xF7BD               # PROP_PALETTE's bone white
POOP = 0x8AA5               # ICON_PALETTE's poop brown
BG_DIM = (BG, 0x18E6, 0x10A4, 0x0863)  # BG_DIM in pet_screen.cpp, from day (0) to night (3)
SLEEP_STEPS = (300, 600, 900)  # Sleep's dim beats in src/anim.cpp: one step darker at each
WAKE_STEPS = (300, 550, 750)   # Wake's: one step brighter at each


class Fail(Exception):
    pass


def boot(s, new_pet=True, hold=0.1):
    """Reset the Stick and return the lines it printed up to `Booted: kitty!`. With new_pet, the
    test hook's `n` then starts a new pet and hatches it, so the recipe starts from a Baby aged
    HATCH minutes and doesn't depend on the saved pet."""
    s.pending.clear()
    s.reset(hold)
    lines = booted(s, 8)
    if lines is None:
        raise Fail("never saw 'Booted: kitty!'")
    if new_pet:
        press(s, "n", "Pet: new", "Saved: change")
        hatch(s)
    return lines


def hatch(s):
    """Five one-minute warps: the egg stays an egg for four, and hatches on the fifth."""
    for _ in range(HATCH - 1):
        press(s, "m", "[hook] m", never=["Stage:"])
    press(s, "m", "Stage: Egg -> Baby, form Baby", "Saved: stage")


def booted(s, timeout):
    """The lines up to `Booted: kitty!`, or None if it doesn't come within `timeout`."""
    lines = []
    for line in s.read_lines(time.time() + timeout):
        lines.append(line)
        if "Booted: kitty!" in line:
            s.pending.clear()
            s.wait(0.5)
            return lines
    return None


def first_boot(s):
    """The Stick's first boot after esptool left it in the bootloader. Opening the port resets
    it on some Macs, so wait for that boot before resetting it ourselves."""
    return booted(s, 3) or boot(s, new_pet=False)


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
        st = parse_state(line)
        if st:
            s.pending.clear()
            return st
    raise Fail("no [state] line")


def parse_state(line):
    """The fields of a [state] line, numbers as ints, or None for any other line."""
    m = STATE.search(line)
    if not m:
        return None
    st = dict(field.split("=", 1) for field in m[1].split())
    st["bright"] = int(st["bright"].rstrip("%"))
    for key in PET_NUMBERS:
        if key in st:
            st[key] = int(st[key])
    return st


def step(values, current, n=1):
    return values[(values.index(current) + n) % len(values)]


def press(s, c, *want, never=()):
    """Send one button char, check the lines the firmware prints in the next 0.6 s, return them."""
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
    return lines


def bar_is(s, want):
    got = state(s).get("bar")
    if got != want:
        raise Fail(f"bar={got}, want bar={want}")


def is_state(s, **want):
    """Read [state] and check the given fields, such as is_state(s, mode="pet", full=65)."""
    st = state(s)
    got = {k: st.get(k) for k in want}
    if got != want:
        raise Fail(f"want {want}, got {got}")
    return st


def check(ok, why):
    if not ok:
        raise Fail(why)


def tick_hours(s, n):
    for _ in range(n):
        press(s, "t", "[hook] t")


def bar_to(s, *names):
    """Show the bar, then press B once per name and check each icon it lands on."""
    press(s, "b", "Bar: show")
    for name in names:
        press(s, "b", f"Bar: {name}")


def act(s, name):
    """A on the shown bar does `name`, and the pet accepts it."""
    press(s, "a", f"Action: {name}", "Bar: hide (action)", never=["(refused)", "BtnA: hop"])
    scene_over(s, name)


def scene_over(s, name):
    """`name` was just accepted. Wait out its scene, which drops the button presses sent in it."""
    if name in SCENE_S:
        s.wait(SCENE_S[name])


def refuse(s, c, name, *want, never=()):
    """`c` does `name`, the pet refuses it, and press() checks the rest. Wait out the Refused scene,
    which drops the button presses sent in it."""
    lines = press(s, c, f"Action: {name} (refused)", *want, never=never)
    s.wait(REFUSED_S)
    return lines


def pet_actions(s):
    boot(s)
    for c, line in (("a", "BtnA: hop"), ("p", "BtnPWR: squeak")):
        s.send(c)
        need(s, line)
    st = state(s)
    if (st["mode"], st.get("bar")) != ("pet", "hidden"):
        raise Fail(f"want mode=pet bar=hidden, got {st}")


def take_shot(s, name):
    got = s.shot(time.strftime(f".claude/verify-evidence/{name}-%Y%m%d-%H%M%S.png"))
    if not got:
        raise Fail("no good shot: see the log")
    return got


def box(shot, bg):
    off = [i for i, c in enumerate(shot.pixels) if c != bg]
    check(off, "the shot is all background")
    xs, ys = [i % shot.w for i in off], [i // shot.w for i in off]
    return min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1


def shot_pet(s):
    """9a: the hook's s prints the canvas, and tools/shot.py makes it a 135 x 240 PNG. A fresh Baby
    is the only thing on BG: every other pixel fits in one 64 x 80 box (x2), and each eye's center
    has the eye color. The shot takes under 3 s, and the loops after it are back under 60 ms.
    [state] reads scene=none, and fps= counts the idle pet screen's redraws: the bob's 2 a second,
    plus a blink."""
    boot(s)
    calm = is_state(s, mode="pet", bar="hidden", scene="none")
    for attempt in range(1, SHOT_TRIES + 1):
        before = state(s)
        shot, secs = take_shot(s, f"shot-pet-{attempt}")
        during = state(s)
        check((shot.w, shot.h, shot.scene) == (135, 240, "none"), f"the shot is {shot}")
        left, top, w, h = box(shot, BG)
        check((w, h) == (CAT_W * BABY_PX, CAT_H * BABY_PX), f"non-BG pixels fill {w}x{h} at ({left}, {top})")
        eyes = [shot.at(left + x * BABY_PX + BABY_PX // 2, top + y * BABY_PX + BABY_PX // 2) for x, y in EYES]
        if eyes != [LID, LID]:
            break
        s.note("--", "the shot caught a blink, so one more")
    check(eyes == [EYE, EYE], f"eye centers {[hex(c) for c in eyes]}, want {hex(EYE)}")
    s.wait(1.0)
    after = state(s)
    s.note("--", f"shot: {secs:.2f} s from s to [shot end], the kitten at ({left}, {top}); loop_ms before"
                 f" {before['loop_ms']}, across the shot {during['loop_ms']}, a second after {after['loop_ms']};"
                 f" fps={calm['fps']} idle")
    check(secs < SHOT_S, f"the shot took {secs:.2f} s")
    check(after["loop_ms"] < SHOT_LOOP_MS, f"a loop after the shot took {after['loop_ms']} ms")
    check(1 <= calm["fps"] <= 4, f"the idle pet screen pushed {calm['fps']} frames in a second")


def send_raw(s, chars):
    """Send chars at once, with no wait between them. The firmware still takes one a loop."""
    s.pending.clear()
    s.note(">>", chars)
    s.ser.write(chars.encode())


def prop_frame(s, name, scene, at_ms, kinds, color):
    """Take a shot of `scene` about at_ms in, and check that `color` is where sceneAt() put the
    props named in `kinds`: the color's bounding box is centered within FISH_PX of the middle of
    their centers in the header (one prop, or a pair of the same sprite).
    Returns the shot and the kind it found."""
    shot, _ = take_shot(s, name)
    check(shot.scene == scene and shot.scene_ms is not None, f"not a {scene} frame: {shot}"[:200])
    check(abs(shot.scene_ms - at_ms) <= 120, f"the frame is {shot.scene_ms} ms in, want about {at_ms}")
    props = [(p, x, y) for p, x, y in shot.props if p in kinds]
    check(props and len({p for p, _, _ in props}) == 1,
          f"want one kind of {kinds} at {shot.scene_ms} ms, the props are {shot.props}")
    kind = props[0][0]
    x = (min(p[1] for p in props) + max(p[1] for p in props)) / 2
    y = (min(p[2] for p in props) + max(p[2] for p in props)) / 2
    got = [(i % shot.w, i // shot.w) for i, c in enumerate(shot.pixels) if c == color]
    check(got, f"no {kind} color {color:#06x} in the shot at {shot.scene_ms} ms")
    xs, ys = [p[0] for p in got], [p[1] for p in got]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    s.note("--", f"{name}: {shot.scene_ms} ms in, sceneAt() put the {kind} at ({x}, {y}), its color"
                 f" spans ({min(xs)}..{max(xs)}, {min(ys)}..{max(ys)}), centered ({cx}, {cy});"
                 f" props {shot.props}")
    check(max(abs(cx - x), abs(cy - y)) <= FISH_PX, f"the {kind}'s color is centered at ({cx}, {cy}),"
                                                     f" sceneAt() put it at ({x}, {y})")
    return shot, kind


def fish_frame(s, name, at_ms):
    """prop_frame() for the Feed scene's fish. Returns the frame's time into the scene and the fish's name."""
    shot, kind = prop_frame(s, name, "feed", at_ms, FISHES, FISH_BLUE)
    return shot.scene_ms, kind


def feed_frames(s, name, *at_ms):
    """A web Feed, then a fish_frame() at each time into its scene."""
    send_raw(s, "w")
    lines_until(s, "Action: Feed", 2)
    t0 = time.time()
    got = []
    for at in at_ms:
        s.wait(max(0.0, t0 + at / 1000 - time.time()))
        got.append(fish_frame(s, f"{name}-{at}", at))
    s.wait(max(0.0, t0 + SCENE_S["Feed"] + 0.2 - time.time()))
    return got


def bar_start(s, name):
    """Show the bar, press B until it lands on `name`, and send A. Returns the time the Stick
    printed `Action: <name>`, the scene's start."""
    press(s, "b", "Bar: show")
    on = state(s)["bar"]
    for _ in range(7):
        if on == name:
            send_raw(s, "a")
            lines_until(s, f"Action: {name}", 2)
            return time.time()
        lines = press(s, "b", "Bar: ")
        on = next(line.split("Bar: ", 1)[1] for line in lines if "Bar: " in line)
    raise Fail(f"the bar never showed {name}")


def scene_speed(s, scene, start, ms, at_s=1.0):
    """start() starts `scene`, `ms` long. [state] at_s in reads scene=<scene>, at least SCENE_FPS
    frames in the last second and no loop over SCENE_LOOP_MS, and after the scene scene=none."""
    t0 = start(s)
    s.wait(max(0.0, t0 + at_s - time.time()))
    mid = state(s)
    s.wait(max(0.0, t0 + ms / 1000 + 0.2 - time.time()))
    end = state(s)
    s.note("--", f"{scene}: {at_s} s in fps={mid['fps']} loop_ms={mid['loop_ms']}; after it scene={end['scene']}")
    check(mid["scene"] == scene, f"{at_s} s in: {mid}")
    check(mid["fps"] >= SCENE_FPS, f"the {scene} scene drew {mid['fps']} frames in a second")
    check(mid["loop_ms"] <= SCENE_LOOP_MS, f"a loop in the {scene} scene took {mid['loop_ms']} ms")
    check(end["scene"] == "none", f"the {scene} scene never ended: {end}")


def scene_shots(s, scene, start, ms, frames):
    """start() starts `scene`, then a prop_frame() at each (aim_ms, kinds, color) in frames.
    A frame lands 70 to 100 ms after its aim. Returns the shots."""
    t0 = start(s)
    shots = []
    for aim, kinds, color in frames:
        s.wait(max(0.0, t0 + aim / 1000 - time.time()))
        shot, _ = prop_frame(s, f"scene-{scene}-{aim}", scene, aim + 85, kinds, color)
        shots.append(shot)
    s.wait(max(0.0, t0 + ms / 1000 + 0.2 - time.time()))
    return shots


def scene_play(s):
    """9c: Play throws the ball. It flies in from the lower right, the kitten catches it above its
    head about 600 ms in, and bats it off the left edge. Two shots show the ball's red where
    sceneAt() put it, the first above the head."""
    boot(s)
    start = lambda s: bar_start(s, "Play")  # noqa: E731
    scene_speed(s, "play", start, 1500)
    caught, batted = scene_shots(s, "play", start, 1500,
                                 [(560, ("ball",), KEY_COLORS["ball"]), (900, ("ball",), KEY_COLORS["ball"])])
    ball = next(p for p in caught.props if p[0] == "ball")
    head = 196 - CAT_H * BABY_PX  # a fresh Baby's head, its top edge at rest
    check(ball[2] < head, f"at {caught.scene_ms} ms the ball is at {ball}, not above the head at y={head}")
    bar_over_scene(s)


def bar_over_scene(s):
    """A web Feed while the bar is shown: the bar stays, and the scene's props stay above it and the
    poops (PROP_FLOOR). A shot after the bones land shows their white wholly above y=202, and a
    poop icon's color in the poop row."""
    tick_hours(s, 3)  # a poop
    is_state(s, poops=1)
    press(s, "b", "Bar: show")
    send_raw(s, "w")
    lines_until(s, "Action: Feed", 2)
    t0 = time.time()
    s.wait(1.25)
    shot, _ = take_shot(s, "scene-feed-bar")
    st = state(s)
    bones = [i // shot.w for i, c in enumerate(shot.pixels) if c == BONE]
    s.note("--", f"bar over Feed: {shot.scene_ms} ms in, bar={st['bar']}, bones' rows {min(bones, default=None)}"
                 f"..{max(bones, default=None)}, props {shot.props}")
    check(shot.scene == "feed" and st["bar"] != "hidden", f"want the bar shown over a Feed frame: {shot}, bar={st['bar']}"[:200])
    check(bones and max(bones) < 202, f"the bones reach row {max(bones, default=None)}, into the bar")
    s.wait(max(0.0, t0 + SCENE_S["Feed"] + 0.2 - time.time()))
    # The bar covers the poop row while shown, as before 9c. Once it hides, a Feed's bones land
    # above the poops and leave them whole.
    need(s, "Bar: hide (timeout)", 6)
    send_raw(s, "w")
    lines_until(s, "Action: Feed", 2)
    t0 = time.time()
    s.wait(1.25)
    shot, _ = take_shot(s, "scene-feed-poops")
    bones = [i // shot.w for i, c in enumerate(shot.pixels) if c == BONE]
    poop = [i // shot.w for i, c in enumerate(shot.pixels) if c == POOP]
    s.note("--", f"Feed over a poop: {shot.scene_ms} ms in, bones' rows ..{max(bones, default=None)},"
                 f" poop rows {min(poop, default=None)}..{max(poop, default=None)}")
    check(shot.scene == "feed" and bones and max(bones) < 202, f"the bones reach row {max(bones, default=None)}")
    check(poop and min(poop) >= 210, f"the poop's rows are {min(poop, default=None)}.., want the poop row from 210")
    s.wait(max(0.0, t0 + SCENE_S["Feed"] + 0.2 - time.time()))


def scene_queue(s):
    """9c: what a fast web user meets. The page disables its buttons from a tap until 300 ms after
    the reply, then reads /api/pet, so it taps at most about every 0.4 s. The hook's w posts a Feed
    every 0.4 s, twelve times. The queue holds 4 and drains one a scene, so taps that land while
    it is full get 503 (busy). Notes which taps got 503, then waits for the queue to drain."""
    boot(s)
    got = []
    t0 = time.time()
    for i in range(12):
        s.wait(max(0.0, t0 + i * 0.4 - time.time()))
        send_raw(s, "w")
        line = next(l for l in lines_until(s, "Web: ", 1) if "Web: " in l)
        got.append(line.split("Web: ", 1)[1].split()[0])
    s.note("--", f"a w every 0.4 s: {' '.join(got)}; first 503 at tap {got.index('503') + 1 if '503' in got else None}")
    check(got[:5] == ["202"] * 5, f"the first five taps should all be queued: {got}")
    s.wait(4 * SCENE_S["Feed"] + 0.5)
    is_state(s, scene="none")


def scene_clean(s):
    """9c: Clean wipes the kitten with a sponge, left to right, as bubbles rise. Two shots show the
    sponge's yellow where sceneAt() put it, left of the kitten's middle and then right of it."""
    boot(s)
    tick_hours(s, 3)  # a poop, so there is something to clean
    is_state(s, poops=1)
    start = lambda s: bar_start(s, "Clean")  # noqa: E731
    scene_speed(s, "clean", start, 1500)
    left, right = scene_shots(s, "clean", start, 1500,
                              [(300, ("sponge",), KEY_COLORS["sponge"]), (850, ("sponge",), KEY_COLORS["sponge"])])
    xs = [next(p[1] for p in shot.props if p[0] == "sponge") for shot in (left, right)]
    check(xs[0] < 67 < xs[1], f"the sponge went from x={xs[0]} to x={xs[1]}, not across the kitten at x=67")
    is_state(s, poops=0, hyg=100)


def dim_frame(shot, steps, start_dim, down):
    """The background pixel at (0, 100) has the dim step the scene reached at the frame's time."""
    passed = sum(shot.scene_ms >= t for t in steps)
    want = start_dim + passed if down else start_dim - passed
    got = shot.at(0, 100)
    check(got == BG_DIM[want], f"at {shot.scene_ms} ms the background is {got:#06x}, want dim {want} {BG_DIM[want]:#06x}")
    return want


def scene_sleep(s):
    """9c: Sleep darkens the screen in three steps by 900 ms as the moon slides in, and Wake
    brightens it as the sun rises. Two shots of each show the moon's or the sun's color where
    sceneAt() put it, and the background at the dim step for that time."""
    boot(s)
    sleep = lambda s: bar_start(s, "Sleep")  # noqa: E731
    wake = lambda s: bar_start(s, "Wake")  # noqa: E731
    scene_speed(s, "sleep", sleep, 1200)
    scene_speed(s, "wake", wake, 1200)
    moon = ("moon",), KEY_COLORS["moon"]
    sun = ("sun",), KEY_COLORS["sun"]
    dims = [dim_frame(shot, SLEEP_STEPS, 0, True)
            for shot in scene_shots(s, "sleep", sleep, 1200, [(380, *moon), (900, *moon)])]
    is_state(s, asleep=1)
    dims += [dim_frame(shot, WAKE_STEPS, 3, False)
             for shot in scene_shots(s, "wake", wake, 1200, [(380, *sun), (900, *sun)])]
    is_state(s, asleep=0)
    s.note("--", f"dim steps in the four shots: {dims}")


def scene_medicine(s):
    """9c: Medicine drops a pill into the mouth, then the kitten makes a sour face, and green plus
    signs rise. Shots show the pill's color, then the two plus signs', where sceneAt() put them."""
    boot(s)
    tick_hours(s, 10)  # three poops left 15 minutes make it sick, as in pet-sick
    is_state(s, sick=1)
    start = lambda s: bar_start(s, "Medicine")  # noqa: E731
    scene_speed(s, "medicine", start, 1200)
    tick_hours(s, 1)  # the poops are still there, so it falls sick again
    is_state(s, sick=1)
    scene_shots(s, "medicine", start, 1200,
                [(250, ("pill",), KEY_COLORS["pill"]), (950, ("plus",), KEY_COLORS["plus"])])
    is_state(s, sick=0)


def scene_refused(s):
    """9c: a refused action plays Refused: a red X over the head as the kitten shakes it. A web Feed
    to a sleeping pet is refused. Three in a row play back to back from the queue, so [state]
    1.3 s in counts a second of scene. Two shots show the X's red where sceneAt() put it, and
    the background stays the sleeping pet's."""
    boot(s)
    do(s, "Sleep")

    def refused(s):
        send_raw(s, "w")
        lines_until(s, "Action: Feed (refused)", 2)
        return time.time()

    def three(s):
        send_raw(s, "www")
        lines_until(s, "Action: Feed (refused)", 2)
        return time.time()

    scene_speed(s, "refused", three, 1800, at_s=1.3)
    shots = scene_shots(s, "refused", refused, 600,
                        [(100, ("cross",), KEY_COLORS["cross"]), (400, ("cross",), KEY_COLORS["cross"])])
    for shot in shots:
        check(shot.at(0, 100) == BG_DIM[3], f"at {shot.scene_ms} ms the background is {shot.at(0, 100):#06x}")
    is_state(s, asleep=1, full=80)


def scene_feed(s):
    """9b: Feed plays its scene. A web Feed (the hook's w) prints Action: Feed, and [state] reads
    scene=feed. The scene redraws at least 20 times a second with no loop over 60 ms, and 1.6 s
    later scene=none and the bob is back. Shots about 300 and 900 ms in show the fish's blue
    within 4 px of where sceneAt() put it. A second w during the scene waits in the queue and
    plays when the first scene ends. Short presses in a scene are dropped, and hold A still opens
    Settings, which ends it. Then the same frame for a Child and a Teen, for the review."""
    boot(s)
    calm = is_state(s, mode="pet", bar="hidden", scene="none")
    s.wait(0.6)
    send_raw(s, "w?")  # one char a loop: the [state] comes the loop after the action
    lines = lines_until(s, "[state]", 3)
    for text in ("Web: 202 feed", "Action: Feed"):
        check(any(text in line for line in lines), f"w never printed {text!r}: {lines}")
    first = parse_state(lines[-1])
    check(first["scene"] == "feed", f"after w: {first}")
    s.wait(1.0)
    mid = state(s)  # about 1.05 s in, so its last second is all scene
    s.wait(1.2)
    end = state(s)
    s.note("--", f"Feed: idle fps={calm['fps']}; in the scene fps={mid['fps']} loop_ms={first['loop_ms']},"
                 f"{mid['loop_ms']}; after it scene={end['scene']} bob_ms={end['bob_ms']}")
    check(mid["scene"] == "feed", f"the scene ended before 1 s: {mid}")
    check(mid["fps"] >= SCENE_FPS, f"the scene drew {mid['fps']} frames in a second")
    for st in (first, mid):  # first's gaps cover the loop that started the scene
        check(st["loop_ms"] <= SCENE_LOOP_MS, f"a loop around the scene took {st['loop_ms']} ms")
    check(end["scene"] == "none", f"the scene never ended: {end}")
    check(BOB_MS[0] <= end["bob_ms"] < BOB_MS[1], f"the bob never came back: {end}")

    # A frame lands 70 to 100 ms after its aim, and the bitten fish shows until 999 ms
    feed_frames(s, "scene-feed-baby", 300, 820)

    send_raw(s, "w")
    lines_until(s, "Action: Feed", 2)
    t_first = time.time()
    s.wait(0.3)
    send_raw(s, "w")
    lines = lines_until(s, "Action: Feed", 3)
    gap = time.time() - t_first
    s.note("--", f"the second w played {gap:.2f} s after the first")
    check(any("Web: 202 feed" in line for line in lines), f"the second w was not queued: {lines}")
    check(SCENE_S["Feed"] - 0.1 <= gap <= SCENE_S["Feed"] + 0.25, f"the second Feed came {gap:.2f} s after the first")
    is_state(s, scene="feed")
    s.wait(SCENE_S["Feed"])

    send_raw(s, "w")
    lines_until(s, "Action: Feed", 2)
    send_raw(s, "bap")
    s.wait(0.4)
    for c, never in (("b", "Bar: show"), ("a", "BtnA: hop"), ("p", "BtnPWR: squeak")):
        check(any(f"[hook] {c}" in line for line in s.pending), f"{c!r} never reached the Stick")
        check(not any(never in line for line in s.pending), f"{c!r} in the scene printed {never!r}")
    s.wait(SCENE_S["Feed"])
    send_raw(s, "w")
    lines_until(s, "Action: Feed", 2)
    s.wait(0.3)
    press(s, "A", "Open settings")
    is_state(s, mode="settings", scene="none")
    press(s, "p", "Close settings")
    is_state(s, mode="pet", scene="none")

    for stage, hours in (("Child", DAY), ("Teen", 2 * DAY)):
        send_raw(s, "t" * hours)
        lines_until(s, f"Stage: {'Baby' if stage == 'Child' else 'Child'} -> {stage}", 5)
        s.wait(1.5)
        is_state(s, stage=stage, form=stage, scene="none")
        feed_frames(s, f"scene-feed-{stage.lower()}", 550)


def action_bar(s):
    boot(s)
    bar_is(s, "hidden")
    press(s, "b", "Bar: show", never=["BtnB: blink"])
    bar_is(s, "Feed")
    for name in ICONS[1:] + ICONS[:1]:  # Play to Stats, then wrap to Feed
        press(s, "b", f"Bar: {name}")
    bar_is(s, "Feed")
    # A does the selected pet action and hides the bar. B reopens it on the same icon.
    for i, name in enumerate(ICONS[:-1]):
        if i:
            bar_to(s, name)
        act(s, name)
        bar_is(s, "hidden")
    # Stats is navigation, not an action: A opens the Stats screen, then A or PWR comes back
    bar_to(s, "Stats")
    press(s, "a", "Bar: hide (leave)", "Open stats", never=["Action: Stats"])
    is_state(s, mode="stats", bar="hidden")
    press(s, "a", "Close stats")
    is_state(s, mode="pet", bar="hidden")
    press(s, "b", "Bar: show")
    bar_is(s, "Stats")
    press(s, "a", "Open stats")
    press(s, "p", "Close stats", never=["BtnPWR: squeak"])
    is_state(s, mode="pet", bar="hidden")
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


def pet_stats(s):
    boot(s)
    is_state(s, stage="Baby", form="Baby", full=80, happy=80, hyg=100, energy=100, poops=0,
             asleep=0, sick=0, age=HATCH, mistakes=0)
    tick_hours(s, 1)
    is_state(s, full=80 - 15, age=HATCH + 60)  # an awake hour costs exactly 15 fullness
    bar_to(s)
    act(s, "Feed")
    is_state(s, full=65 + 25, age=HATCH + 60)
    tick_hours(s, 2)
    is_state(s, full=90 - 30, poops=1, age=HATCH + 180)  # a poop every 3 awake hours
    bar_to(s, "Play", "Clean")
    act(s, "Clean")
    is_state(s, poops=0, hyg=100)
    bar_to(s, "Sleep")
    act(s, "Sleep")
    is_state(s, asleep=1)
    # Asleep, the Sleep item reads Wake and every other action is refused
    press(s, "b", "Bar: show")
    bar_is(s, "Wake")
    press(s, "b", "Bar: Stats")
    press(s, "b", "Bar: Feed")
    refuse(s, "a", "Feed", "Bar: hide (action)")
    is_state(s, full=60, asleep=1)
    bar_to(s, "Play", "Clean", "Wake")
    act(s, "Wake")
    is_state(s, asleep=0, full=60, age=HATCH + 180)


def pet_sick(s):
    boot(s)
    tick_hours(s, 9)
    is_state(s, poops=3, sick=0, age=HATCH + 540)
    tick_hours(s, 1)
    is_state(s, poops=3, sick=1, age=HATCH + 600)  # 15 minutes with 3 poops makes it sick
    bar_to(s, "Play")
    refuse(s, "a", "Play", "Bar: hide (action)")  # a sick pet won't play
    is_state(s, sick=1)
    bar_to(s, "Clean", "Sleep", "Medicine")  # Medicine shows up, just before Stats
    act(s, "Medicine")
    is_state(s, sick=0)
    # Cured: the bar reopens on the item after Medicine, and Medicine is gone from the cycle
    press(s, "b", "Bar: show")
    bar_is(s, "Stats")
    for name in ICONS:
        press(s, "b", f"Bar: {name}")


def stats_screen(s):
    boot(s)
    bar_to(s, *ICONS[1:])
    press(s, "a", "Open stats")
    press(s, "b", never=["Close stats", "Bar:"])  # B does nothing here
    tick_hours(s, 1)                              # the pet lives on behind the screen
    is_state(s, mode="stats", full=65, age=HATCH + 60)
    press(s, "A", "Close stats", never=["Open settings"])  # hold A goes back to the pet
    is_state(s, mode="pet")


def save_catchup(s):
    """Part C row 5: change the stats, hold the Stick in reset (the CPU is off, the RTC runs on),
    and the pet comes back with the same stats changed by exactly the minutes that passed."""
    boot(s)
    bar_to(s, "Play")
    act(s, "Play")          # full 75, happy 100, hyg 95, energy 90
    bar_to(s, "Clean", "Sleep")
    act(s, "Sleep")         # asleep, energy rises 2 a minute
    before = is_state(s, full=75, happy=100, hyg=95, energy=90, asleep=1, age=HATCH)
    lines = boot(s, new_pet=False, hold=HOLD_S)
    after = state(s)
    lived = after["age"] - before["age"]
    s.note("--", f"lived {lived} min while held in reset, clock={after['clock']}")
    if after["clock"] == "millis":
        # Without an RTC time the clock restarts from the save: no time passed while it was off
        check(any("caught up 0 min" in line for line in lines), f"boot printed {lines}")
        same = {k: after[k] for k in PET_FIELDS} == {k: before[k] for k in PET_FIELDS}
        check(same, f"before {before}, after {after}")
        return
    # With the RTC: each minute lived moved the last tick 60 s, and the pet is caught up to now
    check(after["last"] - before["last"] == 60 * lived, f"lived {lived} min: {before} -> {after}")
    check(after["last"] <= after["epoch"] < after["last"] + 60, f"not caught up to now: {after}")
    check(2 <= lived <= 4, f"{HOLD_S} s off should be 2 to 4 minutes, the pet lived {lived}")
    # Asleep from minute 0: energy +2 a minute, fullness -1 per 8, happiness and hygiene hold
    is_state(s, full=75, happy=100, hyg=95, energy=90 + 2 * lived, poops=0, asleep=1,
             sick=0, age=HATCH + lived)


def save_triggers(s):
    """When the pet is written to flash, and that an unchanged pet is never written."""
    boot(s)
    bar_to(s)
    press(s, "a", "Action: Feed", "Saved: change")  # 80 -> 100
    scene_over(s, "Feed")
    bar_to(s)
    press(s, "a", "Action: Feed", never=["Saved"])  # already 100: nothing changed
    scene_over(s, "Feed")
    press(s, "t", "[hook] t", never=["Saved"])      # time passing waits for a screen change
    bar_to(s, "Play", "Clean", "Sleep", "Stats")
    press(s, "a", "Open stats", "Saved: screen")
    press(s, "a", "Close stats", never=["Saved"])
    before = is_state(s, full=85, age=HATCH + 60)
    lines = boot(s, new_pet=False)
    check(any("caught up 0 min" in line for line in lines), f"boot printed {lines}")
    check(not any("Saved" in line for line in lines), f"an unchanged pet was written: {lines}")
    after = state(s)
    check({k: after[k] for k in PET_FIELDS} == {k: before[k] for k in PET_FIELDS},
          f"before {before}, after {after}")


def set_clock(s):
    """Set clock moves the time, not the pet: the pet's last tick moves with the clock."""
    boot(s)
    before = state(s)
    t0 = time.time()
    press(s, "A", "Open settings")
    edit = open_clock(s)
    hour = int(edit.split()[-1].split(":")[0])
    delta = ((hour + 1) % 24 - hour) * 3600  # the hour field wraps 23 -> 0 without changing the day
    for name in ("minute", "year", "month", "day", "hour"):
        press(s, "b", f"Clock: field {name}")
    press(s, "a", "Clock: ")
    press(s, "p", f"Clock: set {delta:+d} s", "Saved: change", "Settings: menu")
    st = is_state(s, mode="settings", page="menu", sel="clock", age=before["age"], last=before["last"] + delta)
    off = st["epoch"] - before["epoch"] - delta
    check(0 <= off <= time.time() - t0 + 1, f"clock moved {off} s more than the edit")
    # Opening and closing the editor without a change writes nothing
    press(s, "a", "Clock: edit ")
    press(s, "p", "Clock: unchanged", never=["Saved"])
    # 23 more hours wrap the hour back: the user's clock ends where it started
    press(s, "a", "Clock: edit ")
    s.send("a" * 23)
    press(s, "p", f"Clock: set {-delta:+d} s", "Saved: change")
    is_state(s, age=before["age"], last=before["last"])
    press(s, "p", "Close settings")
    boot(s, new_pet=False)
    st = state(s)
    if st["clock"] == "rtc":  # the RTC kept the time through the reset
        off = st["epoch"] - before["epoch"] - round(time.time() - t0)
        check(abs(off) <= 2, f"after the reset the clock is {off} s off")


def wake_lines(s, timeout=WAKE_S):
    """The lines of a boot the Stick started by itself (the timer wake), up to `Booted: kitty!`."""
    lines = booted(s, timeout)
    if lines is None:
        raise Fail(f"no boot within {timeout} s")
    return lines


def lines_until(s, text, timeout):
    """The lines received up to the first one containing `text`, that one included."""
    got = []

    def lines():
        yield from list(s.pending)
        yield from s.read_lines(time.time() + timeout)

    for line in lines():
        got.append(line)
        if text in line:
            s.pending.clear()
            return got
    raise Fail(f"never saw {text!r}")


def quiet(s, secs, *never):
    """Listen for `secs` and check none of `never` printed."""
    s.pending.clear()
    s.wait(secs)
    for text in never:
        check(not any(text in line for line in s.pending), f"printed {text!r}: {s.pending}")


def power_idle(s):
    """Section 11 on USB, with the hook's short timers (f): dim at 3 s, off at 6 s, and no deep
    sleep at 10 s. A press that wakes the screen does nothing else, and the next press acts."""
    boot(s)
    press(s, "f", "[hook] f")
    need(s, "Power: dim", 4)
    is_state(s, power="dim", usb=1)
    need(s, "Power: off", 4)
    is_state(s, power="off", usb=1)
    quiet(s, 6, "Power: sleep")  # past the 10 s sleep time: on USB the Stick stays awake
    is_state(s, power="off")
    press(s, "b", "Power: awake", never=["Bar: show"])
    is_state(s, power="awake", bar="hidden")
    press(s, "b", "Bar: show")
    press(s, "p", "Bar: hide (pwr)")
    need(s, "Power: dim", 4)
    press(s, "a", "Power: awake", never=["BtnA: hop"])
    press(s, "a", "BtnA: hop")
    need(s, "Power: off", 8)
    press(s, "A", "Power: awake", never=["Open settings"])  # hold A while dark: no Settings
    need(s, "Power: dim", 4)
    press(s, "p", "Power: awake", never=["BtnPWR: squeak"])
    press(s, "p", "BtnPWR: squeak")
    is_state(s, mode="pet", power="awake")


def power_sleep(s):
    """On battery (the hook's u), idle ends in a save and deep sleep. The timer wake finds a
    healthy pet, catches it up, and sleeps again without lighting the screen. After the sleeps
    the pet has lived exactly the minutes the RTC counted, as after a reset."""
    boot(s)
    press(s, "p", "Pet: released by a press")  # a held egg would live none of the sleeps
    press(s, "t", "[hook] t")  # an hour passes for the pet, and that alone is not saved
    before = is_state(s, full=65, age=HATCH + 60, power="awake", usb=1)
    press(s, "u", "[hook] u")
    is_state(s, usb=0)
    press(s, "f", "[hook] f")
    need(s, "Power: dim", 4)
    need(s, "Power: off", 4)
    need(s, "Saved: sleep", 5)  # the save comes first, then the sleep
    need(s, "Power: sleep, wake on A or in 60 s", 1)
    for _ in range(2):          # two timer wakes, each one back to sleep at once
        lines = wake_lines(s) + lines_until(s, "Power: sleep, wake on A or in 60 s", 1)
        check(any("Wake: timer" in line for line in lines), f"timer wake printed {lines}")
        check(any("Care: none" in line for line in lines), f"healthy pet, but {lines}")
        check(not any(t in line for line in lines for t in ("Power: awake", "Power: dim")),
              f"the screen came on: {lines}")
    lines = boot(s, new_pet=False)
    check(any("Wake: reset" in line for line in lines), f"reset printed {lines}")
    after = state(s)
    lived = after["age"] - before["age"]
    s.note("--", f"lived {lived} min through deep sleep, clock={after['clock']}")
    if after["clock"] == "rtc":
        check(after["last"] - before["last"] == 60 * lived, f"lived {lived} min: {before} -> {after}")
        check(after["last"] <= after["epoch"] < after["last"] + 60, f"not caught up to now: {after}")
        check(2 <= lived <= 3, f"two 60 s sleeps should be 2 or 3 minutes, the pet lived {lived}")
    s.wait(4)  # the reset ended the hook's f and u: still awake 4 s after the boot, and on USB
    is_state(s, power="awake", usb=1)


def power_care(s):
    """The timer wake that finds a pet in need beeps and stays awake with the screen on."""
    boot(s)
    tick_hours(s, 4)
    is_state(s, full=20, age=HATCH + 240)  # under 25: hungry enough to need care
    press(s, "u", "[hook] u")
    press(s, "f", "[hook] f")
    need(s, "Power: sleep", 12)
    lines = wake_lines(s)
    check(any("Wake: timer" in line for line in lines), f"timer wake printed {lines}")
    check(any("Care: needed" in line for line in lines), f"hungry pet, but {lines}")
    is_state(s, power="awake", full=20)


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
    for name in MENU[2:] + MENU[:1]:
        s.send("b")
        if state(s)["sel"] != name:
            raise Fail(f"B did not move to {name}")
    to_entry(s, "network")
    press(s, "a", "Settings: page network")
    for name in ("wifi", "newpass", "wifi"):
        is_state(s, mode="settings", page="network", sel=name)
        press(s, "b")
    press(s, "p", "Settings: menu", never=["Close settings"])
    is_state(s, mode="settings", page="menu", sel="network")
    to_entry(s, "controls")
    press(s, "a", "Settings: page controls")
    for n in (2, 3, 4, 1):
        press(s, "b", f"Controls: card {n}")
    press(s, "A", "Settings: menu", never=["Close settings"])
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
    boot(s, new_pet=False)
    st = state(s)
    if (st["bright"], st["vol"]) != (start["bright"], start["vol"]):
        raise Fail(f"restore failed: now {st}, started {start}")


def egg(s):
    """Section 8: a new pet is an Egg. It takes no care, its stats hold, and on its fifth minute
    it hatches into a Baby with the new pet's stats, which is saved at once."""
    boot(s, new_pet=False)
    press(s, "n", "Pet: new", "Saved: change")
    is_state(s, stage="Egg", form="Egg", full=80, happy=80, hyg=100, energy=100, age=0)
    bar_to(s)
    press(s, "a", "Action: Feed (refused)", "Bar: hide (action)")
    for minute in range(1, HATCH):
        press(s, "m", "[hook] m", never=["Stage:"])
        is_state(s, stage="Egg", form="Egg", full=80, happy=80, age=minute)
    press(s, "m", "Stage: Egg -> Baby, form Baby", "Saved: stage")
    is_state(s, stage="Baby", form="Baby", full=80, happy=80, hyg=100, energy=100, age=HATCH)
    boot(s, new_pet=False)
    is_state(s, stage="Baby", form="Baby", age=HATCH)


def held_egg(s):
    """Section 10: a new egg is held in its box. Kept in reset over 2 minutes, as in a box, it
    lives none of them, and its last tick keeps up with the clock. A phone action releases it as a
    press would, and from then it lives the time the Stick is off."""
    boot(s, new_pet=False)
    press(s, "n", "Pet: new, held")
    before = is_state(s, stage="Egg", age=0, held=1)
    lines = boot(s, new_pet=False, hold=HOLD_S)
    check(any("Pet: loaded, held, caught up 0 min" in line for line in lines), f"boot printed {lines}")
    after = is_state(s, stage="Egg", age=0, held=1)
    rtc = after["clock"] != "millis"  # without the RTC no time passes while the Stick is off
    if rtc:
        check(after["last"] - before["last"] >= 120, f"the last tick stayed behind: {before} -> {after}")
        check(after["last"] <= after["epoch"] < after["last"] + 60, f"not kept up to now: {after}")
    press(s, "w", "Web: 202 feed", "Pet: released by the phone", "Action: Feed (refused)")
    is_state(s, stage="Egg", age=0, held=0)
    lines = boot(s, new_pet=False, hold=HOLD_S)
    st = is_state(s, held=0)
    if rtc:
        check(any("Pet: loaded, caught up" in line for line in lines), f"boot printed {lines}")
        check(2 <= st["age"] <= 4 and st["stage"] == "Egg", f"{HOLD_S} s off: 2 to 4 minutes, got {st}")


def unreadable_save(s):
    """Section 10: a save this firmware can't read is kept in petold before the boot writes a new
    egg over it. A petold it can read comes back, caught up and not held, and petold goes. The hook's
    X rewrites the pet's save as version 3, as a newer firmware's, and O rewrites petold as version
    2 again, as if this firmware were that newer one."""
    boot(s)
    press(s, "b", "Pet: released by a press")
    press(s, "t", "[hook] t")  # an hour older than any egg, and saved by X
    pet = is_state(s, stage="Baby", age=HATCH + 60, held=0)
    press(s, "X", "Test: pet saved as v3")
    lines = boot(s, new_pet=False)
    for text in ("Pet: save unreadable (33 B, v3), kept as petold", "Pet: new, held"):
        check(any(text in line for line in lines), f"boot never printed {text!r}: {lines}")
    is_state(s, stage="Egg", age=0, held=1)
    lines = boot(s, new_pet=False)  # petold waits for a firmware that reads it
    check(any("Pet: loaded, held" in line for line in lines) and not any("petold" in line for line in lines),
          f"boot printed {lines}")
    press(s, "O", "Test: petold saved as v2")
    lines = boot(s, new_pet=False)
    check(any("Pet: restored from petold" in line for line in lines), f"boot printed {lines}")
    after = is_state(s, stage="Baby", held=0)
    same = {k: after[k] for k in PET_FIELDS if k not in ("age", "last")}
    check(same == {k: pet[k] for k in PET_FIELDS if k not in ("age", "last")} and 0 <= after["age"] - pet["age"] <= 2,
          f"not the same pet: {pet} -> {after}")
    lines = boot(s, new_pet=False)
    check(any("Pet: loaded, caught up" in line for line in lines) and not any("petold" in line for line in lines),
          f"petold came back: {lines}")


def do(s, name):
    """Show the bar, press B until it lands on `name`, and do that action."""
    press(s, "b", "Bar: show")
    on = state(s)["bar"]
    for _ in range(7):
        if on == name:
            return act(s, name)
        lines = press(s, "b", "Bar: ")
        on = next(line.split("Bar: ", 1)[1] for line in lines if "Bar: " in line)
    raise Fail(f"the bar never showed {name}")


def no_stall(s, jingle):
    """A jingle has just started. It is still playing at the next [state], and by the one after
    it has ended. Through both, the bob kept its 500 ms and no loop stalled."""
    first = state(s)
    s.wait(1.0)
    last = state(s)
    s.note("--", f"{jingle}: sound={first['sound']}->{last['sound']} bob_ms={first['bob_ms']},"
                 f"{last['bob_ms']} loop_ms={first['loop_ms']},{last['loop_ms']}")
    check(first["sound"] == 1 and last["sound"] == 0, f"the {jingle} jingle: {first}, then {last}")
    for st in (first, last):
        check(BOB_MS[0] <= st["bob_ms"] < BOB_MS[1], f"the bob slowed during the {jingle}: {st}")
        check(st["loop_ms"] < LOOP_MS, f"a loop stalled during the {jingle}: {st}")


CARE = ("Medicine", "Clean", "Play", "Feed", "Feed", "Feed", "Feed", "Sleep")  # one visit


def grow_and_neglect(s):
    """Section 8 on the Stick, with the hook's hour warps. One visit halfway through the first
    day brings the sick Baby back, and at 1 day it grows into a Child. The evolve jingle plays
    without stalling the loop. Left alone for a whole day after that, the Child never dies: it
    is still a Child, starving, dirty, and sick."""
    boot(s)
    tick_hours(s, DAY // 2)
    is_state(s, stage="Baby", sick=1, full=0)  # alone since it hatched: starving, dirty, sick
    for name in CARE:
        do(s, name)
    is_state(s, stage="Baby", sick=0, poops=0, asleep=1)
    tick_hours(s, DAY // 2 - 1)
    is_state(s, stage="Baby")
    press(s, "t", "Stage: Baby -> Child, form Child", "Saved: stage")
    no_stall(s, "evolve")
    is_state(s, stage="Child", form="Child")
    for _ in range(DAY):
        press(s, "t", "[hook] t", never=["Stage:"])
    is_state(s, stage="Child", form="Child", sick=1, full=0, happy=0, hyg=0, energy=0, poops=4)


def neglect_recovers(s):
    """Invariant 3 on the Stick: one visit of care brings any pet back to health. Runs right after
    grow-and-neglect, on its sick and starving Child. An hour later it is still well, and it made
    no new care mistake, so the visit ended the neglect."""
    is_state(s, stage="Child", sick=1)
    for name in CARE:
        do(s, name)
    well = is_state(s, stage="Child", sick=0, poops=0, asleep=1)
    press(s, "t", "[hook] t", never=["Stage:"])
    is_state(s, stage="Child", sick=0, mistakes=well["mistakes"])


MENU = ("bright", "volume", "network", "clock", "pet", "controls", "about")  # Settings' menu, in order (settings_menu.h)


def to_entry(s, name):
    """In Settings, press B until the cursor is on `name`, on the page that shows now."""
    for _ in range(len(MENU) + 1):
        if state(s)["sel"] == name:
            return
        press(s, "b")
    raise Fail(f"B never reached {name}")


def open_clock(s):
    """From Settings' menu, open Set clock. Returns its `Clock: edit` line."""
    to_entry(s, "clock")
    lines = press(s, "a", "Settings: page clock", "Clock: edit ")
    return next(line for line in lines if "Clock: edit " in line)


def close_from_page(s):
    """From a Settings page: PWR to the menu, then PWR to the pet."""
    press(s, "p", "Settings: menu", never=["Close settings"])
    press(s, "p", "Close settings")


def open_wifi_item(s):
    press(s, "A", "Open settings")
    to_entry(s, "network")
    press(s, "a", "Settings: page network")
    return is_state(s, mode="settings", page="network", sel="wifi")


def wake(s):
    if state(s)["power"] != "awake":
        press(s, "b", "Power: awake")


def to_mode(s, want):
    lines = []
    for _ in range(len(MODES)):
        st = state(s)
        check(st["sel"] == "wifi", f"A acts on the Net item only: {st}")
        mode = st["wifi"]
        if mode == want:
            return lines
        lines += press(s, "a", MODE_LINE[MODES[(MODES.index(mode) + 1) % len(MODES)]])
    raise Fail(f"Net never reached {want}: {lines}")


def set_wifi(s, mode):
    open_wifi_item(s)
    lines = to_mode(s, mode)
    close_from_page(s)
    is_state(s, mode="pet", wifi=mode)
    return lines


def access_point(lines):
    """The access point's name and password from a `Wi-Fi: local` line. The test build prints the
    password, which drive.py masks in the transcript."""
    for line in lines:
        m = LOCAL_ON.search(line)
        if m:
            check(m[2] and PASSWORD.fullmatch(m[2]), "the password isn't 10 chars of a-z and 2-9 without l, o")
            return m[1], m[2]
    raise Fail(f"no 'Wi-Fi: local Tamagotchi-XXXX {AP_IP} pass ...' line in {lines}")


def wifi_toggle(s):
    boot(s, new_pet=False)
    is_state(s, wifi="off", ip="none", sta=0)
    open_wifi_item(s)
    name, password = access_point(press(s, "a", "Wi-Fi: local"))
    on = is_state(s, wifi="local", ip=AP_IP)
    check(on["heap"] > HEAP_FLOOR and on["heap_min"] > HEAP_FLOOR, f"heap under 60 KB with Wi-Fi on: {on}")
    calm = state(s)
    s.note("--", f"starting the access point held one loop {on['loop_ms']} ms, the loops after it"
                 f" {calm['loop_ms']} ms")
    check(calm["loop_ms"] < LOOP_MS, f"a loop stalled with Wi-Fi on: {calm}")
    to_mode(s, "off")
    off = is_state(s, wifi="off", ip="none", sta=0)
    heaps = []
    for _ in range(3):
        check(access_point(to_mode(s, "local")) == (name, password), "a new name or password")
        to_mode(s, "off")
        heaps.append(state(s)["heap"])
    s.note("--", f"heap in Settings: Wi-Fi on {on['heap']} (min {on['heap_min']}), off {off['heap']},"
                 f" after 3 more on/off {heaps}")
    check(all(abs(h - off["heap"]) <= 1024 for h in heaps), f"on and off lose heap: {off['heap']} -> {heaps}")
    to_mode(s, "local")
    close_from_page(s)
    lines = boot(s, new_pet=False)
    check(access_point(lines) == (name, password), f"Wi-Fi didn't come back on at boot: {lines}")
    st = is_state(s, mode="pet", wifi="local", ip=AP_IP)
    s.note("--", f"heap on the pet screen, Wi-Fi on from boot: {st['heap']} (min {st['heap_min']})")
    check(st["heap_min"] > HEAP_FLOOR, f"heap under 60 KB with Wi-Fi on: {st}")
    set_wifi(s, "off")
    lines = boot(s, new_pet=False)
    check(not any("Wi-Fi:" in line for line in lines), f"Wi-Fi came on at boot: {lines}")
    is_state(s, wifi="off", ip="none")


def wifi_sleep(s):
    """With Wi-Fi on and no phone joined, idle on battery (the hook's u) still ends in deep sleep.
    The radio stops first. The setting stays on, so the next boot starts the access point again.
    That a joined phone keeps the Stick awake needs a phone: web_check.py checks it."""
    boot(s, new_pet=False)
    set_wifi(s, "local")
    press(s, "u", "[hook] u")
    press(s, "f", "[hook] f")
    need(s, "Power: dim", 4)
    need(s, "Power: off", 4)
    need(s, "Wi-Fi: off", 6)
    need(s, "Power: sleep, wake on A or in 60 s", 1)
    access_point(boot(s, new_pet=False))
    is_state(s, wifi="local", ip=AP_IP, usb=1)
    set_wifi(s, "off")


def web_action(s):
    """Section 12: a web action is a button press. With Wi-Fi on, the hook's w posts
    {"action":"feed"} through the same code as POST /api/action. main applies it in that loop
    through petAct(): its jingle, its scene, and a save. With the radio on, the bob keeps its
    500 ms before the action and comes back after the scene, which pauses it, and no loop stalls.
    An Egg and a sleeping pet refuse the action."""
    boot(s)
    set_wifi(s, "local")
    tick_hours(s, 1)
    state(s)  # the gaps below count from here
    s.wait(2)
    calm = is_state(s, mode="pet", wifi="local", full=65, age=HATCH + 60)
    s.wait(0.6)
    s.pending.clear()
    s.note(">>", "w?")
    s.ser.write(b"w?")  # one char a loop: the [state] comes the loop after the action
    lines = lines_until(s, "[state]", 3)
    for text in ("Web: 202 feed", "Action: Feed", "Saved: change"):
        check(any(text in line for line in lines), f"w never printed {text!r}: {lines}")
    first = parse_state(lines[-1])
    check((first["full"], first["sound"], first["age"], first["scene"]) == (90, 1, HATCH + 60, "feed"),
          f"after w: {first}")
    s.wait(SCENE_S["Feed"] + 0.8)  # the scene ends, and the bob is due 500 ms later
    last = state(s)
    check(last["scene"] == "none", f"the scene never ended: {last}")
    s.note("--", f"Wi-Fi on: bob_ms={calm['bob_ms']} loop_ms={calm['loop_ms']}, then the web feed's"
                 f" jingle sound={first['sound']}->{last['sound']} bob_ms={first['bob_ms']},"
                 f"{last['bob_ms']} loop_ms={first['loop_ms']},{last['loop_ms']}")
    check(last["sound"] == 0, f"the jingle never ended: {last}")
    for st in (calm, first, last):
        check(BOB_MS[0] <= st["bob_ms"] < BOB_MS[1], f"the bob slowed with Wi-Fi on: {st}")
        check(st["loop_ms"] < LOOP_MS, f"a loop stalled with Wi-Fi on: {st}")
    bar_to(s, "Play", "Clean", "Sleep")
    act(s, "Sleep")
    refuse(s, "w", "Feed", "Web: 202 feed", never=["Saved"])
    is_state(s, asleep=1, full=90)
    press(s, "n", "Pet: new", "Stage: Baby -> Egg")
    press(s, "w", "Web: 202 feed", "Action: Feed (refused)", never=["Saved"])
    is_state(s, stage="Egg", full=80, age=0)
    set_wifi(s, "off")


def save_setup(s):
    """The hook's h posts the test home Wi-Fi, which waits for A (section 15). The hook's y is A."""
    press(s, "h", "Setup: 202 waiting for A")
    press(s, "y", f"Setup: saved {TEST_SSID}, tz UTC0")


def setup_confirm(s):
    """Section 15: a posted setup waits for A, with its question over the screen. A second post
    gets 409. The hook's n and the B button throw it away, and n starts no new pet there. A saves
    it, and after the answer the buttons are the pet's again."""
    boot(s)
    press(s, "h", "Setup: 202 waiting for A")
    shot, _ = take_shot(s, "setup-question")
    border, fill = shot.pixels[56 * shot.w + shot.w // 2], shot.pixels[100 * shot.w + 8]
    check((border, fill) == (ACCENT, PROMPT_BG), f"no question box: border {border:#06x}, fill {fill:#06x}")
    press(s, "h", "Setup: 409 waiting")
    press(s, "n", "Setup: not saved, B", never=["Pet: new", "Setup: saved"])
    is_state(s, mode="pet", stage="Baby", age=HATCH)
    press(s, "h", "Setup: 202 waiting for A")
    press(s, "b", "Setup: not saved, B", never=["Bar: show", "Setup: saved"])
    # The firmware takes one char a loop, so this a lands in the loop right after the POST, before
    # the question has drawn. Nobody saw it, so it answers nothing.
    send_raw(s, "ha")
    s.wait(0.3)
    lines = list(s.pending)
    s.pending.clear()
    check(any("Setup: 202 waiting for A" in l for l in lines), f"h never posted: {lines}")
    check(any("[hook] a" in l for l in lines), f"a never arrived: {lines}")
    check(not any("Setup: saved" in l or "Setup: not saved" in l for l in lines),
          f"an a before the question drew answered it: {lines}")
    press(s, "A", never=["Open settings", "Setup:"])  # a hold of A is no answer
    press(s, "a", f"Setup: saved {TEST_SSID}", never=["BtnA: hop"])
    press(s, "a", "BtnA: hop", never=["Setup:"])
    return ("the question shows over the pet; 409 while it waits; n and B throw it away; an a in the loop"
            " after the POST and a hold of A do nothing; A saves")


def new_password(s):
    """Settings' New pass: in Local, A asks, and only B to Yes, then A makes a new access point
    password, and the access point starts again with it. The question starts on No, and A on No,
    hold A and PWR change nothing. Off has nothing to make."""
    boot(s, new_pet=False)
    open_wifi_item(s)
    _, old = access_point(to_mode(s, "local"))
    press(s, "b")
    is_state(s, mode="settings", page="network", sel="newpass")
    press(s, "a", "Settings: newpass asks", never=["Wi-Fi:"])
    press(s, "A", "Settings: newpass, no", never=["Wi-Fi:", "Close settings", "Settings: menu"])
    press(s, "a", "Settings: newpass asks")
    press(s, "a", "Settings: newpass, no", never=["Wi-Fi:"])
    press(s, "a", "Settings: newpass asks")
    press(s, "b", "Settings: newpass on yes")
    press(s, "p", "Settings: newpass, no", never=["Wi-Fi:", "Settings: menu"])
    press(s, "a", "Settings: newpass asks")
    press(s, "b", "Settings: newpass on yes")
    press(s, "A", "Settings: newpass, no", never=["Wi-Fi:", "Close settings"])
    is_state(s, mode="settings", page="network", sel="newpass", wifi="local")
    press(s, "a", "Settings: newpass asks")
    press(s, "b", "Settings: newpass on yes")
    _, new = access_point(press(s, "a", "Settings: newpass, yes", "Wi-Fi: new password", "Wi-Fi: local"))
    check(new != old, "the new password is the old one")
    press(s, "a", never=["Close settings", "Settings: menu"])
    is_state(s, mode="settings", page="network", sel="newpass", wifi="local")
    close_from_page(s)
    set_wifi(s, "off")
    open_wifi_item(s)
    press(s, "b")
    is_state(s, sel="newpass", wifi="off")
    press(s, "a", "Settings: newpass needs local")
    press(s, "A", never=["Wi-Fi:", "Close settings", "Settings: menu"])
    is_state(s, mode="settings", page="network", sel="newpass")
    close_from_page(s)
    return ("Local: the question starts on No; A on No, hold A and PWR (on Yes too) make nothing; B then A"
            " makes a different password and restarts the access point; Off: only a notice")


def new_egg(s):
    """Settings' New egg: the question starts on No, and A on No, hold A and PWR (on Yes too) keep
    the pet. B then A starts a new egg through main's path: held, saved at once, and the pet screen
    shows it. A reset brings back the held egg."""
    boot(s)
    press(s, "b", "Pet: released by a press")
    press(s, "t", "[hook] t")
    baby = is_state(s, stage="Baby", age=HATCH + 60, held=0)
    press(s, "A", "Open settings")
    to_entry(s, "pet")
    press(s, "a", "Settings: page pet")
    is_state(s, mode="settings", page="pet", sel="newegg")
    for keys in ("a", "A", "bp", "bA"):
        press(s, "a", "Settings: newegg asks")
        for c in keys[:-1]:
            press(s, c, "Settings: newegg on yes")
        press(s, keys[-1], "Settings: newegg, no", never=["Pet: new", "Close settings", "Settings: menu"])
    is_state(s, mode="settings", page="pet", stage="Baby", age=baby["age"], held=0)
    press(s, "a", "Settings: newegg asks")
    press(s, "b", "Settings: newegg on yes")
    press(s, "a", "Settings: newegg, yes", "Pet: new, held", "Saved: change", "Close settings")
    is_state(s, mode="pet", stage="Egg", age=0, held=1)
    lines = boot(s, new_pet=False)
    check(any("Pet: loaded, held" in line for line in lines), f"boot printed {lines}")
    is_state(s, stage="Egg", age=0, held=1)
    return "A on No, hold A, PWR on Yes and hold A on Yes keep the pet; B then A makes a held egg, saved"


def online_fails(s, ssid):
    to_mode(s, "local")  # the first radio start since boot keeps about 20 KB for good (Notes from 8)
    to_mode(s, "off")
    off = state(s)
    to_mode(s, "local")
    lines = press(s, "a", MODE_LINE["online"])  # to_mode's own [state] would swallow this loop's gap
    started = time.time()
    check(any(f"Wi-Fi: online, joining {ssid}" in line for line in lines), f"Online didn't join {ssid}: {lines}")
    switch = is_state(s, wifi="online", ip="none", sta=0)
    check(switch["loop_ms"] <= JOIN_STALL_MS, f"starting Online held a loop {switch['loop_ms']} ms")
    tries = []
    for n, retry in ((1, RETRY_FIRST_S), (2, 2 * RETRY_FIRST_S)):
        if n > 1:
            need(s, f"Wi-Fi: joining {ssid}, try {n}", RETRY_FIRST_S + 3)
        failed = lines_until(s, f"Wi-Fi: can't join {ssid}: ", JOIN_FAIL_S)[-1]
        check(failed.endswith(f", retry in {retry} s"), f"try {n}: {failed}")
        tries.append(f"try {n} failed at {time.time() - started:.1f} s ({failed.split(': ', 2)[2]})")
        st = state(s)
        check(st["loop_ms"] <= JOIN_STALL_MS, f"try {n} held a loop {st['loop_ms']} ms")
        check(st["heap_min"] > HEAP_FLOOR, f"heap_min {st['heap_min']} during Online")
    wake(s)
    to_mode(s, "off")
    back = is_state(s, wifi="off", ip="none")
    check(abs(back["heap"] - off["heap"]) <= 1024, f"Online kept heap: off {off['heap']}, after {back['heap']}")
    access_point(to_mode(s, "local"))
    is_state(s, wifi="local", ip=AP_IP)
    to_mode(s, "off")
    summary = (f"start held one loop {switch['loop_ms']} ms; " + "; ".join(tries) +
               f"; loop_ms {st['loop_ms']}, heap_min {st['heap_min']}; heap off {off['heap']}, after Online"
               f" {back['heap']}; Local works after")
    s.note("--", summary)
    return summary


def wifi_modes(s):
    boot(s, new_pet=False)
    is_state(s, wifi="off", ip="none")
    save_setup(s)
    open_wifi_item(s)
    summary = online_fails(s, TEST_SSID)
    to_mode(s, "online")
    close_from_page(s)
    lines = boot(s, new_pet=False)
    check(any(f"Wi-Fi: online, joining {TEST_SSID}" in line for line in lines), f"Online didn't start at boot: {lines}")
    is_state(s, wifi="online", ip="none")
    press(s, "u", "[hook] u")
    press(s, "f", "[hook] f")
    need(s, "Power: off", 8)
    need(s, "Wi-Fi: off", 6)
    need(s, "Power: sleep, wake on A or in 60 s", 1)
    lines = boot(s, new_pet=False)
    check(any(f"Wi-Fi: online, joining {TEST_SSID}" in line for line in lines), f"Online didn't come back: {lines}")
    set_wifi(s, "off")
    return summary


def mqtt_action(s):
    """Section 14: an action from the broker is a button press too. The hook's q hands
    {"action":"feed"} to the MQTT message handler, as a message on tama/<id>/action would arrive,
    and the same loop applies it. Online with no network keeps the link off, and Local still
    takes web actions after it."""
    boot(s)
    save_setup(s)
    tick_hours(s, 1)
    is_state(s, full=65, age=HATCH + 60, mqtt="off")
    press(s, "q", "MQTT: 202 feed", "Action: Feed", "Saved: change")
    is_state(s, full=90, age=HATCH + 60)
    set_wifi(s, "online")
    st = is_state(s, wifi="online", ip="none", mqtt="off")
    lines_until(s, f"Wi-Fi: can't join {TEST_SSID}: ", JOIN_FAIL_S)
    st = is_state(s, wifi="online", ip="none", mqtt="off")
    check(st["heap_min"] > HEAP_FLOOR, f"heap_min {st['heap_min']} in Online")
    set_wifi(s, "local")
    press(s, "w", "Web: 202 feed", "Action: Feed")
    set_wifi(s, "off")
    return f"q fed the pet 65 -> 90; Online with no network: mqtt=off, heap_min {st['heap_min']}"


def checkin_offline(s):
    """A timer wake in Online, with a broker saved but no network, sleeps again soon: the failed
    join ends the check-in, and CHECK_IN_MAX_MS caps it. Bar: Wake: timer to Power: sleep 8 s."""
    boot(s, new_pet=False)
    save_setup(s)
    set_wifi(s, "online")
    press(s, "u", "[hook] u")
    press(s, "f", "[hook] f")
    need(s, "Power: sleep, wake on A or in 60 s", 14)
    awake = []
    for _ in range(2):
        lines_until(s, "Wake: timer", WAKE_S)
        woke = time.time()
        lines = lines_until(s, "Power: sleep, wake on A or in 60 s", 12)
        awake.append(time.time() - woke)
        ended = next((l for l in lines if "Check-in: ended at " in l), None)
        check(ended, f"no Check-in line: {lines}")
        check(any(f"Wi-Fi: online, joining {TEST_SSID}" in l for l in lines), f"Online didn't start: {lines}")
        check(awake[-1] <= 8, f"awake {awake[-1]:.1f} s from Wake: timer to Power: sleep")
        s.note("--", f"timer wake awake {awake[-1]:.1f} s; {ended}")
    boot(s, new_pet=False)
    set_wifi(s, "off")
    return f"two timer wakes, awake {', '.join(f'{a:.1f}' for a in awake)} s each (bar 8 s); {ended.split('Check-in: ')[1]}"


def bump_hour(s):
    """From Settings' menu: the clock an hour on, then back on the Network page's Net."""
    edit = open_clock(s)
    hour = int(edit.split()[-1].split(":")[0])
    delta = ((hour + 1) % 24 - hour) * 3600
    press(s, "a", "Clock: ")
    press(s, "p", f"Clock: set {delta:+d} s")
    to_entry(s, "network")
    press(s, "a", "Settings: page network")
    return delta


def unbump_hour(s, delta):
    is_state(s, mode="settings", page="network", sel="wifi")
    press(s, "p", "Settings: menu")
    open_clock(s)
    s.send("a" * 23)
    press(s, "p", f"Clock: set {-delta:+d} s")
    to_entry(s, "network")
    press(s, "a", "Settings: page network")


def ntp(s):
    boot(s)
    open_wifi_item(s)
    lines = to_mode(s, "online")
    home = next((JOINING.search(line)[1] for line in lines if JOINING.search(line)), None)
    if home and home != TEST_SSID:
        return ntp_live(s, home)
    if not home:
        to_mode(s, "off")
        save_setup(s)
        to_mode(s, "online")
    before = state(s)
    lines_until(s, f"Wi-Fi: can't join {TEST_SSID}: ", JOIN_FAIL_S)
    after = state(s)
    check(not any("Clock: ntp" in line for line in s.pending), f"the clock was set: {s.pending}")
    check(after["clock"] != "ntp", f"clock={after['clock']} with no network")
    lived = after["age"] - before["age"]
    check(after["last"] - before["last"] == 60 * lived, f"the last tick moved: {before} -> {after}")
    to_mode(s, "off")
    close_from_page(s)
    return "offline only: no home Wi-Fi of the user's is saved, so the live NTP check did not run"


def ntp_live(s, home):
    to_mode(s, "off")
    press(s, "p", "Settings: menu")
    delta = bump_hour(s)
    before = state(s)
    to_mode(s, "online")
    try:
        joined = lines_until(s, f"Wi-Fi: joined {home} as ", JOIN_FAIL_S)[-1]
        after_join = lines_until(s, "Clock: ntp ", NTP_S)
        stepped = after_join[-1]
    except Fail:
        wake(s)
        to_mode(s, "off")
        unbump_hour(s, delta)
        raise
    after = state(s)
    mac_local_epoch = calendar.timegm(time.localtime())
    step = int(stepped.rsplit("step ", 1)[1].split()[0])
    s.note("--", f"{joined}; {stepped}; Mac {mac_local_epoch}, Stick {after['epoch']}")
    check(after["clock"] == "ntp", f"clock={after['clock']}")
    check(abs(after["epoch"] - mac_local_epoch) <= 2, f"the Stick is {after['epoch'] - mac_local_epoch} s off this Mac")
    check(after["age"] - before["age"] <= 1, f"the pet lived the step: {before} -> {after}")
    check(after["last"] <= after["epoch"] < after["last"] + 60, f"not caught up to now: {after}")
    check(after["heap_min"] > HEAP_FLOOR, f"heap_min {after['heap_min']} joined")
    # With a broker saved, 10b connects to it in the loop after the join, and that one loop waits
    # for up to three 3 s caps. online_fails() bars the join's own loops at JOIN_STALL_MS.
    connect = next((l for l in after_join + s.pending if "MQTT: up as" in l or "MQTT: can't connect" in l), "")
    bar = CONNECT_STALL_MS if after["mqtt"] != "off" else JOIN_STALL_MS
    s.note("--", f"mqtt={after['mqtt']} loop_ms={after['loop_ms']} bar {bar} ms; {connect}")
    check(after["loop_ms"] <= bar, f"joining held a loop {after['loop_ms']} ms (bar {bar}, mqtt={after['mqtt']})")
    to_mode(s, "off")
    close_from_page(s)
    return (f"{joined.split('Wi-Fi: ', 1)[1]}; NTP step {step:+d} s after Set clock {delta:+d} s; Stick"
            f" {after['epoch'] - mac_local_epoch:+d} s from this Mac; heap_min {after['heap_min']}")


def esptool(port, *args):
    r = subprocess.run([ESPTOOL, "--port", port, "--after", "no-reset", *args],
                       capture_output=True, text=True)
    if r.returncode:
        raise Fail(f"esptool {args[0]} failed: {(r.stdout + r.stderr)[-400:]}")
    return r.stdout


def sha1(path):
    with open(path, "rb") as f:
        return hashlib.sha1(f.read()).hexdigest()


def restore_pet(port, log, backup, start_lines, start):
    """Write the NVS copy back, check it, then delete the copy and its read-back. Once a home Wi-Fi
    or a broker is saved, both files hold their passwords in plain text, and after a verified
    restore the Stick holds the same bytes. A failed restore keeps both, for the write-flash by hand
    in SKILL.md."""
    verdict = verified_restore(port, log, backup, start_lines, start)
    readback = backup.replace("-nvs.bin", "-nvs-readback.bin")
    for path in (backup, readback):
        os.remove(path)
    log.write(f"nvs copies deleted after the verified restore: {backup}, {readback}\n")
    return verdict + "; copies deleted"


def verified_restore(port, log, backup, start_lines, start):
    out = esptool(port, "write-flash", NVS[0], backup)
    check("Hash of data verified" in out, f"esptool did not verify the write: {out[-300:]}")
    readback = backup.replace("-nvs.bin", "-nvs-readback.bin")
    esptool(port, "read-flash", *NVS, readback)
    copy, flash = sha1(backup), sha1(readback)
    log.write(f"nvs sha1: copy {copy}, read back {flash}\n")
    check(copy == flash, f"NVS read back as sha1 {flash}, the copy is {copy}")
    s = Session(port, log)
    try:
        lines = first_boot(s)
        end = state(s)
    finally:
        s.ser.close()
    check((end["bright"], end["vol"], end.get("wifi")) == (start["bright"], start["vol"], start.get("wifi")),
          f"settings came back as {end}, started {start}")
    same = f"NVS read back with the copy's sha1 {copy[:12]}"
    if any("Pet: new" in line for line in start_lines):
        check(any("Pet: new" in line for line in lines), f"there was no pet, but {lines}")
        return f"the Stick had no pet save; {same}"
    # The same pet, later: every minute it lived since the start moved its last tick 60 s
    lived = end["age"] - start["age"]
    check(any("Pet: loaded" in line for line in lines), f"boot printed {lines}")
    check(end["stage"] == start["stage"] and end["last"] - start["last"] == 60 * lived,
          f"not the user's pet: started {start}, now {end}")
    return f"the user's pet, {lived} min older; {same}"


def git_version():
    def git(*args):
        return subprocess.run(["git", *args], capture_output=True, text=True).stdout.strip()
    return git("rev-parse", "--short", "HEAD") + ("-dirty" if git("status", "--porcelain") else "")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--only", help="comma-separated recipe names, such as wifi-toggle,web-action")
    args = ap.parse_args()
    only = set(args.only.split(",")) if args.only else None
    port = args.port or find_port()
    if not port:
        print("no Stick found", file=sys.stderr)
        return 2
    if shutil.which("caffeinate"):  # a sleeping Mac would stretch waits and the reset hold
        # -i alone let the Mac fall back asleep from a dark wake; -s holds it awake on AC power
        subprocess.Popen(["caffeinate", "-i", "-s", "-w", str(os.getpid())])
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    path = time.strftime(".claude/verify-evidence/regress-%Y%m%d-%H%M%S.log")
    backup = path.replace(".log", "-nvs.bin")
    with open(path, "a") as log:
        log.write(f"git {git_version()}\n")
        esptool(port, "read-flash", *NVS, backup)  # before any boot can change the pet
        s = Session(port, log)
        s.note("--", f"nvs backup {backup}")
        start_lines = first_boot(s)
        start = state(s)
        s.note("--", f"start {start}")
        if start["wifi"] != "off":
            set_wifi(s, "off")
        results = []
        recipes = (("pet-actions", lambda: pet_actions(s)),
                   ("shot-pet", lambda: shot_pet(s)),
                   ("scene-feed", lambda: scene_feed(s)),
                   ("scene-play", lambda: scene_play(s)),
                   ("scene-clean", lambda: scene_clean(s)),
                   ("scene-sleep", lambda: scene_sleep(s)),
                   ("scene-medicine", lambda: scene_medicine(s)),
                   ("scene-refused", lambda: scene_refused(s)),
                   ("scene-queue", lambda: scene_queue(s)),
                   ("action-bar", lambda: action_bar(s)),
                   ("action-bar-timeout", lambda: action_bar_timeout(s)),
                   ("pet-stats", lambda: pet_stats(s)),
                   ("pet-sick", lambda: pet_sick(s)),
                   ("stats-screen", lambda: stats_screen(s)),
                   ("save-catchup", lambda: save_catchup(s)),
                   ("save-triggers", lambda: save_triggers(s)),
                   ("set-clock", lambda: set_clock(s)),
                   ("power-idle", lambda: power_idle(s)),
                   ("power-sleep", lambda: power_sleep(s)),
                   ("power-care", lambda: power_care(s)),
                   ("egg", lambda: egg(s)),
                   ("held-egg", lambda: held_egg(s)),
                   ("unreadable-save", lambda: unreadable_save(s)),
                   ("grow-and-neglect", lambda: grow_and_neglect(s)),
                   ("neglect-recovers", lambda: neglect_recovers(s)),
                   ("wifi-toggle", lambda: wifi_toggle(s)),
                   ("wifi-sleep", lambda: wifi_sleep(s)),
                   ("web-action", lambda: web_action(s)),
                   ("ntp", lambda: ntp(s)),
                   ("wifi-modes", lambda: wifi_modes(s)),
                   ("mqtt-action", lambda: mqtt_action(s)),
                   ("checkin-offline", lambda: checkin_offline(s)),
                   ("setup-confirm", lambda: setup_confirm(s)),
                   ("new-password", lambda: new_password(s)),
                   ("new-egg", lambda: new_egg(s)),
                   ("settings", lambda: settings_cycle(s, start)),
                   ("settings-persistence", lambda: persistence(s, start)),
                   ("settings-hold-a-closes", lambda: hold_a_closes(s)))
        names = [name for name, _ in recipes]
        assert all(names.index("ntp") < names.index(n)
                   for n in ("wifi-modes", "mqtt-action", "checkin-offline", "setup-confirm")), \
            "their h replaces the home Wi-Fi ntp needs"
        for name, fn in recipes:
            if only and name not in only:
                continue
            try:
                results.append((name, "PASS", fn() or ""))
            except Fail as e:
                results.append((name, "FAIL", str(e)))
        try:
            if not only or "settings" in only:  # restore() undoes the settings recipe's steps
                restore(s, start)
                results.append(("restore", "PASS", ""))
        except Fail as e:
            results.append(("restore", "FAIL", str(e)))
        s.ser.close()
        try:
            results.append(("restore-pet", "PASS", restore_pet(port, log, backup, start_lines, start)))
        except Fail as e:
            results.append(("restore-pet", "FAIL", str(e)))
        for name, verdict, why in results:
            line = mask(f"== {verdict} {name} {why}")
            print(line, flush=True)
            log.write(line + "\n")
    print(f"evidence: {path}")
    return 0 if all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
