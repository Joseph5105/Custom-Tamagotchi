# Power

With no button pressed, the screen dims after 30 s, turns off after 60 s, and after 5 minutes the Stick saves the pet and deep sleeps. Serial prints `Power: dim`, `Power: off`, then `Saved: sleep` (when the pet changed since its last save) and `Power: sleep, wake on A or in 3600 s`. Any button wakes a dim or dark screen (`Power: awake`), and that press does nothing else: no hop, no bar, no Settings. From deep sleep only button A wakes the Stick, and an hourly timer wakes it too. Either way the Stick boots again: serial prints `Wake: button`, `Wake: timer`, or `Wake: reset` before the boot's `Clock:` and `Pet:` lines, and the pet catches up on the time it slept. A timer wake prints `Care: needed` and beeps with the screen on when the pet needs care (a stat under 25, energy only while awake, sick, or 3+ poops). Otherwise it prints `Care: none` and goes back to sleep without lighting the screen. On USB power the Stick never deep sleeps: the screen still dims and turns off, and any button brings it back at once. A phone joined to the Stick's Wi-Fi keeps it awake the same way. With Wi-Fi on and no phone joined, it sleeps as usual, printing `Wi-Fi: off` just before `Power: sleep` (see [wifi.md](./wifi.md)).

## Sub-features

- `power-dim`: 30 s without a press, `Power: dim` and `[state]` `power=dim`. The backlight drops to the lowest brightness level (20 %).
- `power-off`: 60 s without a press, `Power: off` and `power=off`. The backlight and the panel are off, and the screens stop drawing.
- `power-usb`: on USB (`usb=1`), the Stick stays at `power=off` past the 5 minutes and never sleeps.
- `power-wake-press`: a press while dim or off prints `Power: awake` and nothing else. The next press acts.
- `power-sleep`: on battery, 5 minutes without a press. The current screen closes as if left, the pet is saved (`Saved: sleep`), then `Power: sleep, wake on A or in 3600 s`.
- `power-timer-wake`: the timer wake boots with `Wake: timer`, catches the pet up, then prints `Care: none` and sleeps again at once, or `Care: needed`, beeps, and stays awake (`power=awake`) with the normal timers.
- `power-catch-up`: after deep sleep, the pet has lived exactly the minutes it slept, as after a reset (`save-catchup`).
- `power-button-wake`: button A wakes the Stick from deep sleep (`Wake: button`), and the press does nothing else even if it is still down when the boot ends. **Needs a human**: the hook can't press A on GPIO 37.
- `power-look`: the dim level, the dark screen, no flash of light on a timer wake that sleeps again, and the beep. **Needs a human** to look and listen.
- `power-battery`: the battery's drain over a night of deep sleep. **Needs a human** (below).

`[state]` fields added in M6: `power=<awake|dim|off>`, `usb=<0|1>` (power counts the Stick as on USB; the hook's `u` makes it 0), `usb_ma=` (current in from USB, from the AXP192), and `bat_ma=` (battery current from the AXP192, + charging, − discharging).

## How to get to it (user POV)

- Leave the Stick alone: it dims at 30 s and goes dark at 60 s. Press any button to light it again. That press only wakes it.
- Unplug it and leave it 5 minutes: it sleeps. Press A (front) to wake it. B and PWR don't wake a sleeping Stick.
- Leave it asleep: once an hour it checks on the pet, and beeps with the screen on if the pet needs care.

## Driving it with drive.py

The test hook has two power chars. Both last through deep sleep and end at the next reset (`--reset`), which also wakes a sleeping Stick:

- `f`: the timers count seconds: dim after 3 s, off after 6 s, sleep after 10 s, and the timer wake comes after 60 s instead of an hour.
- `u`: power acts as if the Stick were unplugged (`usb=0`), so it deep sleeps on USB too. Everything else runs the battery path.

Preconditions:

- Baseline preconditions from the README.
- `power-sleep` and `power-care` replace the user's pet. Copy the NVS first and write it back after (SKILL.md, Cleanup), or run `regress.py`.
- `LOG=.claude/verify-evidence/power-$(date +%Y%m%d-%H%M%S).log`

- **Dim, off, and the wake press.** Run `DRIVE --reset --log $LOG 'send:f' 'expect:Power: dim' 'send:?' 'expect:power=dim usb=1' 'expect:Power: off' 'wait:6' 'send:?' 'expect:power=off usb=1' 'send:b' 'expect:Power: awake' 'send:?' 'expect:bar=hidden' 'send:b' 'expect:Bar: show'`. Check the transcript has no `Power: sleep` and no `Bar: show` after the first `b`.
- **Sleep, then the timer wake that sleeps again.** Run `caffeinate -i -s ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/drive.py --reset --log $LOG --timeout 75 'send:nmmmmmt?' 'expect:full=65' 'send:fu' 'expect:Saved: sleep' 'expect:Power: sleep' 'expect:Wake: timer' 'expect:Care: none' 'expect:Power: sleep'`, then `DRIVE --reset --log $LOG 'send:?' 'expect:[state]'`. The second `[state]` shows the pet `age=` older by the minutes since the first, and `last=` moved 60 s for each.
- **The timer wake that finds a hungry pet.** Run `caffeinate -i -s ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/drive.py --reset --log $LOG --timeout 75 'send:nmmmmmtttt?' 'expect:full=20' 'send:fu' 'expect:Power: sleep' 'expect:Wake: timer' 'expect:Care: needed' 'expect:Booted' 'send:?' 'expect:power=awake'`.

`regress.py` runs these as `power-idle`, `power-sleep` (with the exact catch-up check and two timer wakes), and `power-care`.

**Needs a human.**

- Button A from deep sleep: flash the normal build, unplug the Stick, wait 5 minutes for the screen to go dark and stay dark, press A. The kitten comes back, and a long press doesn't hop or open Settings.
- The look: the dim screen is darker but readable, the off screen is fully dark (no glow), and a timer wake that finds a healthy pet never lights the screen.
- A night's battery drain: charge to full, unplug, note the battery % and V in Settings, leave the Stick alone overnight, then note them again and the hours between.

## Gotchas

- Opening the serial port resets this Stick, which also wakes it from deep sleep and clears `f` and `u`.
- The hook chars `?`, `t`, `m`, `n`, `f`, and `u` are not button presses. They don't wake the screen or restart the idle time, so a recipe can read `[state]` while the screen is dark.
- The timer wake runs on the ESP32's internal clock, so it drifts a few percent (60 s came after 59 s). The pet's catch-up uses the RTC, so the drift never changes the pet.
- In deep sleep only A wakes the Stick. PWR goes to the AXP192, which stays on, so a click does nothing, and holding it 6 s still powers the Stick off.
- `usb_ma=` includes the battery's charge current while it charges. Read it with `bat_ma=0` (a full battery) to see what the Stick itself draws.
