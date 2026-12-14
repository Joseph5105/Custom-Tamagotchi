---
name: verify-tamagotchi
description: Prove a change to the Custom Tamagotchi firmware works on the real M5StickC Plus SE. Flashes a test build whose serial port accepts button presses, drives the pet and Settings screens over USB serial, and saves a transcript as proof. Use after any firmware change to src/ or include/, or to repro a bug on the device.
---

# Verify the Tamagotchi on the real Stick

The firmware runs on a physical M5StickC Plus SE over USB serial. An agent can't press its buttons, so the `m5stick-c-test` build (`-DTAMA_TEST_HOOK`, see `src/input.cpp`) reads single serial characters as button events:

| Char | Event | Same as |
|---|---|---|
| `a` | A click | front button, short press |
| `A` | A hold | front button held 1 s |
| `b` | B press | right-side button |
| `p` | PWR click | left-side button, short press |
| `?` | print state | prints `[state] mode=<pet\|stats\|settings> bright=<N>% vol=<Off\|Low\|Med\|High> sel=<bright\|volume> bar=<hidden\|Feed\|Play\|Clean\|Sleep\|Wake\|Medicine\|Stats> stage=<Baby\|…> full=<0-100> happy=<0-100> hyg=<0-100> energy=<0-100> poops=<0-4> asleep=<0\|1> sick=<0\|1> age=<minutes> mistakes=<N>` |
| `t` | time warp | the pet lives one hour at once, the same `petTick(pet, 60)` that 60 real minutes run. No button does this |

Each accepted char echoes `[hook] <c>`. The firmware handles one char per loop, so `send:bbb` is three separate presses. The default `m5stick-c` build compiles none of this.

Throughout, `DRIVE` is this shell function. Define it at the start of every Bash call, because shell state doesn't carry over. Use a function, not a variable: zsh doesn't split `$VAR` into words.

```bash
DRIVE() { ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/drive.py "$@"; }
```

Run everything from the repo root. `drive.py` finds the first `/dev/cu.usbserial-*` port, opens it without resetting the Stick, and runs steps in order: `send:<chars>`, `expect:<text>` (default timeout 3 s, `--timeout` to change), `wait:<secs>`. `--reset` restarts the Stick first and waits for `Booted: kitty!`. `--log FILE` appends the transcript. Exit `0` = every expect matched, `1` = an expect timed out, `2` = no port or port busy. Quote steps that contain `?` or `[`, because zsh treats them as globs.

## Launch

1. The Stick must be plugged in with a data cable and powered on. `ls /dev/cu.usbserial-*` must list a port. If none shows up, stop and ask the user to plug it in and press PWR once. Don't guess a port.
2. Build and flash the test build:
   ```bash
   PLATFORMIO_SETTING_ENABLE_TELEMETRY=no ~/.platformio/penv/bin/pio run -e m5stick-c-test -t upload
   ```
   Ready when the output ends with `[SUCCESS]`. Flashing resets the Stick.
3. Wait for boot: `DRIVE --reset 'send:?' 'expect:[state] mode=pet'`.

For a compile-only check without the device, use `pio run -e m5stick-c -e m5stick-c-test`. It proves the code builds and nothing more.

## Doctor

Read-only. Run it first, and again whenever something looks off:

```bash
ls /dev/cu.usbserial-* && DRIVE 'send:?' 'expect:[state]'
```

- Exit `2`, "no Stick found": unplugged, powered off, or a charge-only cable.
- Exit `2`, "cannot open": another program holds the port, usually `pio device monitor` or the VS Code serial monitor. Ask the user to close it. Don't kill it yourself.
- Exit `1` after `[hook]` never appears: the Stick runs the normal build. Flash the test build (Launch step 2).
- Exit `1` with no output at all: the Stick may be asleep or off. Ask the user to press PWR.

## Drive

Recipes for each feature are in [`features/`](features/README.md). Start with the README there. Every recipe starts from a fresh boot (`--reset`) on the pet screen.

To check that a refactor changed nothing, run every recipe at once. It also puts the user's brightness and volume back afterward:

```bash
~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/regress.py
```

It prints one `PASS`/`FAIL` line per recipe, exits `0` only if all pass, and saves the transcript to `.claude/verify-evidence/regress-<timestamp>.log`. When you add a recipe to `features/`, add it to `regress.py` too.

## Evidence

- Save each run's transcript with `--log .claude/verify-evidence/<feature-id>-$(date +%Y%m%d-%H%M%S).log`. The directory is gitignored with the rest of `.claude/`. Create it if missing.
- A proof has three parts: the input sent (`>>` lines), the firmware's response (`<<` lines such as `BtnA: hop`), and a `[state]` line read after the action. For anything saved to flash, the proof also needs a `[state]` read after `--reset`.
- The serial transcript can't show the screen. When the change is visual (sprite, layout, colors), say so in the report and ask the user to look at the Stick. Don't report a visual change as verified from serial output.
- Don't call firmware internals or add test-only shortcuts. Drive through the same button events a user would make.

## Cleanup

1. Undo setting changes the run made (see each recipe), so the user's saved brightness and volume come back.
2. Flash the normal build back so the Stick ignores stray serial input:
   ```bash
   PLATFORMIO_SETTING_ENABLE_TELEMETRY=no ~/.platformio/penv/bin/pio run -e m5stick-c -t upload
   ```
3. Keep everything in `.claude/verify-evidence/`. `drive.py` closes the port when it exits, so no processes are left behind.

## Gotchas

- In a Claude Code session with the Bash sandbox, both tools need the sandbox off. `pio` fails with `Operation not permitted` on `~/.platformio/*.lock`, and its telemetry host is blocked, so also set the telemetry env var shown above. `drive.py` gets `Operation not permitted` on `/dev/cu.usbserial-*`, which its error message wrongly reports as a busy port. Only `drive.py` with no Stick plugged in, or `--help`, works inside the sandbox.
- The `[settings]` line shows `rtc=none` on this Stick (seen 2026-12-13). The RTC driver loads, but every read fails. Don't assert on the time.
- There is one Stick and one serial port, so two runs can't share it. Never run two `drive.py` at once.
- Every button event beeps at the saved volume.
- Holding PWR for about 6 s powers the Stick off. The hook only sends a click, but a human holding PWR during a run turns it off.
