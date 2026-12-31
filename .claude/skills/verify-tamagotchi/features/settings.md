# Settings screen

Holding A opens Settings on its menu: Bright, Volume, Network, Clock, Pet, Controls, About, Language (`settings_menu.h`). B moves the highlight down the page and wraps. A changes Bright (20, 40, 60, 80, 100 %), Volume (Off, Low, Med, High) and Language (English, 繁體中文) in place, and opens the page of any other entry. Network lists Net (see [wifi.md](./wifi.md)) and New pass (see [setup-confirm.md](./setup-confirm.md)), with the running network's rows under them. Clock is Set clock (see [set-clock.md](./set-clock.md)). Pet lists New egg, behind the same yes/no question as New pass. Controls shows four cards of what each button does (`CONTROL_CARDS`), and B moves to the next (`Controls: card <n>`). About shows battery, charging, firmware, uptime, chip and free RAM. On a page, hold A or PWR goes back to the menu (`Settings: menu`), on the entry that opened it. On the menu, they save and return to the pet. While Settings is open, live info (battery, charging, clock, heap, Wi-Fi) prints once a second.

## Sub-features

- `settings-open`: hold A opens Settings with the cursor on Bright.
- `settings-nav`: B moves through Bright, Volume, Network, Clock, Pet, Controls, About and Language, and wraps. A on Network prints `Settings: page network`, and `[state]` shows `page=network sel=wifi`. B there moves to `newpass` and wraps.
- `settings-back`: PWR on a page prints `Settings: menu`, not `Close settings`, and `[state]` shows `page=menu` on the entry that opened it.
- `new-egg` (regress): on Pet, A on New egg asks (`Settings: newegg asks`), starting on No. A on No, hold A, and PWR or hold A with Yes picked print `Settings: newegg, no` and keep the pet. B then A prints `Settings: newegg, yes`, `Pet: new, held`, `Saved: change` and `Close settings`, and `[state]` shows `mode=pet stage=Egg age=0 held=1`, also after a reset.
- `settings-language`: A on Language prints `Settings: lang=zh`, and `[state]` shows `lang=zh`. Every screen then draws in Traditional Chinese. A again prints `Settings: lang=en`. Closing Settings saves it, and a reset keeps it.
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

- **Open, navigate, change both, close.** Run `DRIVE --reset --log .claude/verify-evidence/settings-$(date +%Y%m%d-%H%M%S).log 'send:A' 'expect:Open settings' 'expect:[settings]' 'send:?' 'expect:sel=bright' 'send:a?' 'expect:[state] mode=settings' 'send:b?' 'expect:sel=volume' 'send:a?' 'expect:[state] mode=settings' 'send:b?' 'expect:sel=network' 'send:b?' 'expect:sel=clock' 'send:b?' 'expect:sel=pet' 'send:b?' 'expect:sel=controls' 'send:b?' 'expect:sel=about' 'send:b?' 'expect:sel=language' 'send:b?' 'expect:sel=bright' 'send:bba' 'expect:Settings: page network' 'send:?' 'expect:page=network sel=wifi' 'send:p' 'expect:Settings: menu' 'send:p' 'expect:Close settings' 'send:?' 'expect:[state] mode=pet'`. Exit `0`. In the transcript, each `[state]` line after an `a` shows the next level in that item's cycle.
- **Language, kept through a reset.** Run `DRIVE --reset 'send:A' 'expect:Open settings' 'send:bbbbbbb?' 'expect:sel=language' 'send:a' 'expect:Settings: lang=zh' 'send:p' 'expect:Close settings'`, then `DRIVE --reset 'send:?' 'expect:lang=zh'`, then switch it back: `DRIVE 'send:A' 'expect:Open settings' 'send:bbbbbbba' 'expect:Settings: lang=en' 'send:p' 'expect:Close settings' 'send:?' 'expect:lang=en'`. Exit `0` each.
- **Close with hold A.** Run `DRIVE --reset 'send:A' 'expect:Open settings' 'send:A' 'expect:Close settings'`. Exit `0`.
- **Restore.** That run moved brightness and volume one step each. Bring them back with `DRIVE --reset 'send:A' 'expect:Open settings' 'send:aaaa' 'send:b' 'send:aaa' 'send:p' 'expect:Close settings' 'send:?' 'expect:[state]'`. Brightness has 5 levels, so 4 more presses wrap it back. Volume has 4, so 3 more. Check that the final `[state]` matches the starting levels.

## Gotchas

- `expect:` matches a substring, so check the actual `bright=`/`vol=` values in the transcript against the cycle yourself.
- Closing saves to flash. A run that doesn't restore leaves the user's Stick dimmer or louder.
- The `[settings]` line reads real battery and clock values. Don't assert on them, because they change from run to run. `rtc=` shows the clock's time when it came from the RTC, and `none` when it didn't.
