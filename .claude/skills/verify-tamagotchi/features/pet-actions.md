# Pet actions

On the pet screen the kitten bobs while idle. A short press of A makes it hop with a chirp, B makes it blink, and a PWR click plays a squeak.

## Sub-features

- `pet-hop`: A click makes the kitten hop.
- `pet-blink`: B makes the kitten blink.
- `pet-squeak`: PWR click squeaks.

## How to get to it (user POV)

- Turn the Stick on. It boots straight to the pet screen.
- From Settings, hold A or click PWR to get back to the pet.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.

- **All three actions.** Run `DRIVE --reset --log .claude/verify-evidence/pet-actions-$(date +%Y%m%d-%H%M%S).log 'send:a' 'expect:BtnA: hop' 'send:b' 'expect:BtnB: blink' 'send:p' 'expect:BtnPWR: squeak' 'send:?' 'expect:[state] mode=pet'`. Exit `0`. The transcript shows each `[hook]` echo followed by its action line, and the state line still says `mode=pet`.

## Gotchas

- Hop and blink are animations. The serial line proves the press was handled, not how the animation looks. Ask the user to watch the Stick for visual changes.
- `A` (hold) on this screen opens Settings instead of hopping. Use lowercase `a` for a hop.
