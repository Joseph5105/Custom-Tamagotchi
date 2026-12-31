# Setup confirmed on the Stick

A setup posted from the page no longer saves at once (milestone 11b, ARCHITECTURE.md section 15). It gets `202 {"ok":true,"confirm":"on the Stick"}`, the page says "Press A on the Stick to save", and the Stick shows "Save Wi-Fi setup? A yes, B no" over whatever screen is up, for 60 s, with the screen kept lit. A saves it, B or the 60 s throws it away, and either way it leaves RAM. A second post while one waits gets `409`. The web server also refuses what another site's page or a slow client could send: a `Host` other than `192.168.4.1` gets 421, a POST with another `Origin` 403, `/api/action` without `Content-Type: application/json` 415, `/api/setup` without `X-Tama: 1` 403, and `OPTIONS` 405 with no CORS header. It reads each request without waiting, and closes it 2 s after it opened, done or not. Settings' fifth item, **New pass**, makes a new password for the Stick's network on a hold of A, in Local only.

## Sub-features

- `setup-confirm` (regress): `h` prints `Setup: 202 waiting for A` and the question shows over the pet (a shot checks the box's orange border and dark fill). A second `h` prints `Setup: 409 waiting`. `n` prints `Setup: not saved, B` and starts no new pet. `b` prints the same and shows no bar. A hold of A answers nothing. `a` prints `Setup: saved tama-test-nonexistent, tz UTC0`, and the next `a` hops the pet again.
- `new-password` (regress): in Local, A on New pass asks (`Settings: newpass asks`), with No picked. A on No, hold A, and PWR each print `Settings: newpass, no` and change nothing, even with Yes picked. B moves to Yes (`Settings: newpass on yes`), and A then prints `Settings: newpass, yes`, `Wi-Fi: new password` and `Wi-Fi: local ... pass <new>`, a different password. In Off, A shows only "Set Net to Local first." (`Settings: newpass needs local`), and any button closes it.
- `web-setup` (web_check): a good form gets 202 and the question (shot), a second form 409, and the real A saves it.
- `web-blind-cross-origin` (web_check): a feed with `Origin: http://evil.example` gets 403, a `text/plain` feed 415, a setup form with that Origin 403, a setup without `X-Tama` 403, `GET /api/pet` with `Host: evil.example` 421, and the `OPTIONS` preflight 405 with no `Access-Control-*` header. Nothing acts and the pet doesn't change.
- `web-slow-body` (web_check): a body sent a byte every 0.25 s is cut at about 2 s (`Web: closed after 2000 ms, still reading`), with `loop_ms` under 100 and the bob at 500 ms while it trickles. A head that never ends is cut the same way. `Content-Length: 999999999` closes at once (413), and `-1` gets 400. `GET /api/pet` answers after.
- `web-b-discards` (web_check): a posted setup answered with `b`, then one answered with `n`, each prints `Setup: not saved, B`.
- `web-confirm-timeout` (web_check): a posted setup is thrown away 60 s later (`Setup: not saved, no answer in 60 s`), a second post 5 s in gets 409, and the screen is still `power=awake` 40 s in.

`[state]` `sel=` gained `newpass`, and `page=` came with the Settings sections. The hook gained `y`, and `n` is B while the question shows.

## How to get to it (user POV)

- In Local, open the page's **Home Wi-Fi setup**, fill it in, and press **Save on the Stick**. The Stick asks. Press A on the Stick.
- Settings, B twice to **Network**, A, B to **New pass**, A. Press B to move to **Yes**, then A. The new password shows. Every phone must join the Stick's network again with it.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- `h` then `y` replaces the user's saved home Wi-Fi and broker, and New pass replaces the access point's password. Copy the NVS first (SKILL.md, Cleanup), or use `regress.py --only setup-confirm,new-password`, which copies and restores it.

- **The question, by hand.** `DRIVE --reset --log $LOG 'send:h' 'expect:Setup: 202 waiting for A' 'send:h' 'expect:Setup: 409 waiting' 'send:b' 'expect:Setup: not saved, B'`. Exit `0`.
- **As evidence.** `regress.py --only setup-confirm,new-password`, and `web_check.py --join` for the HTTP side.

## Gotchas

- The question takes every button while it shows, and the hook's `n` is its B, so `n` starts no new pet then. The hook's network events (`w`, `h`, `q`) and warps still act.
- No screenshots of Settings: it shows the access point's password. The `setup-question` shot is of the pet screen.
- `web-confirm-timeout` waits 60 s, and the whole of `web_check.py` takes a few minutes more than before.
