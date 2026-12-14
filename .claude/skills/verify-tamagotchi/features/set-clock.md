# Set clock

Settings' third item, Time, shows the clock as HH:MM. A on it opens the Set clock editor: the time large, the date below, and the field A changes in orange and underlined. B moves through hour, minute, year, month, and day. A adds 1 to the field and wraps it (an hour of 23 goes to 0 without changing the day, and the day stays inside the month). PWR or hold A closes the editor and applies what changed as a step from the time now, so the seconds and the time spent editing are kept. The pet's last tick moves by the same step, so setting the clock never makes the pet live or skip time. With the RTC, the time is written to it and survives power-off. Without one, the editor says "no RTC: kept until power-off".

## Sub-features

- `clock-open`: B, B in Settings selects Time (`sel=time`). A prints `Clock: edit <YYYY-MM-DD HH:MM>`.
- `clock-fields`: B prints `Clock: field <minute|year|month|day|hour>`, in that order, wrapping.
- `clock-add`: A prints the new draft, `Clock: <YYYY-MM-DD HH:MM>`.
- `clock-set`: PWR prints `Clock: set <+N|-N> s` and `Saved: change`. `[state]` shows `epoch=` moved by N, `last=` moved by N, and `age=` unchanged.
- `clock-unchanged`: closing an editor with no change prints `Clock: unchanged` and saves nothing.
- `clock-rtc`: after a reset, `epoch=` is still right (`clock=rtc`).
- `clock-look`: the editor's layout and highlight. Serial can't show it, so it needs a human look.

## How to get to it (user POV)

- Hold A for Settings, press B twice to reach Time, press A.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/set-clock-$(date +%Y%m%d-%H%M%S).log`

- **An hour forward, then back.** Run `DRIVE --reset --log $LOG 'send:?' 'expect:[state]' 'send:A' 'expect:Open settings' 'send:bb?' 'expect:sel=time' 'send:a' 'expect:Clock: edit' 'send:a' 'send:p' 'expect:Clock: set' 'send:?' 'expect:[state]'`. Unless the hour was 23, it prints `Clock: set +3600 s`, and the last `[state]` has `epoch=` 3600 s (plus the run's seconds) and `last=` exactly 3600 s past the first one's, with the same `age=`. Then put the clock back: `DRIVE --log $LOG 'send:A' 'expect:Open settings' 'send:bba' 'expect:Clock: edit' 'send:aaaaaaaaaaaaaaaaaaaaaaa' 'send:p' 'expect:Clock: set -3600 s' 'send:p' 'expect:Close settings'`.

`regress.py` runs this as `set-clock`, with the unchanged edit and a reset check, and computes the step for an hour of 23.

## Gotchas

- The clock has no time zone. It keeps local time and counts it as if it were UTC, so `epoch=` is not the real Unix time.
- Each Set clock can lose up to a second, because the new time starts on a whole second.
- Without an RTC time (`clock=millis`), the set time lasts until power-off. The next boot counts on from the pet's last tick.
