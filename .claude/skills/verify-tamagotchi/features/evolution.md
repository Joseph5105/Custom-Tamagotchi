# Evolution and sound

A new pet is an egg. It takes no care, its stats hold, and 5 minutes later it hatches into a Baby. It grows by age, counted from the egg: a Child at 1 day, a Teen at 3, an Adult at 6, an Elder at 14, and Gone of old age at 21. The Adult's form comes from its care mistakes on the minute it grows up: Golden (24 or fewer), Tabby (72 or fewer), or Scruffy. Twelve hours of neglect in a row (a stat at 0 or 3+ poops) also make the pet Gone. A Gone pet ignores time and every action, and the screen reads "A: start over": A gives a new egg. Each stage change prints `Stage: <from> -> <to>, form <form>`, saves at once (`Saved: stage`, or `Saved: change` when a press caused it), and plays its jingle: hatch, evolve, or death. Feed and Play have short jingles too. Every sound goes through one melody player that never waits for a note, so the bob keeps its 500 ms while a jingle plays.

## Sub-features

- `egg`: `n` makes `stage=Egg form=Egg age=0`. Feed prints `Action: Feed (refused)`. Four `m` leave it an Egg with the same stats, and the fifth prints `Stage: Egg -> Baby, form Baby` and `Saved: stage`, with the new pet's stats at `age=5`.
- `evolve`: at 1 day the Baby becomes a Child (`Stage: Baby -> Child, form Child`). `[state]` gains `stage=Child form=Child`.
- `adult-form`: the three adult forms and the Elder. Checked by the native tests (`test/test_pet/`), because 6 days of warps with care take too long on the Stick.
- `neglect-death`: 12 hours of neglect in a row print `Stage: <stage> -> Gone, form Gone`.
- `gone`: a Gone pet refuses every action and stays the same through `t`. `[state]` fields don't move.
- `start-over`: A on a Gone pet prints `BtnA: start over`, `Stage: Gone -> Egg, form Egg`, and `Saved: change`, and the new egg survives a reset.
- `jingle-no-stall`: while a jingle plays, `[state]` shows `sound=1`, and `bob_ms=` stays 500 to 560 and `loop_ms=` under 100.
- `look-and-listen`: the egg, the kitten growing (x2, x3, x4), the adult colors (gold, grey, muddy brown), the silver Elder, the pale ghost with shut eyes, and every jingle. **Needs a human.**

`[state]` fields added in M7: `form=<Egg|Baby|Child|Teen|Golden|Tabby|Scruffy|Elder|Gone>`, `sound=<0|1>` (a melody is playing), `bob_ms=` (the longest gap between two bobs since the last `[state]`), and `loop_ms=` (the longest gap between two `loop()` runs since the last `[state]`). Reading `[state]` resets the last two. `stage=` was there from M4.

## How to get to it (user POV)

- Start fresh, or start over: the egg wobbles on the floor and hatches in 5 minutes with a rising four-note jingle.
- Keep caring for it. On its first day it grows a size, on its third another, and on its sixth it becomes an adult whose color shows how well it was kept. Open Stats from the bar: Stage reads, for example, `Adult (Golden)`.
- Leave it alone for a day and it dies: a slow falling jingle, and a pale ghost with "A: start over". Press A for a new egg.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- These recipes replace the user's pet. Copy the NVS first and write it back after (SKILL.md, Cleanup), or run `regress.py`, which does both.
- `LOG=.claude/verify-evidence/evolution-$(date +%Y%m%d-%H%M%S).log`

- **Egg and hatch.** Run `DRIVE --reset --log $LOG 'send:n' 'expect:Pet: new' 'send:?' 'expect:stage=Egg' 'send:ba' 'expect:Action: Feed (refused)' 'send:mmmm?' 'expect:stage=Egg' 'send:m' 'expect:Stage: Egg -> Baby, form Baby' 'expect:Saved: stage' 'send:?' 'expect:full=80 happy=80 hyg=100 energy=100'`. Exit `0`.
- **Grow, die, start over.** By hand this is long: hatch with `nmmmmm`, send `t` 12 times, then do Medicine, Clean, Play, Feed four times, and Sleep from the bar, send `t` 12 more times to see `Stage: Baby -> Child, form Child`, then `t` until `Stage: Child -> Gone, form Gone` (3 more). Then `a` prints `BtnA: start over`. Use `regress.py`, which runs it as `grow-and-die` and `start-over` and reads `[state]` around each jingle.

`regress.py` runs these as `egg`, `grow-and-die` (with the no-stall check on the evolve and death jingles), and `start-over`.

**Needs a human.** Flash the test build, then with `regress.py`'s recipes running (or by hand with the steps above), watch and listen: the egg sprite, each size of kitten, the ghost and its "A: start over" line, the hatch, evolve, and death jingles, and Feed's and Play's jingles. Each sprite stands on the same spot, centered. Seeing the adult colors on the Stick needs 6 days of play, or a native test's numbers read off the code.

## Gotchas

- `t` moves the pet's last tick an hour ahead of the clock. While the pet lives, the next loop puts it back to now (the clock-went-backwards guard). A Gone pet ignores the catch-up, so its `last=` can sit ahead of `epoch=`. Start over resets it.
- A jingle the next press cuts short (any button plays its click through the same player) still counts as played. Read `sound=` before pressing anything.
- `bob_ms=` counts only while the pet screen draws. It restarts when the pet screen opens, and the screen doesn't draw while it is off (`power=off`), so read it with the screen awake.
- The hatch jingle is about 0.6 s, which ends before a `?` sent after the `m` press can see `sound=1`. The no-stall check uses the evolve (1 s) and death (1.6 s) jingles.
- A boot that finds the pet changed stage while the Stick was off plays the jingle too, unless it is a timer wake that stays dark.
