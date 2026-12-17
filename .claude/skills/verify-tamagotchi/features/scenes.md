# Action scenes

Every action the pet takes plays a short scene with props (ARCHITECTURE.md section 13). The stats change the moment the action starts, so the scene is only a picture.

| Action | Scene | Length |
|---|---|---|
| Feed | The fish falls into the open mouth, two chews, the bones drop, a heart rises | 1.5 s |
| Snack (web only) | A cookie falls into the mouth, one chew, happy eyes | 1.0 s |
| Play | A ball flies in from the lower right, the kitten jumps and catches it over its head about 600 ms in, bats it off the left edge, a heart rises | 1.5 s |
| Clean | Eyes shut, bubbles rise, a sponge wipes left to right by 950 ms, a sparkle | 1.5 s |
| Sleep | The screen darkens in three steps (300, 600, 900 ms), a moon slides in, eyes close, Zz rises | 1.2 s |
| Wake | The screen brightens in three steps (300, 550, 750 ms), a sun rises, the kitten squashes, then springs up | 1.2 s |
| Medicine | A pill drops into the mouth by 400 ms, a sour face, then happy eyes and two green plus signs | 1.2 s |
| Refused (any action) | A red X over the head while the kitten shakes it. An Egg only buzzes | 0.6 s |

## Sub-features

- `scene-start`: an accepted action, from the bar or the web (`w`), prints `Action: <name>`, and `[state]` reads `scene=<name>` in lower case. A refused one prints `Action: <name> (refused)` and `[state]` reads `scene=refused`, except on an Egg.
- `scene-frames`: a shot during a scene has `scene=<name>` in its header, then `at=<ms into the scene>` and `props=<prop>:<x>,<y>/...`, the center of each prop that `sceneAt()` placed for that frame. Each scene's key prop has a color no other sprite uses: the fish's blue, the ball's red, the sponge's yellow, the moon, the sun, the pill, the green plus, the cross's red (`KEY_COLORS` in `regress.py`). Its box in the PNG is centered where `props=` says.
- `scene-dim`: Sleep and Wake step the background through `BG_DIM` in `pet_screen.cpp`, from the day's to the night's. Every other scene keeps the pet's own light, so a sleeping pet that refuses stays in the dark.
- `scene-speed`: a scene redraws every loop, at least 20 frames a second (`fps=`), and no loop takes over 60 ms (`loop_ms=`). The bob and the blink pause during it.
- `scene-end`: when the scene's length is up, `scene=none`, and the bob comes back 500 ms later.
- `scene-one-at-a-time`: during a scene, short presses of A, B and PWR are dropped (their `[hook]` echo prints, nothing else), and web actions wait in the queue until it ends. Hold A still opens Settings, which ends the scene.
- `scene-bar`: a web action can start a scene while the bar is shown. The bar stays (it times out as usual), and every prop stays above `PROP_FLOOR` (y = 202), the bar's top and above the poop row, so neither covers the other. `test_anim` checks every scene and form. `scene-play` takes a shot of Feed's bones over the shown bar, then, once the bar hides, of the bones above a poop. The shown bar covers the poop row, as it did before 9c.
- `scene-queue`: the web queue holds 4 actions and drains one per scene. The page taps at most about every 0.4 s (its buttons stay disabled until 300 ms after the reply, then it reads `/api/pet`), so a fast user's taps get 503 (`busy`) once 4 wait. The page shows "The Stick said 503". `scene-queue` measures which taps get 503.

## How to get to it (user POV)

- B to show the bar, A on an action. Or an action from the web page. Feed on a sleeping pet is refused.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.

Each recipe below copies the NVS first and writes it back. Each one starts its scene once and checks `scene=`, `fps=` and `loop_ms=` about 1 s in and `scene=none` after it, then starts it again and takes two shots, each checked against `props=`. The PNGs are `.claude/verify-evidence/scene-<scene>-<aim ms>-<timestamp>.png`. A frame lands 70 to 100 ms after its aim.

- **Feed.** `regress.py --only scene-feed` feeds a fresh Baby with `w` and checks `scene=feed`, `fps=` and `loop_ms=` about 1 s in, then `scene=none` and the bob 1.6 s after that. It takes shots about 300 and 900 ms into a second scene and checks the fish's blue against `props=`, sends a second `w` during a third scene and checks that it plays when the first ends, checks that `b`, `a` and `p` do nothing in a fourth, and opens Settings with `A` in a fifth. Then it grows the pet into a Child and a Teen with `t` and takes one shot of each about 550 ms in. The PNGs are `.claude/verify-evidence/scene-feed-<form>-<ms>-<timestamp>.png`.
- **Play.** `regress.py --only scene-play` plays from the bar. Shots aimed at 560 and 900 ms check the ball's red, and that the caught ball is above the Baby's head (y = 116).
- **Clean.** `regress.py --only scene-clean` gives the pet a poop with three `t`, then cleans from the bar. Shots aimed at 300 and 850 ms check the sponge's yellow, left of the kitten's middle (x = 67) and then right of it.
- **Sleep and Wake.** `regress.py --only scene-sleep` puts the pet to sleep and wakes it from the bar, twice. Shots aimed at 380 and 900 ms into each check the moon's or the sun's color, and the background pixel at (0, 100) against the dim step for the frame's `at=`.
- **Medicine.** `regress.py --only scene-medicine` makes the pet sick with ten `t`, as `pet-sick` does, and gives it Medicine. One more `t` makes it sick again for the shots, aimed at 250 ms (the pill) and 950 ms (the two plus signs, checked as one box).
- **Refused.** `regress.py --only scene-refused` puts the pet to sleep and sends `www`: the three refused Feeds play back to back from the queue, so `[state]` 1.3 s in counts a second of scene. Then a single `w`, with shots aimed at 100 and 400 ms that check the cross's red and the sleeping pet's dark background.
- **The queue under fast taps.** `regress.py --only scene-queue` sends `w` every 0.4 s, twelve times, notes each tap's `Web: 202` or `Web: 503`, and checks the first five are queued.
- **A shot of your own.** `DRIVE --reset --log $LOG 'send:w' 'wait:0.3' "shot:.claude/verify-evidence/feed-$(date +%H%M%S).png"` on a pet that is awake. The shot holds the loop while it prints (about 0.3 s), so the scene jumps ahead by that much after it.

## Gotchas

- `t=` in the shot header is the `millis()` of the frame's push. `at=` is the time into the scene that frame was drawn for. Use `at=`.
- A recipe that does an action and then presses a button must wait out the scene first, or the press is dropped. `regress.py`'s `act()` does this for each action in `SCENE_S`, and `refuse()` waits out a Refused scene.
- Reading `[state]` resets `bob_ms=` and `loop_ms=`. The bob pauses during a scene, so a `[state]` read inside one shows `bob_ms=0`.
- A single Refused scene is 0.6 s, too short for `fps=`, which counts the last second. Queue three web actions to measure it.
- Snack comes only from the web page's POST, and the hook's `w` sends Feed, so no recipe drives Snack. Its timing is in `test_anim`.
- Motion, the smoothness of the fall, and the jingle with the scene need a person watching the Stick. A shot is one still frame.
