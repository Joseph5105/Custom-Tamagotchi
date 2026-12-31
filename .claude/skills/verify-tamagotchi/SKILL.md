---
name: verify-tamagotchi
description: Prove a change to the Custom Tamagotchi firmware works on the real M5StickC Plus SE. Flashes a test build whose serial port accepts button presses, drives the pet and Settings screens over USB serial, and saves a transcript as proof. Use after any firmware change to src/ or include/, or to repro a bug on the device.
---

# Verify the Tamagotchi on the real Stick

The firmware runs on a physical M5StickC Plus SE over USB serial. An agent can't press its buttons, so the `m5stick-c-test` build (`-DTAMA_TEST_HOOK`, see `src/input.cpp`) reads single serial characters as button events:

| Char | Event | Same as |
|---|---|---|
| `a` | A click | front button, short press |
| `A` | A hold | front button held 1 s |
| `b` | B press | right-side button |
| `p` | PWR click | left-side button, short press |
| `?` | print state | prints `[state] mode=<pet\|stats\|settings> bright=<N>% vol=<Off\|Low\|Med\|High> sel=<bright\|volume\|network\|clock\|pet\|controls\|about\|wifi\|newpass\|newegg\|none> page=<menu\|network\|clock\|pet\|controls\|about> bar=<hidden\|Feed\|Play\|Clean\|Sleep\|Wake\|Medicine\|Stats> stage=<Egg\|Baby\|Child\|Teen\|Adult\|Elder> full=<0-100> happy=<0-100> hyg=<0-100> energy=<0-100> poops=<0-4> asleep=<0\|1> sick=<0\|1> age=<minutes> mistakes=<N> epoch=<Unix s> clock=<rtc\|millis\|ntp> last=<Unix s> board=<N>` |
| `t` | time warp | the pet lives one hour at once, the same `petTick(pet, 60)` that 60 real minutes run. No button does this |
| `m` | minute warp | the pet lives one minute, `petTick(pet, 1)`. Five of them hatch a new egg. No button does this |
| `n` | new pet | `petNew(now)`, as a first boot with no save does, and saves it: an egg from M7, held in its box since the 2026-12-22 scan (`Pet: new, held`), so it lives no real time until the first `a`, `A`, `b` or `p`, or a phone action (`w`, `q`). Recipes use it to start from a known pet, then `mmmmm` to hatch it: the warps tick a held egg. While the setup question shows (11b) it is B there instead, and starts no new pet |
| `y` | yes | A at the setup question (11b): saves the setup that waits. Does nothing anywhere else |
| `f` | fast power | from now, the screen dims after 3 s, turns off after 6 s, and the Stick sleeps after 10 s, and the timer wake comes after 60 s, not an hour. Lasts through deep sleep, until a reset |
| `u` | unplugged | power acts as if on battery (`usb=0`), so the Stick deep sleeps on USB too. Lasts through deep sleep, until a reset |
| `w` | web Feed | posts `{"action":"feed"}` to the web app's POST handler, as a phone's `POST /api/action` would, without the radio. Prints `Web: 202 feed`, and the same loop applies it |
| `h` | home setup | posts the setup form for the home Wi-Fi `tama-test-nonexistent` (open, time zone `UTC0`, the made-up broker `broker.invalid` with user `stick`) to the `POST /api/setup` handler, without the radio. Prints `Setup: 202 waiting for A`, and the question "Save Wi-Fi setup? A yes, B no" shows for 60 s (11b). `y` or `a` then prints `Setup: saved tama-test-nonexistent, tz UTC0`. `n` or `b` prints `Setup: not saved, B`, and 60 s with no answer `Setup: not saved, no answer in 60 s`. A second `h` while one waits prints `Setup: 409 waiting`. A save replaces any home Wi-Fi and broker saved before, so copy the NVS first |
| `q` | MQTT Feed | hands `{"action":"feed"}` on `tama/<id>/action` to the MQTT message handler, as the broker would, without the broker. Prints `MQTT: 202 feed`, and the same loop applies it |
| `K` | update check | hands `{"cmd":"check"}` to the MQTT message handler, as the broker would. Prints `MQTT: 202 check 0`. The check runs once the screen dims (send `f` first, and it dims 3 s later): `Update: manifest <n> B, <ok\|why>, verify <ms> ms`, then `Update: available <version>` or `Update: failed, <why>`. At most one a minute: a second prints `Update: check skipped`. In the plain test build it fetches GitHub Pages, so it fails with `http 404` until 12c publishes |
| `U` | update install | hands `{"cmd":"install","version":<the version K found>}` to the same handler. The Updating screen shows, the image downloads into the other slot, and on success `Update: <version> in app1, restarting`. A refusal prints `Update: failed, <why>` and the pet screen comes back |
| `R` | update retry | `U` with `"retry":true`, as the page's Try again sends: `MQTT: 202 install <version> retry`. It may install the version that rolled back (`fwfail`), which `U` refuses with `already failed`: `Update: installing <version> after a restart, again after it didn't start`. Every other refusal still holds |
| `X` | save from a newer firmware | saves the pet, then rewrites its save's version byte as 3 (CRC fixed), as a newer firmware's save that this one can't read: `Test: pet saved as v3`. Reset at once: the next boot prints `Pet: save unreadable (33 B, v3), kept as petold`, then `Pet: new, held`. A save of a changed pet before the reset writes version 2 back |
| `O` | petold readable | rewrites `petold`'s version byte as 2 (CRC fixed), as if this firmware were the newer one: `Test: petold saved as v2`, or `Test: petold missing, not saved as v2`. The next boot prints `Pet: restored from petold`, with the kept pet, not held |
| `T` | update timing | streams the first 1,371,328 bytes of `mozilla.github.io/pdf.js/build/pdf.worker.mjs` through the Pages roots into the other slot, then throws them away: `Update: timing <n> of 1371328 B from mozilla.github.io in <ms> ms, heap_min <bytes>, block <bytes>` |
| `r` | read a note | marks the newest unread note read, as 13c's Read will (13b). Prints `Notes: read, read=<id>, notes=<unread>`, or `Notes: none to read` |
| `V` `J` `Z` `H` `L` | scene and test keys | see `features/README.md` |
| `v` | voice message | feeds the 12 kHz spike clip to the MQTT message handler as a voice message, one chunk a loop, as the broker would (15b): 30 `Msg: <took>, voice chunk <i> of <id>, ...` lines, then `Voice: new <id>, chime`. See [`features/voice.md`](features/voice.md) |
| `l` | listen | plays the kept voice and marks it heard, as A does while its bubble shows: `Voice: play ...`, `Voice: listen <id>, heard=<id>`, then `Voice: done ...`. With none kept, `Voice: none to listen` |
| `1` `2` `3` | voice spike | plays 15a's spike clip, one phrase at 8, 12 and 16 kHz, through the SPK2 Hat at the volume setting: `Voice: play <rate> Hz, <samples> samples, <ms> ms, <bytes> B, vol <0-255>`, then `Voice: done <rate> Hz, <ms> ms after play, loop_max <ms> ms, dry <n>`. `dry` above 0 is a gap you can hear. A new key cuts off the clip playing (ARCHITECTURE.md, Notes from 15a) |
| `s` | screenshot | prints the canvas as the last loop drew it, between `[shot begin] w=135 h=240 scene=<name\|none> t=<ms>` and `[shot end] crc=<8 hex digits>`. A scene frame's header adds `at=<ms into the scene> props=<prop>:<x>,<y>/...`. `tools/shot.py` turns it into a PNG. Use drive.py's `shot:` step |

`[state]` fields added in M5: `epoch=` is the clock's time (local time counted as Unix seconds), `clock=rtc` when that time came from the RTC and `millis` when the RTC had none, `last=` is the pet's `lastTickEpoch`, and `board=` is `M5.getBoard()` (4 is M5StickCPlus).

`[state]` fields added in M6: `power=<awake|dim|off>`, `usb=<0|1>` (power counts the Stick as on USB power), `usb_ma=` (current in from USB) and `bat_ma=` (battery current, + charging, − discharging), both read from the AXP192. The hook's chars are not button presses: they never wake the screen or restart the idle time.

`[state]` fields added in M7: `form=<Egg|Baby|Child|Teen|Golden|Tabby|Scruffy|Elder>`, `sound=<0|1>` (a melody is playing), `bob_ms=` and `loop_ms=`, the longest gap between two bobs of the pet and between two runs of `loop()` since the last `[state]`. Reading `[state]` resets those two, so a read before and one after a jingle bound every gap while it played.

`[state]` fields added in M8: `wifi=`, `ip=<192.168.4.1|none>`, `sta=` (devices joined to the Stick's Wi-Fi now), `heap=` and `heap_min=` (free heap now, and its lowest since boot). In Local, the test build's `Wi-Fi: local Tamagotchi-XXXX 192.168.4.1 pass <password>` line carries the password for `web_check.py`. `drive.py` masks it as `pass ********` everywhere it prints or logs.

`[state]` fields changed in 10a: `wifi=<off|local|online>` (it was `0|1`), the mode running. `ip=` is the home Wi-Fi's address while Online is joined. `clock=` gained `ntp`, when NTP set the clock since the boot. The test build never prints the home Wi-Fi's password or the broker's password.

`[state]` fields added in 9a: `scene=<feed|none>` (the action scene playing, from 9b) and `fps=` (canvas pushes in the last second, about 2 on the idle pet screen, 20 or more in a scene). A scene drops short presses of A, B and PWR, so wait it out (1.5 s for Feed) before the next press. See [`features/scenes.md`](features/scenes.md).

`heap_min=` changed, and `heap_block=` added, in the heap-floor fix: `heap_min=` is the lowest free heap since the last Wi-Fi mode change (boot counts as one), not since boot. Each change prints `Heap: <off|local|online> lowest <bytes>`, the mode it leaves and its lowest, teardown included, so a check can still hold Online's TLS handshake to the floor after the Stick moves on. `heap_block=` is the largest free block now. Both builds print both.

`[state]` field added in 10b: `mqtt=<off|wait|up>`, the broker link. `off` when Online isn't joined or no broker is saved, `wait` until the next connect, `up` while connected. Neither build prints the broker's host, user, or password: the host's first label is the cluster's id. Both builds print it, so it comes before the test build's `scene=` and `fps=`.

`[state]` fields added in 12b: `fw=` (the running version, such as 10300) and `upd=<idle|check|avail|down|verify|fail>`, the update's phase. Each boot prints `Update: slot <app0|app1>[ pending verify], floor <fwfloor>, from <host>`. A new image prints `Update: <version> marked valid` once healthy, and `Update: floor <version>` when the floor rises.

`[state]` fields added in 13b: `notes=` (unread notes kept) and `read=` (the newest read note's id, 8 hex digits, `00000000` for none), after `upkey=`. Both builds print them. Boot prints `Notes: <k> kept, <u> unread, loaded in <ms> ms`, and each chunk on `tama/<id>/msg` a `Msg:` line. See [`features/messages.md`](features/messages.md).

`[state]` field added by the 2026-12-22 scan: `held=<0|1>`, after `read=`. 1 while the pet is a new egg still in its box, which lives no real time. Both builds print it.

`[state]` field added with the Language setting: `lang=<en|zh>`, after `heard=`. Both builds print it. A on Settings' Language entry prints `Settings: lang=<en|zh>`, and every screen draws in that language. See [`features/settings.md`](features/settings.md).

`[state]` fields added in 15b: `voice=` (the kept voice message's id, 8 hex digits, `00000000` for none) and `heard=` (the same id once she has listened, else `00000000`), after `held=`. Both builds print them, and `scene=talk` while a voice plays. Boot prints `Voice: kept <id>, heard|unheard, <n> B, loaded in <ms> ms` or `Voice: none kept, ...`. See [`features/voice.md`](features/voice.md).

Each accepted char echoes `[hook] <c>`. The firmware handles one char per loop, so `send:bbb` is three separate presses. The default `m5stick-c` build compiles none of this.

Throughout, `DRIVE` is this shell function. Define it at the start of every Bash call, because shell state doesn't carry over. Use a function, not a variable: zsh doesn't split `$VAR` into words.

```bash
DRIVE() { ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/drive.py "$@"; }
```

Run everything from the repo root. `drive.py` finds the first `/dev/cu.usbserial-*` port, opens it, and runs steps in order: `send:<chars>`, `expect:<text>` (default timeout 3 s, `--timeout` to change), `wait:<secs>`, `shot:<path.png>` (send `s`, check the dump, save the PNG). `--reset` restarts the Stick first and waits for `Booted: kitty!`. `--hold S` keeps it in reset for S seconds first: the CPU stops and loses `millis()`, but the RTC keeps counting, as if the Stick were off. `--log FILE` appends the transcript. Exit `0` = every expect matched, `1` = an expect timed out or a shot was bad, `2` = no port or port busy. Quote steps that contain `?` or `[`, because zsh treats them as globs.

## Launch

1. The Stick must be plugged in with a data cable and powered on. `ls /dev/cu.usbserial-*` must list a port. If none shows up, stop and ask the user to plug it in and press PWR once. Don't guess a port.
2. Build and flash the test build:
   ```bash
   PLATFORMIO_SETTING_ENABLE_TELEMETRY=no ~/.platformio/penv/bin/pio run -e m5stick-c-test -t upload
   ```
   Ready when the output ends with `[SUCCESS]`. Flashing resets the Stick.
   The test build plays sound at the saved volume, like the normal build. `sound=` reads 1 while a melody plays.
3. Wait for boot: `DRIVE --reset 'send:?' 'expect:[state] mode=pet'`.

For a compile-only check without the device, use `pio run -e m5stick-c -e m5stick-c-test`. It proves the code builds and nothing more.

## Doctor

Read-only. Run it first, and again whenever something looks off:

```bash
ls /dev/cu.usbserial-* && DRIVE 'send:?' 'expect:[state]'
```

- Exit `2`, "no Stick found": unplugged, powered off, or a charge-only cable.
- Exit `2`, "cannot open": another program holds the port, usually `pio device monitor` or the VS Code serial monitor. Ask the user to close it. Don't kill it yourself.
- Exit `1` after `[hook]` never appears: the Stick runs the normal build. Flash the test build (Launch step 2).
- Exit `1` with no output at all: the Stick may be in deep sleep or off. `--reset` wakes a sleeping Stick. If that prints nothing either, ask the user to press PWR.

## Drive

Recipes for each feature are in [`features/`](features/README.md). Start with the README there. Every recipe starts from a fresh boot (`--reset`) on the pet screen, and most then start a new pet and hatch it (`send:nmmmmm`).

To check that a refactor changed nothing, run every recipe at once. It takes about 15 minutes. Wrap it in `caffeinate -dimsu`, so the Mac can't sleep under it:

```bash
~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/regress.py
```

It prints one `PASS`/`FAIL` line per recipe, exits `0` only if all pass, and saves the transcript to `.claude/verify-evidence/regress-<timestamp>.log`. The log's first line is the git commit it ran against (`git rev-parse --short HEAD`, plus `-dirty` with uncommitted changes). When you add a recipe to `features/`, add it to `regress.py` too. `--only wifi-toggle,web-action` runs just the named recipes, with the same NVS copy and write-back. That is a check while you work, not the PR's evidence.

The web app's HTTP side needs this Mac on the Stick's own network, so it has its own script. It turns the Stick's Wi-Fi on, joins it once, checks the API, the page, the setup form, bad requests, the heap, and the bob while a client polls, then turns the Stick's Wi-Fi off and puts the Mac back on its network. The Mac is off its network for about a minute, and so is every other session on this Mac. Run it only while you hold the Stick, and no more often than you need. Without `--join`, join the Stick's network by hand first. Last, with the Mac back on its network, it sends the Stick Online to the home Wi-Fi it saved, which doesn't exist, and checks that the join fails safely. See [`features/wifi.md`](features/wifi.md) and [`features/wifi-modes.md`](features/wifi-modes.md).

```bash
~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/web_check.py --join
```

`web_check.py`'s `setup-password-not-on-serial` greps the raw serial lines, which `drive.py` keeps in memory (`RAW_LINES`) before it masks `pass <x>`, and the transcript too. Grepping only the masked transcript would miss a password the Stick printed after `pass `.

The MQTT side of Online has its own script too, and a venv for its one dependency. It reads the broker host and both logins from `.claude/online.env` (git-ignored) and prints none of them. Make the venv once:

```bash
python3 -m venv .claude/mqtt-venv && .claude/mqtt-venv/bin/pip install paho-mqtt==2.2.0 pyserial==3.5
```

Without `--stick` it checks the broker from this Mac on throwaway topics, with no Stick. With `--stick` it checks the firmware on the broker, which needs the Stick Online and joined to the operator's home Wi-Fi. See [`features/mqtt.md`](features/mqtt.md).

```bash
.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/online_check.py [--stick]
```

Updates over the internet (12b) have their own script. It builds three test images pointed at an HTTPS server on this Mac, with a throwaway CA and signing keys made for the run, flashes the first, and runs every install and refusal case on the Stick with the user's pet, Online on the home Wi-Fi. At the end it flashes the normal build of `--final` (a checkout of `main`), writes the NVS copy back, and checks it. See [`features/ota.md`](features/ota.md).

```bash
~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/ota_check.py --final <checkout of main>
```

Notes from the phone (13b) have a script too, in the MQTT venv above. It sends notes with the `phone` login as the page will, to the Stick Online, and copies nothing from NVS. See [`features/messages.md`](features/messages.md).

```bash
.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/msg_check.py
```

Voice messages (15b) have two more. `voice_check.py`, in the MQTT venv, sends a clip with the `phone` login as the page does and watches the retained state for `voice` and `heard`. `--port` adds the Stick's lines and presses `l`. `voice_page_check.py` runs the page's recorder in headless Chrome with a fake microphone, with no Stick, broker, or secrets. See [`features/voice.md`](features/voice.md).

```bash
.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/voice_check.py [--clip F] [--port P] [--heard-wait S]
<python with playwright> .claude/skills/verify-tamagotchi/scripts/voice_page_check.py
```

The page online (10c) has a script that needs no Stick. A fake Stick on the real broker publishes a pet and answers actions, and headless Chrome runs the page at its GitHub Pages URL, served from this checkout. It reads `.claude/online.env` too, and its venv adds Playwright. See [`features/online-page.md`](features/online-page.md).

```bash
python3 -m venv .claude/page-venv && .claude/page-venv/bin/pip install paho-mqtt==2.2.0 playwright==1.66.0
.claude/page-venv/bin/python .claude/skills/verify-tamagotchi/scripts/page_check.py
```

`page_link_check.py` needs no broker and no secrets. It runs the page with the real `mqtt.min.js` against a broker faked inside the page, and over HTTP with scripted replies. It checks a refused subscribe, a new login, a drop during the search, a state with no `can`, and overlapping polls.

```bash
<python with playwright> .claude/skills/verify-tamagotchi/scripts/page_link_check.py
```

The recipes overwrite the user's pet, so `regress.py` saves it first. Before any recipe, esptool copies the NVS partition (`0x9000`, 20 KB: the settings and the pet save) to `regress-<timestamp>-nvs.bin`. At the end it puts the brightness and volume back through Settings, then writes the NVS copy back and reads it again before any boot (`-nvs-readback.bin`). The two sha1s must match, and the log records both. The last two lines, `restore` and `restore-pet`, check that the user's settings and the same pet came back. The pet then catches up on the minutes the run took, as it would after being off. After that verified restore, it deletes both `.bin` files: once a home Wi-Fi or a broker is saved, they hold those passwords in plain text, and the Stick already holds the same bytes. The log keeps the sha1s. `web_check.py` and `online_check.py --stick` restore and delete the same way. If the run dies halfway, the copy stays, so put the pet back by hand:

```bash
~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> write-flash 0x9000 .claude/verify-evidence/regress-<timestamp>-nvs.bin
```

The save mirror (ARCHITECTURE.md § 10) keeps the pet, `held` and `fwfloor` in 0x3FE000 to 0x3FFFFF. It brings them back only when NVS has no `pet` and no `petold`, so an NVS copy written back keeps its own pet, and the mirror follows it at that boot's save. Erasing NVS alone (`erase-region 0x9000 0x5000`) now restores the last pet: `Pet: restored from the mirror`. To start from nothing, erase `0x3FE000 0x2000` too.

## Security check

Every change also passes [`features/security.md`](features/security.md): run `python3 tools/security-check.py --secrets`, and answer its seven questions with evidence in the PR. A change isn't verified until both are done.

## Evidence

- Save each run's transcript with `--log .claude/verify-evidence/<feature-id>-$(date +%Y%m%d-%H%M%S).log`. The directory is gitignored with the rest of `.claude/`. Create it if missing.
- A proof has three parts: the input sent (`>>` lines), the firmware's response (`<<` lines such as `BtnA: hop`), and a `[state]` line read after the action. For anything saved to flash, the proof also needs a `[state]` read after `--reset`.
- The serial text can't show the screen, but a shot can. For a still frame (sprite, layout, colors), take a shot with `shot:<path.png>`, check its pixels in a recipe, and read the PNG yourself. Motion, sound, and how the panel looks to an eye still need the user to look at the Stick. Say so in the report.
- Don't call firmware internals or add test-only shortcuts. Drive through the same button events a user would make.

## Cleanup

1. Undo setting changes the run made (see each recipe), so the user's saved brightness and volume come back.
2. A hand-driven recipe that sends `n` replaces the user's pet. Copy the NVS first (`esptool --port <port> --after no-reset read-flash 0x9000 0x5000 <file>`) and write it back afterward, as `regress.py` does. `regress.py` needs no extra step.
3. Flash the normal build back so the Stick ignores stray serial input. Until the v1.3.0 release has been installed over the internet, flash only a 1.2.0 build (such as main before PR #41): any 1.3.0 build raises `fwfloor` and blocks that first update (ARCHITECTURE.md, 12c notes).
   ```bash
   PLATFORMIO_SETTING_ENABLE_TELEMETRY=no ~/.platformio/penv/bin/pio run -e m5stick-c -t upload
   ```
   `include/update_key.h` holds the real signing key's public half (since 2026-12-17). If it ever holds a test key again, `tools/test_key_guard.py` fails the normal build unless `ALLOW_TEST_KEY=1`, so a Stick on a test key isn't given away by mistake. The boot line `Update key: TEST` and `upkey=test` in `[state]` show which key a Stick holds.
4. Keep everything in `.claude/verify-evidence/`. `drive.py` closes the port when it exits, so no processes are left behind.

## Gotchas

- In a Claude Code session with the Bash sandbox, both tools need the sandbox off. `pio` fails with `Operation not permitted` on `~/.platformio/*.lock`, and its telemetry host is blocked, so also set the telemetry env var shown above. `drive.py` gets `Operation not permitted` on `/dev/cu.usbserial-*`, which its error message wrongly reports as a busy port. Only `drive.py` with no Stick plugged in, or `--help`, works inside the sandbox.
- The pet is saved. `--reset` brings back the same pet, not a new one. Start a recipe with `send:n` when it needs a known pet. Since M7 a new pet is an egg that takes no care and hatches 5 minutes later, so follow `n` with `mmmmm` before feeding or playing. Since the 2026-12-22 scan the egg is held until the first press or phone action, so a recipe that counts real minutes (a `--hold`, a deep sleep) must press a button first.
- This Stick's RTC came never set (month 0 and the voltage-low flag), so every read failed until Set clock first wrote it on 2026-12-13. Since then `clock=rtc`. If `[state]` ever shows `clock=millis`, the RTC lost its time: set it again with Set clock. Don't assert on the time of day itself.
- Opening the serial port resets this Stick (seen 2026-12-13), even though `drive.py` sets DTR and RTS low. A run without `--reset` still starts with a boot.
- Keep the Mac awake for long runs. A sleeping Mac stretches `wait:` and `--hold` (a 130 s hold once took 10 minutes, and on 2026-12-13 another took 15 under `caffeinate -i`, while the Mac cycled through dark wakes). `regress.py` runs `caffeinate -i -s` for itself (`-s` only holds on AC power). Wrap your own long `drive.py` runs in `caffeinate -i -s`, and check `pmset -g log | grep -E ' (Sleep|DarkWake) '` when a run's times look stretched.
- esptool reads the NVS at its default 115200 baud. At 1500000 the read failed with "No more data to read from the serial port".
- There is one Stick and one serial port, so two runs can't share it. Never run two `drive.py` at once.
- Runs make noise: the test build beeps at the saved volume, as the normal build does.
- From milestone 6 the screen dims after 30 s without a button press and goes dark after 60 s, and the first press after that only wakes it (`Power: awake`). A recipe that pauses 30 s or more between presses must expect that. On USB the Stick never deep sleeps unless the hook's `u` says so.
- Holding PWR for about 6 s powers the Stick off. The hook only sends a click, but a human holding PWR during a run turns it off.
- With Wi-Fi on, a shot of Settings shows the Wi-Fi password, in the PNG and in the logged dump. `drive.py` masks it in text, not in pixels. Don't keep or share such a shot.
- A shot holds its loop while the dump prints, about 0.3 s for the pet screen and 1.3 s for Settings. Read `loop_ms=` before the shot or a second after it, not across it.
