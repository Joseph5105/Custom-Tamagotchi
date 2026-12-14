# Save and catch-up

The pet is saved to flash, so it survives a reset, a power-off, and a new firmware. At boot the Stick loads it and lets it live the minutes it missed, through the same one-minute step as live play, at most 7 days. Serial prints `Clock: <rtc|millis> <date time>`, then `Pet: loaded, caught up <N> min` (or `Pet: new` with no save), then `Booted: kitty!`. How much time the pet missed depends on the clock. With the RTC (`clock=rtc`), it is the time since the pet's last tick, the Stick being off included. Without it (`clock=millis`), the clock restarts from the save, so no time passes while the Stick is off. The pet is written when anything but time changes it (an action, Set clock, a new pet), on every screen change, and every 5 minutes, and never when nothing changed. Each write prints `Saved: <why>`.

## Sub-features

- `save-catchup`: change the stats, keep the Stick in reset for over 2 minutes, and the pet comes back with the same stats changed by exactly the minutes that passed. This is Part C row 5's check.
- `save-change`: an action that changes the pet prints `Saved: change`. One that changes nothing (Feed at fullness 100) prints no `Saved`.
- `save-screen`: time passing (`t`) is not written at once. The next screen change writes it (`Saved: screen`), and closing a screen with nothing new writes nothing.
- `save-boot`: a reset with nothing to catch up writes nothing at boot.
- `save-timer`: 5 minutes after the last save, a changed pet is written (`Saved: timer`). Not in `regress.py`, because it takes 5 minutes. Run it by hand (below).
- `save-stage`: a stage change (hatching, growing up, dying, starting over) is written at once (`Saved: stage`), so a reset can't play its jingle twice. `regress.py` checks it in `egg` and `grow-and-die`.
- `save-v1`: milestone 7 saves version 2 (33 bytes). A version 1 save (31 bytes, milestones 5 and 6) still loads: the boot prints `Pet: save v1 read as v2`, the pet keeps every value and takes its stage's form, and `Saved: boot` writes it back as version 2. Not in `regress.py`, which can't make a v1 save. Proven once on the operator's pet: `.claude/verify-evidence/migrate-v1-20261213-235010.log` (local).

## How to get to it (user POV)

- Care for the pet, then turn the Stick off and on, or let the battery run out. The pet is where you left it, older by the time it was off if the clock was set.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- These recipes replace the user's pet. Copy the NVS first and write it back after (SKILL.md, Cleanup), or run `regress.py`, which does both.
- `LOG=.claude/verify-evidence/save-catchup-$(date +%Y%m%d-%H%M%S).log`

- **Catch-up while off.** Run `DRIVE --reset --log $LOG 'send:nmmmmm' 'expect:Stage: Egg -> Baby' 'send:bba' 'expect:Action: Play' 'send:bbba' 'expect:Action: Sleep' 'send:?' 'expect:full=75 happy=100 hyg=95 energy=90 poops=0 asleep=1 sick=0 age=5'`, then at once `caffeinate -i ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/drive.py --reset --hold 130 --log $LOG 'send:?' 'expect:[state]'`. With `clock=rtc`, the boot prints `Pet: loaded, caught up 2 min` (or 3), and the second `[state]` shows `age=` 5 plus that many minutes, `energy=` 90 plus 2 a minute, the other stats unchanged, and `last=` moved 60 s a minute, within the minute before `epoch=`. With `clock=millis`, nothing moved.
- **What saves.** Run `DRIVE --reset --log $LOG 'send:nmmmmm' 'expect:Saved: stage' 'send:ba' 'expect:Saved: change' 'send:ba' 'expect:Action: Feed' 'send:t' 'send:bbbbba' 'expect:Saved: screen' 'send:a' 'expect:Close stats' 'send:?' 'expect:full=85'`. Check the transcript: no `Saved` after the second Feed, after `t`, or after `Close stats`. Then `DRIVE --reset --log $LOG 'send:?' 'expect:full=85'`, and check the boot printed `caught up 0 min` and no `Saved: boot`.
- **The 5-minute save.** Run `caffeinate -i ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/drive.py --reset --log $LOG --timeout 330 'send:nmmmmm' 'expect:Saved: timer'`. Exit `0`: the pet aged 5 minutes and nothing else saved it.

`regress.py` runs the first two as `save-catchup` and `save-triggers`.

## Gotchas

- Hold the Stick in reset with `--hold`, not by unplugging it. Unplugged, the Stick runs on its battery, so `millis()` keeps counting and nothing tests the RTC path.
- Keep the Mac awake (`caffeinate -i`). A sleeping Mac stretches the hold, and the catch-up check then sees more minutes than it expects.
- `t` moves the pet's last tick an hour ahead of the clock. The next loop sees a clock behind the pet, keeps the stats, and restarts the pet's count from now (ARCHITECTURE.md § 10's backwards guard). So a reset after `t` catches up on nothing.
- The `Saved:` lines count real flash writes. A missing `Saved` means storage found the pet unchanged.
