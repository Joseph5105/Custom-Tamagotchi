# Wi-Fi modes, home Wi-Fi setup, and the clock over NTP

The **Net** entry on Settings' Network page steps through three Wi-Fi modes: Off, Local, and Online. Only one runs at a time. Local is the Stick's own WPA2 network and its page at 192.168.4.1, as in M8 ([wifi.md](./wifi.md)). The local page has a setup form for the home Wi-Fi's name and password, a time zone, and the broker's host, user, and password (for 10b). `POST /api/setup` saves them in NVS. Online joins the saved home Wi-Fi as a station, shows the network, the status, and the address in Settings, and retries a failed join after 15 s, then 30 s, doubling up to 10 minutes. Once it has an address, it sets the clock over NTP in the saved time zone, and the pet's last tick moves by the same step, so the pet lives no jump. The mode is saved. M8's saved Wi-Fi on loads as Local.

## Sub-features

- `wifi-modes`: the hook's `h` saves the home Wi-Fi `tama-test-nonexistent`, a network that doesn't exist. From Off, A prints `Wi-Fi: local ...`, A again `Wi-Fi: online, joining tama-test-nonexistent`, and `[state]` shows `wifi=online ip=none sta=0`. That loop takes at most 400 ms (`loop_ms`). Then `Wi-Fi: can't join tama-test-nonexistent: not found, retry in 15 s`, `Wi-Fi: joining tama-test-nonexistent, try 2`, and `... retry in 30 s`. No loop takes more than 400 ms, and `heap_min` stays above 60 KB. A goes to Off (`Wi-Fi: off`), and the heap comes back within 1 KB. Local still works after it. Online survives a reset, and on battery (`u`, `f`) the Stick prints `Wi-Fi: off` before `Power: sleep`.
- `ntp`: with the user's own home Wi-Fi saved, Set clock first moves the clock an hour. Online then prints `Wi-Fi: joined <network> as <address> in <ms> ms` and `Clock: ntp <date> <time>, step <s> s`. `[state]` shows `clock=ntp`, `epoch=` within 2 s of the Mac's local time, and the same `age=`: the pet lived no hour. Without the user's home Wi-Fi, only the offline half runs: a join that fails never sets the clock. **The live half needs the operator's home Wi-Fi.**
- `web-setup`: over real HTTP, `web_check.py` posts the setup form. A missing field, a Wi-Fi name over 32 bytes, a password of 1 to 7 bytes, or a time zone that isn't POSIX gets 400, and a body over 256 bytes gets 413. `GET /api/setup` gets 405. A good form gets 202 `{"ok":true,"confirm":"on the Stick"}` and the question on the Stick, a second one 409, and A prints `Setup: saved tama-test-nonexistent, tz PST8PDT,M3.2.0,M11.1.0` (11b). The form's passwords never show on serial.
- `online-fails-safely`: `web_check.py` runs `wifi-modes`' Online checks again with the setup it posted over HTTP.
- `wifi-migration`: a Stick whose NVS holds M8's `wifi=1` boots with `Settings: wifi=1 moved to wifimode=local` and starts Local. The next boot prints no such line. M8, flashed back, then boots with Wi-Fi off, because the old key is gone. Checked once by hand (Notes from 10a), not in `regress.py`.
- `setup-from-phone`, `online-at-home`: the form on a phone, and Online on the operator's home Wi-Fi. **Needs a human.**

`[state]` fields changed in 10a: `wifi=<off|local|online>` (was `0|1`), and `clock=` gained `ntp`, when NTP set the clock since the last boot. `[settings]` ends in `| wifi=<off|local|online>`. The hook gained `h`, a setup form post without the radio.

## How to get to it (user POV)

- Hold A for Settings, press B twice to reach Network, press A, then A again on Net to step Off, Local, Online.
- In Local, join `Tamagotchi-XXXX` from a phone, open `http://192.168.4.1`, and open **Home Wi-Fi setup, for Online** at the bottom. Type the home Wi-Fi's name and password. The time zone fills in from the phone's zone when the page knows it. The broker fields can stay empty until 10b. Tap **Save on the Stick**.
- Step Net to Online. The rows below show the network, its status (`joining`, `joined`, `retry in 25 s`, or `not set up`), and the address, or the problem when a join failed (`not found`, `bad password`, `no answer`, or `failed`). Settings' Clock shows the date NTP set.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `LOG=.claude/verify-evidence/wifi-modes-$(date +%Y%m%d-%H%M%S).log`
- `h` replaces the user's saved home Wi-Fi. Copy the NVS first (SKILL.md, Cleanup).

- **Modes.** Run `DRIVE --reset --timeout 25 --log $LOG 'send:h' 'expect:Setup: 202 waiting for A' 'send:y' 'expect:Setup: saved tama-test-nonexistent' 'send:A' 'send:bba' 'expect:Settings: page network' 'send:a' 'expect:Wi-Fi: local' 'send:a' 'expect:Wi-Fi: online, joining tama-test-nonexistent' 'send:?' 'expect:wifi=online ip=none' 'expect:retry in 15 s' 'expect:try 2' 'expect:retry in 30 s' 'send:a' 'expect:Wi-Fi: off' 'send:p' 'expect:Settings: menu' 'send:p' 'expect:Close settings'`. Exit `0`.
- **Everything.** `regress.py --only wifi-modes,ntp` runs both recipes with the NVS copy and write-back. `web_check.py --join` runs `web-setup` and `online-fails-safely`.
- **NTP, live.** On the operator's home Wi-Fi only: run setup from a phone with the real network and the time zone this Mac uses, then `regress.py --only ntp`. Its line reads `PASS ntp joined ...` with the step and the offset from this Mac. `PASS ntp offline only` means the Stick had no home Wi-Fi of the user's.

## Gotchas

- Going from Local to Off passes through Online, since A steps the modes in order. With a home Wi-Fi saved, that pass starts a join, and the next A stops it.
- The test build never prints the home Wi-Fi's password or the broker's password. `web_check.py` posts the form from a file, so its transcript doesn't carry the password either, and it fails if the password shows up anywhere in the transcript.
- A wait of 30 s or more in Settings dims the screen, and the next press only wakes it. `regress.py`'s `wake()` spends that press on B.
- The ntp recipe compares the Stick's `epoch=` with this Mac's local time. Save the same time zone in setup as this Mac uses, or the check is off by the zones' difference.
- NTP keeps the RTC right while Online is joined: SNTP syncs again every 3 hours (ESP-IDF's `CONFIG_LWIP_SNTP_UPDATE_DELAY`), and each sync steps the clock and the pet's last tick together. At a DST change the Stick's clock takes the hour at the next sync, up to 3 hours later, and the pet neither gains nor loses it.
- The first radio start since boot keeps about 20 KB of heap for good (Notes from 8). A heap check before and after Online must start from an Off that already ran a mode once, as `online_fails()` does.
