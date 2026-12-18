# The MQTT link and the check-in

In Online, once the Stick joins the home Wi-Fi, it connects to the broker saved by the setup form: MQTT over TLS on port 8883, checked against DigiCert Global Root G2 in the firmware. It publishes the pet on `tama/<id>/state` (retained, on each change and every 60 s), takes actions from `tama/<id>/action` (QoS 1, persistent session) through the same parser as `POST /api/action`, and keeps `tama/<id>/online` at `1`, with a Last Will of `0`. `<id>` is 8 characters the Stick picks once. A failed connect waits 15 s, doubling to 10 min. On battery, each timer wake in Online checks in: it joins, connects, takes the queued actions, publishes the state, and sleeps again, at most 7 s after boot. The Stick shows nothing new.

## Sub-features

- `mqtt-action`: the hook's `q` hands `{"action":"feed"}` to the MQTT message handler, as a message on `tama/<id>/action` would arrive. It prints `MQTT: 202 feed` and `Action: Feed`, and the pet's fullness goes 65 to 90. Online with the made-up network keeps `mqtt=off`, `heap_min` stays above 60 KB, and Local still takes `w` after it.
- `checkin-offline`: with the made-up network and a made-up broker saved (`h`), Online, and the Stick on battery (`u`, `f`), each timer wake prints `Wi-Fi: online, joining tama-test-nonexistent`, then `Check-in: ended at <ms> ms, wifi retry in 15 s, mqtt=off` once the join fails, and `Power: sleep` within 8 s of `Wake: timer`.
- `broker`: `online_check.py` without `--stick` checks the broker from this Mac, on throwaway topics: the firmware's root verifies the broker and ISRG Root X1 alone doesn't, both logins work (TLS 8883 and WSS 8084 `/mqtt`), a wrong password is refused, a retained state reaches a new subscriber, a QoS 1 action waits for a persistent session, and a dropped client gets its Will.
- `stick-live`: `online_check.py --stick` checks the firmware on the broker: the state matches `[state]`, `online` reads 1, a published feed prints `Action: Feed` and a new state follows, `{"action":"dance"}` prints `MQTT: 400 -` and changes nothing, `heap_min` stays above 60 KB, the connect's loop stall is at most 3 s, a feed sent while the Stick sleeps applies at the timer wake within 8 s, and `online` reads 0 within 90 s of a reset held down. **Needs the operator's home Wi-Fi.**

`[state]` gained `mqtt=<off|wait|up>` at the end: `off` when not joined or no broker is saved, `wait` until the next connect, `up` while connected. The hook gained `q`. `h` now saves a made-up broker too (`broker.invalid`, user `stick`), so the check-in has a broker to wait for.

## How to get to it (user POV)

- In Local, open the page's **Home Wi-Fi setup, for Online** and fill in the home Wi-Fi, the broker host, and the `stick` login from the EMQX console. Save, then step Net to Online.
- Nothing changes on the Stick's screen. A broker client subscribed to `tama/<id>/#` sees the pet. Serial prints `MQTT: up as tama-<id> in <ms> ms, heap <bytes>`.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `h` replaces the user's saved home Wi-Fi and broker. Copy the NVS first (SKILL.md, Cleanup), or use `regress.py --only mqtt-action,checkin-offline`, which copies and restores it.
- For `online_check.py`, the venv from SKILL.md and `.claude/online.env`.

- **Offline, by hand.** `DRIVE --reset --timeout 25 --log $LOG 'send:h' 'expect:Setup: 202 waiting for A' 'send:y' 'expect:Setup: saved tama-test-nonexistent' 'send:q' 'expect:MQTT: 202 feed' 'expect:Action: Feed' 'send:?' 'expect:mqtt=off'`. Exit `0`.
- **Offline, as evidence.** `regress.py --only mqtt-action,checkin-offline`.
- **Broker.** `.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/online_check.py`. Every line reads `== PASS`, except that a `rule-*` line reads `== NOT SET` while the operator hasn't set the broker's topic rules in the EMQX console (ARCHITECTURE.md §15). NOT SET doesn't fail the run, and the last line counts them. A `rule-*` FAIL means a rule denies something a login needs. The rule probes read MQTT 5 reason codes (`0x87` Not authorized) on throwaway topics, and `rule-phone-sub-#` passes before any rule is set, because EMQX itself refuses a bare `#`. With `HER_USER` and `HER_PASS` in `.claude/online.env`, the `her` login (M14) gets the phone's probes.
- **Live.** With the operator's home Wi-Fi and the broker saved through the setup form, and Net on Online: `.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/online_check.py --stick`. It takes about 5 minutes and restores the NVS.

## Gotchas

- Serial never prints the broker's host, user, or password: the host's first label is the cluster's id. `online_check.py` shows `<host>`, `<id>` and `********` in their place.
- The certificate's dates are not checked, because this framework builds mbedTLS without `CONFIG_MBEDTLS_HAVE_TIME_DATE`. So the Stick connects before NTP sets the clock.
- Each `MQTT: connecting` blocks the loop for the TLS handshake and CONNACK, each capped at 3 s. `[state] loop_ms` after it shows the stall.
- A check-in gives up as soon as the join or the first connect fails. The next timer wake tries again.
- The broker sends a dropped client's Will at once when the socket closes. When the client just goes silent, as a reset or a flat battery does, the Will comes 1.5 to 2 keepalives after its last packet: 90 to 120 s for the Stick. EMQX checks keepalives only every half keepalive, so it notices the silence at the first check after 1.5 keepalives. A Stick reset just after it connects takes the full 120 s. `silent-will` and `stick-last-will` hold that bar.
