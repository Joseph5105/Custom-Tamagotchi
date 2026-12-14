# Action bar

On the pet screen, B shows the action bar along the bottom: Feed, Play, Clean, Sleep, and Stats, with the selected icon highlighted and its name above the row. While the bar is shown, B moves to the next icon and wraps from Stats to Feed. A does the selected action: a tone plays, the kitten hops, and the bar hides. PWR hides the bar, and so do 5 seconds without a B press. The bar opens on the icon it last had selected, which is Feed after a boot. Until milestone 4, an action changes nothing about the pet.

## Sub-features

- `bar-show`: B shows the bar. It prints `Bar: show`, and `[state]` ends in `bar=<icon>`.
- `bar-cycle`: B on the shown bar moves to the next icon and prints `Bar: <icon>`. After Stats it wraps to Feed.
- `bar-action`: A on the shown bar prints `Action: <icon>`, then `Bar: hide (action)`. The kitten hops, but `BtnA: hop` does not print.
- `bar-pwr-hide`: PWR on the shown bar prints `Bar: hide (pwr)` instead of squeaking.
- `bar-timeout`: 5 s after the last show or B press, the bar hides and prints `Bar: hide (timeout)`.
- `bar-leave`: holding A with the bar shown prints `Bar: hide (leave)` and opens Settings. The bar is hidden when the pet screen comes back.
- `bar-look`: the icons, the highlight, the name label, and the kitten above the bar. Serial can't show these, so they need a human look.

## How to get to it (user POV)

- On the pet screen, press B (right side).

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/action-bar-$(date +%Y%m%d-%H%M%S).log`

- **Show, cycle with wrap, do each action, hide with PWR.** Run `DRIVE --reset --log $LOG 'send:?' 'expect:bar=hidden' 'send:b' 'expect:Bar: show' 'send:?' 'expect:bar=Feed' 'send:b' 'expect:Bar: Play' 'send:b' 'expect:Bar: Clean' 'send:b' 'expect:Bar: Sleep' 'send:b' 'expect:Bar: Stats' 'send:b' 'expect:Bar: Feed' 'send:a' 'expect:Action: Feed' 'expect:Bar: hide (action)' 'send:bba' 'expect:Action: Play' 'send:bba' 'expect:Action: Clean' 'send:bba' 'expect:Action: Sleep' 'send:bba' 'expect:Action: Stats' 'send:?' 'expect:bar=hidden' 'send:b' 'expect:Bar: show' 'send:p' 'expect:Bar: hide (pwr)' 'send:?' 'expect:bar=hidden'`. Exit `0`. Each `bba` reopens the bar on the last action, moves one icon right, and does that action. Check the transcript for no `BtnA: hop` after an `Action:` line and no `BtnPWR: squeak` after `Bar: hide (pwr)`.
- **Timeout.** Run `DRIVE --reset --log $LOG 'send:b' 'expect:Bar: show' 'wait:3' 'send:b' 'expect:Bar: Play' 'wait:3' 'send:?' 'expect:bar=Play' 'expect:Bar: hide (timeout)'`. Exit `0`. The bar is still up 6 s after the show because the second B restarted the timer. The hide line follows about 5 s after that B.
- **Hold A leaves.** Run `DRIVE --reset --log $LOG 'send:b' 'expect:Bar: show' 'send:A' 'expect:Bar: hide (leave)' 'expect:Open settings' 'send:p' 'expect:Close settings' 'send:?' 'expect:mode=pet' 'send:?' 'expect:bar=hidden'`. Exit `0`.

`regress.py` runs these as `action-bar` and `action-bar-timeout`. It also fails if B prints `BtnB: blink`, A on the bar prints `BtnA: hop`, or PWR on the bar prints `BtnPWR: squeak`.

## Gotchas

- `expect:` matches a substring. `expect:Bar: Feed` matches the icon line, and `expect:bar=Feed` matches the `[state]` line.
- The bar hides 5 s after the last show or B press. `?` is not a button press and does not restart the timer. Keep a recipe that needs the bar up in one `drive.py` run.
- A tone plays for each bar event at the saved volume.
