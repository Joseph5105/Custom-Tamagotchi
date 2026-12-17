# Settings screen

Holding A opens Settings. B moves the `>` cursor between Bright, Volume, Time, Net, and New pass (11b). A changes the selected item: brightness cycles 20, 40, 60, 80, 100 % and volume cycles Off, Low, Med, High. A on Time opens Set clock (see [set-clock.md](./set-clock.md)). A on Net steps its Wi-Fi mode (see [wifi.md](./wifi.md)). A on New pass asks to make a new Wi-Fi password (see [setup-confirm.md](./setup-confirm.md)). While Settings is open, live info (battery, charging, clock, heap, Wi-Fi) prints once a second. Holding A or clicking PWR saves and returns to the pet.

## Sub-features

- `settings-open`: hold A opens Settings with the cursor on Bright.
- `settings-nav`: B moves through Bright, Volume, Time, and Wi-Fi, and wraps.
- `settings-bright`: A on Bright moves brightness to the next level.
- `settings-volume`: A on Volume moves volume to the next level.
- `settings-info`: a `[settings]` info line prints about once a second.
- `settings-close`: hold A or click PWR goes back to the pet.

## How to get to it (user POV)

- On the pet screen, hold A (front) for 1 s.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- Read the starting levels first: `DRIVE --reset 'send:?' 'expect:[state]'`. Note `bright=` and `vol=`.

- **Open, navigate, change both, close.** Run `DRIVE --reset --log .claude/verify-evidence/settings-$(date +%Y%m%d-%H%M%S).log 'send:A' 'expect:Open settings' 'expect:[settings]' 'send:?' 'expect:sel=bright' 'send:a?' 'expect:[state] mode=settings' 'send:b?' 'expect:sel=volume' 'send:a?' 'expect:[state] mode=settings' 'send:b?' 'expect:sel=time' 'send:b?' 'expect:sel=wifi' 'send:b?' 'expect:sel=newpass' 'send:b?' 'expect:sel=bright' 'send:p' 'expect:Close settings' 'send:?' 'expect:[state] mode=pet'`. Exit `0`. In the transcript, each `[state]` line after an `a` shows the next level in that item's cycle.
- **Close with hold A.** Run `DRIVE --reset 'send:A' 'expect:Open settings' 'send:A' 'expect:Close settings'`. Exit `0`.
- **Restore.** That run moved brightness and volume one step each. Bring them back with `DRIVE --reset 'send:A' 'expect:Open settings' 'send:aaaa' 'send:b' 'send:aaa' 'send:p' 'expect:Close settings' 'send:?' 'expect:[state]'`. Brightness has 5 levels, so 4 more presses wrap it back. Volume has 4, so 3 more. Check that the final `[state]` matches the starting levels.

## Gotchas

- `expect:` matches a substring, so check the actual `bright=`/`vol=` values in the transcript against the cycle yourself.
- Closing saves to flash. A run that doesn't restore leaves the user's Stick dimmer or louder.
- The `[settings]` line reads real battery and clock values. Don't assert on them, because they change from run to run. `rtc=` shows the clock's time when it came from the RTC, and `none` when it didn't.
