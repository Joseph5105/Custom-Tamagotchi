# Action scenes

An action the pet takes plays a short scene with props (ARCHITECTURE.md section 13). From 9b, Feed drops a fish that the kitten eats: the fish falls into its open mouth, it chews twice, then the bones fall beside it and a heart rises, 1.5 s in all. The stats change the moment the action starts, so the scene is only a picture. The other actions keep the 200 ms hop until 9c gives them scenes.

## Sub-features

- `scene-start`: an accepted Feed, from the bar or the web (`w`), prints `Action: Feed`, and `[state]` reads `scene=feed`. A refused action plays no scene.
- `scene-frames`: a shot during a scene has `scene=feed` in its header, then `at=<ms into the scene>` and `props=<prop>:<x>,<y>/...`, the center of each prop that `sceneAt()` placed for that frame. The fish's blue in the PNG sits where `props=` says.
- `scene-speed`: a scene redraws every loop, at least 20 frames a second (`fps=`), and no loop takes over 60 ms (`loop_ms=`). The bob and the blink pause during it.
- `scene-end`: 1.5 s after it starts, `scene=none`, and the bob comes back 500 ms later.
- `scene-one-at-a-time`: during a scene, short presses of A, B and PWR are dropped (their `[hook]` echo prints, nothing else), and web actions wait in the queue until it ends. Hold A still opens Settings, which ends the scene.

## How to get to it (user POV)

- B to show the bar, A on Feed. Or Feed from the web page.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.

- **Watch a Feed scene.** `regress.py --only scene-feed` copies the NVS first and writes it back. It feeds a fresh Baby with `w` and checks `scene=feed`, `fps=` and `loop_ms=` about 1 s in, then `scene=none` and the bob 1.6 s after that. It takes shots about 300 and 900 ms into a second scene and checks the fish's blue against `props=`, sends a second `w` during a third scene and checks that it plays when the first ends, checks that `b`, `a` and `p` do nothing in a fourth, and opens Settings with `A` in a fifth. Then it grows the pet into a Child and a Teen with `t` and takes one shot of each about 550 ms in. The PNGs are `.claude/verify-evidence/scene-feed-<form>-<ms>-<timestamp>.png`.
- **A shot of your own.** `DRIVE --reset --log $LOG 'send:w' 'wait:0.3' "shot:.claude/verify-evidence/feed-$(date +%H%M%S).png"` on a pet that is awake. The shot holds the loop while it prints (about 0.3 s), so the scene jumps ahead by that much after it.

## Gotchas

- `t=` in the shot header is the `millis()` of the frame's push. `at=` is the time into the scene that frame was drawn for. Use `at=`.
- A recipe that does Feed and then presses a button must wait out the scene first, or the press is dropped. `regress.py`'s `act()` does this for each action in `SCENE_S`.
- Reading `[state]` resets `bob_ms=` and `loop_ms=`. The bob pauses during a scene, so a `[state]` read inside one shows `bob_ms=0`.
- Motion, the smoothness of the fall, and the jingle with the scene need a person watching the Stick. A shot is one still frame.
