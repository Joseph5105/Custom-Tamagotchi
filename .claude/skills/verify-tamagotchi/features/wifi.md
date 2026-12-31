# Wi-Fi and the web app

The **Net** entry on Settings' Network page steps Off, Local, and Online (10a, [wifi-modes.md](./wifi-modes.md)). This file covers Local, the Stick's own Wi-Fi network. It is off by default, and the mode is saved. In Local, the Stick runs a WPA2/WPA3 access point (transition mode with protected management frames, since 11c: a WPA3 device joins with SAE, a WPA2-only one with the same password) named `Tamagotchi-XXXX` (the last 4 hex digits of its MAC) at 192.168.4.1, with a 10-character password made once per Stick and shown on Settings' Network page while Wi-Fi is on. A phone or laptop that joins it can open `http://192.168.4.1`: a page that shows the pet's stats, stage and form, and has a button per care action. The page reads `GET /api/pet` every 3 s. Each button posts `{"action":"feed"}` (or snack, play, clean, sleep, wake, medicine) to `POST /api/action`, which queues it. The next loop applies it through the same `petAct()` as A on the bar, with its jingle and save, and an egg or a sleeping pet refuses it the same way. A joined phone keeps the Stick out of deep sleep. With none joined, idle on battery still ends in deep sleep, and the wake turns Wi-Fi back on.

## Sub-features

- `wifi-toggle`: A on the Network page's Net prints `Wi-Fi: local Tamagotchi-XXXX 192.168.4.1` and `[state]` shows `wifi=local ip=192.168.4.1`. Two more presses go through Online to `Wi-Fi: off` and `wifi=off ip=none`. PWR twice (the menu, then the pet) closes Settings and saves the mode, and a boot in Local prints `Wi-Fi: local` before `Booted: kitty!`.
- `wifi-heap`: in Local, `heap=` and `heap_min=` stay above 60 KB. Each off returns `heap=` to the same level.
- `web-flood-heap` (in `web_check.py`): this Mac sends 1400-byte UDP datagrams at the Stick as fast as it can for 4 s. A GET still answers, nothing restarts, and `heap_min` stays above 60 KB. The Wi-Fi driver holds at most 8 frames each way (`WIFI_FRAME_BUFFERS`). With ESP-IDF's default 32 the same flood took the heap to 43,872 B.
- `online-heap` (in `web_check.py`, when the Stick booted Online): the `Heap: online lowest` line printed at the switch to Local stays above 60 KB.
- `wifi-start-stall`: starting the access point holds the loop that does it for 250 to 340 ms (the radio's start). The loops after it are back to about 34 ms.
- `wifi-sleep`: Local, no phone, on battery (`u`, `f`): `Power: dim`, `Power: off`, then `Wi-Fi: off` and `Power: sleep`. The next boot prints `Wi-Fi: local` again.
- `web-action`: the hook's `w` posts `{"action":"feed"}` through the POST handler without the radio: `Web: 202 feed`, then `Action: Feed` and `Saved: change` in the same loop. A sleeping pet or an egg prints `Action: Feed (refused)`. With Wi-Fi on, `bob_ms=` stays 500 to 560 and `loop_ms=` under 100, before and through the jingle.
- `http-api`, `phone-keeps-awake`: the HTTP side, which needs this Mac joined to the Stick's network. `web_check.py` checks it: `/api/pet` equals `[state]`, POST Feed changes both, bad requests get 400, 404, 405 or 413 and change nothing, the bob holds while a client polls, and a joined phone (`sta=1`) keeps the Stick awake on battery.
- `page-look`: the page on a phone. **Needs a human.**

`[state]` fields added in M8: `wifi=` (`off|local|online` since 10a, `0|1` before), `ip=<192.168.4.1|none>` (Online's address in Online), `sta=` (phones and laptops joined now), `heap=` and `heap_min=` (`ESP.getFreeHeap()` and the lowest it has been since the last Wi-Fi mode change; since boot before the heap-floor fix). `heap_block=` (the largest free block) came with that fix. `sel=` gained `wifi`, and `newpass` in 11b. `[settings]` ends in `| wifi=<off|local|online>`.

## How to get to it (user POV)

- Hold A for Settings, press B twice to reach Network, and press A. Net is first: press A. It reads Local, and the rows below show the network's name, its password, the address to open, and how many devices joined.
- On a phone, join `Tamagotchi-XXXX` with that password, then open `http://192.168.4.1`. The page shows the pet and refreshes itself. Buttons the pet can't take right now are grey.
- Press A twice more, through Online, to turn Wi-Fi off. With a phone joined, the Stick stays awake with its radio on, and the battery lasts roughly an hour (an estimate from the current it draws on USB).

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/wifi-$(date +%Y%m%d-%H%M%S).log`

- **Toggle.** Run `DRIVE --reset --log $LOG 'send:A' 'expect:Open settings' 'send:bba' 'expect:Settings: page network' 'send:a' 'expect:Wi-Fi: local' 'send:?' 'expect:wifi=local ip=192.168.4.1' 'send:a' 'expect:Wi-Fi: online' 'send:a' 'expect:Wi-Fi: off' 'send:p' 'expect:Settings: menu' 'send:p' 'expect:Close settings'`. Exit `0`. It leaves Wi-Fi off, as it found it.
- **Web action.** This replaces the user's pet: copy the NVS first (SKILL.md, Cleanup). `DRIVE --reset --log $LOG 'send:nmmmmm' 'expect:Stage: Egg -> Baby' 'send:w' 'expect:Web: 202 feed' 'expect:Action: Feed'`.
- **HTTP.** `~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/web_check.py --join`. It turns the Stick's Wi-Fi on, joins this Mac to it once, runs the checks, then turns the Stick's Wi-Fi off and puts the Mac back on its own network. The Mac is off its network for about a minute. Without `--join`, join the Stick's network by hand first. It copies the NVS first and writes it back at the end. Transcript: `.claude/verify-evidence/web-check-<timestamp>.log`. Its `ap-wpa3` line records the security macOS joined with, read from `system_profiler SPAirPortDataType`. macOS spells the Stick's network `pairport_security_mode_wpa3_transition`, with no leading `s`. A Mac can't be told to join with WPA2 only (`networksetup -addpreferredwirelessnetworkatindex … WPA2` writes the System keychain and pops a macOS admin prompt, so never run it from a script; `-setairportnetwork`, which `web_check.py` uses, joins with no prompt), so no script proves the WPA2 side.

`regress.py` runs `wifi-toggle`, `wifi-sleep`, and `web-action`. `web_check.py` runs the rest.

**Needs a human.** Turn Wi-Fi on, read the name and password off the Stick, join from a phone, and open `http://192.168.4.1`. Check the page fits the phone, the stats match the Stick's Stats screen, and Feed fills the bar and plays the Stick's jingle.

## Gotchas

- The test build prints the password after `pass` in its `Wi-Fi: local` line, for `web_check.py`. `drive.py` masks it in every transcript and on screen. Don't paste raw serial output from `pio device monitor` anywhere. The normal build never prints it.
- The first time Wi-Fi turns on, the Stick makes its password and saves it in NVS (`tama/wifipass`). An NVS copy restored from before that brings back a Stick with no password, and the next start makes a new one.
- The first start keeps about 19 KB for good (the network stack stays set up). Later on and off cycles return `heap=` to the same level.
- `bob_ms=` only counts while the pet screen draws. Web requests are not button presses, so the screen still dims at 30 s and turns off at 60 s. Press a button before reading the bob.
- `w` works with Wi-Fi off too: it calls the POST handler directly. Only `web_check.py` proves the HTTP path.
- With the hook's `u`, a joined phone keeps the Stick awake. Without one, it sleeps 10 s after `f` and the access point goes away, which takes a joined Mac off it.
