# Pet stats

The pet has four stats from 0 to 100, where 100 is good: fullness, happiness, hygiene, and energy. A new pet is an egg, and it hatches 5 minutes later as an awake Baby with fullness 80, happiness 80, hygiene 100, and energy 100 (see [evolution.md](./evolution.md)). Each awake minute, fullness drops 1 per 4 minutes, happiness 1 per 5, hygiene 1 per 8, and energy 1 per 6, so one awake hour costs exactly 15 fullness. A poop appears every 3 awake hours, up to 4. Asleep, energy rises 2 a minute and fullness drops 1 per 8 minutes, and the pet wakes by itself at energy 100. Feed adds 25 fullness, Clean clears the poops and sets hygiene to 100, and the Sleep icon puts the pet to sleep or, while it sleeps, wakes it. A sleeping pet refuses every action but Wake. A stat at 0 or 3 poops, left for 15 minutes, counts a care mistake. If the pet is dirty then (3 poops or hygiene 0), it also gets sick: it refuses Play, and a Medicine icon joins the bar until Medicine cures it. The pet screen shows the pet's condition. Serial shows only the numbers.

## Sub-features

- `stats-start`: a pet that just hatched reads `stage=Baby full=80 happy=80 hyg=100 energy=100 poops=0 asleep=0 sick=0 age=5 mistakes=0`.
- `stats-decay`: `t` (one hour) lowers `full` by exactly 15 and raises `age` by 60.
- `stats-feed`: Feed raises `full` by 25, up to 100.
- `stats-poop-clean`: 3 awake hours make a poop. Clean sets `poops=0` and `hyg=100`.
- `stats-sleep`: Sleep sets `asleep=1`. The Sleep icon then reads Wake (`bar=Wake`), Feed prints `Action: Feed (refused)`, and Wake sets `asleep=0`.
- `stats-sick`: 10 hours of neglect from a new pet make it sick (`sick=1`). Play prints `Action: Play (refused)`. Medicine shows up on the bar between Sleep and Stats, and it sets `sick=0`. Then the icon leaves the bar again.
- `pet-look`: icons along the top for each need (rice ball for hungry, ball for bored, sponge for dirty, Zz for tired, red cross for sick), a darker screen with shut eyes and Zz top right while asleep, and poops along the bottom. Serial can't show these, so they need a human look.

## How to get to it (user POV)

- Turn the Stick on and wait. The stats change once a real minute. The Stats item on the bar shows them (see [stats-screen.md](./stats-screen.md)).

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/pet-stats-$(date +%Y%m%d-%H%M%S).log`

- **Start, decay, Feed, poop, Clean, Sleep and Wake.** Run `DRIVE --reset --log $LOG 'send:nmmmmm' 'expect:Stage: Egg -> Baby' 'send:?' 'expect:stage=Baby full=80 happy=80 hyg=100 energy=100 poops=0 asleep=0 sick=0 age=5' 'send:t' 'expect:[hook] t' 'send:?' 'expect:full=65 happy=68 hyg=93 energy=90' 'send:ba' 'expect:Action: Feed' 'send:?' 'expect:full=90' 'send:tt' 'send:?' 'expect:poops=1' 'send:bbba' 'expect:Action: Clean' 'send:?' 'expect:hyg=100 energy=70 poops=0' 'send:bba' 'expect:Action: Sleep' 'send:?' 'expect:asleep=1' 'send:b' 'send:?' 'expect:bar=Wake' 'send:a' 'expect:Action: Wake' 'send:?' 'expect:asleep=0 sick=0 age=185'`. Exit `0`. Every `[state]` after an action shows the change and nothing else moved.
- **Sick, then Medicine.** Run `DRIVE --reset --log $LOG 'send:nmmmmm' 'expect:Stage: Egg -> Baby' 'send:ttttttttt' 'send:?' 'expect:poops=3 asleep=0 sick=0 age=545' 'send:t' 'send:?' 'expect:sick=1 age=605' 'send:bba' 'expect:Action: Play (refused)' 'send:bbbba' 'expect:Bar: Medicine' 'expect:Action: Medicine' 'send:?' 'expect:sick=0'`. Exit `0`.

`regress.py` runs these as `pet-stats` and `pet-sick`. Both also check that a refused action prints `(refused)` and an accepted one does not.

## Gotchas

- The pet is saved, so `--reset` brings back the last pet. `send:n` starts a new egg, and `mmmmm` hatches it. That replaces the user's pet, so copy the NVS first (see SKILL.md, Cleanup).
- The pet also ticks once per real minute. Run each recipe right after its `n` and keep it under a minute, or the exact numbers drift by one tick. The `age=` checks catch that.
- `expect:` matches a substring, and the pet fields sit in a fixed order: `stage full happy hyg energy poops asleep sick age mistakes`. Write a multi-field expect in that order.
- Each `t` is one serial char. The firmware handles one char per loop, so `send:ttt` is three separate hours.
