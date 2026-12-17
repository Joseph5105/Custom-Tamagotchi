# Evolution and sound

A new pet is an egg. It takes no care, its stats hold, and 5 minutes later it hatches into a Baby. It grows by age, counted from the egg: a Child at 1 day, a Teen at 3, an Adult at 6, and an Elder at 14. An Elder stays an Elder. The Adult's form comes from its care mistakes on the minute it grows up: Golden (24 or fewer), Tabby (72 or fewer), or Scruffy. The pet never dies. Twelve hours of neglect in a row (a stat at 0 or 3+ poops) make it sick, whatever it needs, and it falls sick again every 15 minutes the neglect goes on. One visit that meets its needs brings it back. Each stage change prints `Stage: <from> -> <to>, form <form>`, saves at once (`Saved: stage`), and plays its jingle: hatch or evolve. Feed and Play have short jingles too. Every sound goes through one melody player that never waits for a note, so the bob keeps its 500 ms while a jingle plays.

## Sub-features

- `egg`: `n` makes `stage=Egg form=Egg age=0`. Feed prints `Action: Feed (refused)`. Four `m` leave it an Egg with the same stats, and the fifth prints `Stage: Egg -> Baby, form Baby` and `Saved: stage`, with the new pet's stats at `age=5`.
- `evolve`: at 1 day the Baby becomes a Child (`Stage: Baby -> Child, form Child`). `[state]` gains `stage=Child form=Child`.
- `adult-form`: the three adult forms and the Elder. Checked by the native tests (`test/test_pet/`), because 6 days of warps with care take too long on the Stick.
- `neglect-sick`: a day alone prints no `Stage:` line except a birthday. The pet ends `sick=1` with every stat at 0 and 4 poops.
- `neglect-recovers`: Medicine, Clean, Play, Feed four times, and Sleep make it `sick=0 poops=0 asleep=1`. An hour later it is still `sick=0`, with no new care mistake.
- `gone-save`: a pet that M7's first build saved as Gone loads alive, at the stage its age reaches. Only the operator's Stick has one. See "Load a Gone save" below.
- `jingle-no-stall`: while a jingle plays, `[state]` shows `sound=1`, and `bob_ms=` stays 500 to 560 and `loop_ms=` under 100.
- `look-and-listen`: the egg, the kitten growing (x2, x3, x4), the adult colors (gold, grey, muddy brown), the silver Elder, and every jingle. **Needs a human.**

`[state]` fields added in M7: `form=<Egg|Baby|Child|Teen|Golden|Tabby|Scruffy|Elder>`, `sound=<0|1>` (a melody is playing), `bob_ms=` (the longest gap between two bobs since the last `[state]`), and `loop_ms=` (the longest gap between two `loop()` runs since the last `[state]`). Reading `[state]` resets the last two. `stage=` was there from M4.

## How to get to it (user POV)

- Start fresh: the egg wobbles on the floor and hatches in 5 minutes with a rising four-note jingle.
- Keep caring for it. On its first day it grows a size, on its third another, and on its sixth it becomes an adult whose color shows how well it was kept. Open Stats from the bar: Stage reads, for example, `Adult (Golden)`.
- Leave it alone for a day and it is sick, starving, and dirty, with every need cue lit. Give it Medicine, clean it, play, and feed it, and it is well again.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- These recipes replace the user's pet. Copy the NVS first and write it back after (SKILL.md, Cleanup), or run `regress.py`, which does both.
- `LOG=.claude/verify-evidence/evolution-$(date +%Y%m%d-%H%M%S).log`

- **Egg and hatch.** Run `DRIVE --reset --log $LOG 'send:n' 'expect:Pet: new' 'send:?' 'expect:stage=Egg' 'send:ba' 'expect:Action: Feed (refused)' 'send:mmmm?' 'expect:stage=Egg' 'send:m' 'expect:Stage: Egg -> Baby, form Baby' 'expect:Saved: stage' 'send:?' 'expect:full=80 happy=80 hyg=100 energy=100'`. Exit `0`.
- **Grow, neglect, recover.** By hand this is long: hatch with `nmmmmm`, send `t` 12 times, then do Medicine, Clean, Play, Feed four times, and Sleep from the bar. Send `t` 12 more times to see `Stage: Baby -> Child, form Child`, then `t` 24 more times: no `Stage:` line, and `[state]` reads `stage=Child sick=1 full=0`. The same visit again gives `sick=0`, and it holds through one more `t`. Use `regress.py`, which runs it as `grow-and-neglect` and `neglect-recovers` and reads `[state]` around the evolve jingle.

`regress.py` runs these as `egg`, `grow-and-neglect` (with the no-stall check on the evolve jingle), and `neglect-recovers`.

**Load a Gone save.** Run this once on the operator's Stick, before anything else writes its pet. Replace `<id>` and `<ts>` with the port and a timestamp:

1. Copy the NVS: `~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> read-flash 0x9000 0x5000 .claude/verify-evidence/nvs-gone-<ts>.bin`.
2. Flash the test build. Its first boot already loads and saves the pet alive.
3. Write the copy back, to see that load again: `~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> --after no-reset write-flash 0x9000 .claude/verify-evidence/nvs-gone-<ts>.bin`.
4. Run `DRIVE --reset --log $LOG 'send:?' 'expect:[state]'`. Exit `0`. In the log, the boot printed `Pet: loaded, caught up <N> min` and no `Pet: new`. `[state]` shows a living `stage=` and `form=` for its `age=` (a Child from 1 day, a Teen from 3), `sick=1`, and the stats of a pet left alone since it died.

**Needs a human.** Flash the test build, then with `regress.py`'s recipes running (or by hand with the steps above), watch and listen: the egg sprite, each size of kitten, the hatch and evolve jingles, and Feed's and Play's jingles. Each sprite stands on the same spot, centered. Seeing the adult colors on the Stick needs 6 days of play, or a native test's numbers read off the code.

## Gotchas

- `t` moves the pet's last tick an hour ahead of the clock. The next loop puts it back to now (the clock-went-backwards guard).
- A jingle the next press cuts short (any button plays its click through the same player) still counts as played. Read `sound=` before pressing anything.
- `bob_ms=` counts only while the pet screen draws. It restarts when the pet screen opens, and the screen doesn't draw while it is off (`power=off`), so read it with the screen awake.
- The hatch jingle is about 0.6 s, which ends before a `?` sent after the `m` press can see `sound=1`. The no-stall check uses the evolve jingle (1 s).
- A boot that finds the pet changed stage while the Stick was off plays the jingle too, unless it is a timer wake that stays dark.
