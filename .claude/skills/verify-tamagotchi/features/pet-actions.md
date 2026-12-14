# Pet actions

On the pet screen the kitten bobs while idle and blinks on its own every 3 to 7 seconds. A short press of A makes it hop with a chirp, and a PWR click plays a squeak. B opens the action bar (see [action-bar.md](./action-bar.md)).

## Sub-features

- `pet-hop`: A click makes the kitten hop.
- `pet-squeak`: PWR click squeaks.
- `pet-blink`: the kitten blinks by itself at random. It prints nothing, so only a human can check it.

## How to get to it (user POV)

- Turn the Stick on. It boots straight to the pet screen.
- From Settings, hold A or click PWR to get back to the pet.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.

- **Hop and squeak.** Run `DRIVE --reset --log .claude/verify-evidence/pet-actions-$(date +%Y%m%d-%H%M%S).log 'send:a' 'expect:BtnA: hop' 'send:p' 'expect:BtnPWR: squeak' 'send:?' 'expect:[state] mode=pet'`. Exit `0`. The transcript shows each `[hook]` echo followed by its action line, and the state line still says `mode=pet`.

## Gotchas

- Hop and blink are animations. The serial line proves the press was handled, not how the animation looks. Ask the user to watch the Stick for visual changes.
- `A` (hold) on this screen opens Settings instead of hopping. Use lowercase `a` for a hop.
- B no longer blinks. Firmware older than milestone 3b printed `BtnB: blink`.
