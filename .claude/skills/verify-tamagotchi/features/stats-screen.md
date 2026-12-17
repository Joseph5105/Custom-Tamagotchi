# Stats screen

A on the action bar's Stats item opens the Stats screen. It shows fullness, happiness, hygiene, and energy as numbers over colored bars (green, then yellow under 50, then red under 25), then the stage, age, poops, awake or asleep, health, and care mistakes. It redraws once a second, because the pet keeps living while you read. A, hold A, or PWR returns to the pet. B does nothing here.

## Sub-features

- `stats-open`: A on the Stats item prints `Bar: hide (leave)` and `Open stats`. `[state]` shows `mode=stats`.
- `stats-close`: A, hold A, or PWR prints `Close stats` and returns to the pet (`mode=pet`). Hold A does not open Settings from here.
- `stats-live`: the pet keeps ticking on this screen. `t` there changes the `[state]` stats.
- `stats-look`: the bars, their colors, and the numbers. Serial can't show these, so they need a human look. Compare the numbers on screen with a `[state]` line.

## How to get to it (user POV)

- On the pet screen, press B to show the bar, press B until Stats is selected, then press A.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/stats-screen-$(date +%Y%m%d-%H%M%S).log`

- **Open, live, B ignored, hold A back.** Run `DRIVE --reset --log $LOG 'send:nmmmmm' 'expect:Stage: Egg -> Baby' 'send:bbbbb' 'expect:Bar: Stats' 'send:a' 'expect:Open stats' 'send:b' 'send:t' 'send:?' 'expect:[state] mode=stats' 'send:?' 'expect:full=65' 'send:A' 'expect:Close stats' 'send:?' 'expect:mode=pet'`. Exit `0`. Check the transcript for no `Open settings` after the hold.
- **A and PWR back.** See the "Stats opens a screen" recipe in [action-bar.md](./action-bar.md).

`regress.py` runs the first recipe as `stats-screen`, and `action-bar` covers A and PWR.

## Gotchas

- drive.py consumes a line when an expect matches it. To check two fields that are far apart in one `[state]` line, send `?` once for each expect.
- The `[state]` `bar=` field reads `hidden` on this screen, because leaving the pet screen hides the bar.
