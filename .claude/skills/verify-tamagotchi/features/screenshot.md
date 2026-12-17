# Screenshots

The test build can print what the screen shows. The hook's `s` dumps the canvas, the 135 x 240 RGB565 frame that every screen draws into and then pushes to the display. `tools/shot.py` turns the dump into a PNG, so an agent can look at the screen it can't see. The dump is the canvas as the last loop drew it. Taking a shot changes nothing on the Stick, and the normal build has no hook.

## Sub-features

- `shot`: `s` prints `[hook] s`, then `[shot begin] w=135 h=240 scene=<name|none> t=<ms>` (a scene frame adds `at=` and `props=`, see [scenes.md](./scenes.md)), base64 lines of at most 120 chars, and `[shot end] crc=<8 hex digits>`. `t=` is the `millis()` when the frame was pushed. `tools/shot.py` documents the format. It checks the pixel count and the CRC-32, and writes the PNG.
- `shot-pet`: a fresh Baby (`nmmmmm`) is the only thing on the pet screen's background (`BG`, RGB565 `0x1907`). Every other pixel fits in one 64 x 80 box, because a Baby is drawn x2. Each eye's center has the kitten palette's eye color (index 7, `0x1882`).
- `shot-speed`: a shot takes under 3 s over serial, and the loops after it are back under 60 ms. Serial carries about 11.5 KB a second, so the time follows the dump's size: a Baby is about 3 KB (0.3 s), and the text-heavy Settings screen about 15 KB (1.3 s).
- `fps`: `[state]` gains `scene=`, `none` outside an action scene, and `fps=`, the canvas pushes in the last second. The idle pet screen pushes about 2 a second: the bob, plus two for a blink.

## How to get to it (user POV)

There is none. A person sees the Stick's screen directly. Screenshots exist for agents and for review of frames that pass too fast to see, such as the action scenes of milestone 9.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/screenshot-$(date +%Y%m%d-%H%M%S).log`

- **Take a shot.** Run `DRIVE --reset --log $LOG "shot:.claude/verify-evidence/shot-$(date +%H%M%S).png"`. Exit `0`, and the log shows `-- shot <path>: 135x240 scene=none t=<ms>, crc ok, <N> lines in <S> s`. Read the PNG to see the screen. The step logs the dump's lines without printing them, so `tools/shot.py $LOG -o <path.png>` makes the same PNG again from the log.
- **Check a fresh kitten.** This replaces the user's pet, so run it through `regress.py`, which copies the NVS first and writes it back: `regress.py --only shot-pet`. It boots, sends `nmmmmm`, reads `[state]`, takes a shot, reads `[state]` again (its `loop_ms=` is the shot's own loop), and checks the box, the eyes, the time, and `loop_ms=` one second later. Each shot is saved as `.claude/verify-evidence/shot-pet-<attempt>-<timestamp>.png`.

## Gotchas

- A blink draws the eyes closed for 300 ms, at most every 3 s. A shot that catches one shows the outline color at the eye centers, so `shot-pet` takes one more.
- The bob moves the kitten 3 px down and back every 500 ms. Find the kitten from the pixels, not from a fixed point.
- The shot holds its loop for as long as the dump takes to print: about 260 ms for a Baby. Buttons pressed during that time are lost, and a melody can stall for that long.
- With Wi-Fi on, a shot of Settings shows the Wi-Fi password, and so does the dump in the log. `drive.py` masks the password in text, not in pixels. Don't keep or share such a shot.
