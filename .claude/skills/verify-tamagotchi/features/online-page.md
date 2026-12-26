# The page online

The same page the Stick serves also runs from GitHub Pages, `https://joseph5105.github.io/Custom-Tamagotchi/`. There it reaches the Stick through the EMQX broker, over MQTT on secure WebSocket (port 8084, path `/mqtt`), with a pinned `web/mqtt.min.js`. You type the broker host, the `phone` login, and the Stick id once, and the browser keeps them in `localStorage`. Leave the id empty and the page finds it by the Stick's retained online flag. The page shows the pet from the retained state, "Online" or "Offline, last seen", and how old the state is from its `at`. Feed and the other buttons publish the same `{"action":"feed"}` as the local POST. After a tap, the buttons stay off until the next state and a scene's 1.5 s, so taps never fill the Stick's queue of 4. Served from `192.168.4.1`, the page uses HTTP as before and never loads `mqtt.min.js`.

## Sub-features

- `site`: the three files `.github/workflows/pages.yml` publishes stay under 150 KB gzipped, `web/mqtt.min.js` matches the sha256 pinned in the workflow, and no broker secret is in `data/`, `web/`, or `.github/`.
- `page-finds-stick`, `page-shows-state`, `page-feed-reaches-stick`, `page-remembers-login`, `page-shows-offline`, `page-action-while-offline`, `page-bad-login`: the page in headless Chrome on the real broker, against a fake Stick that this Mac plays. See `page_check.py`'s docstring.
- `page-local-http`: from `http://192.168.4.1`, with Playwright standing in for the Stick's HTTP, the page polls `/api/pet`, posts Feed to `/api/action`, shows the setup form, and opens no WebSocket.
- `page-csp`, `page-framed` (11c): the page's Content Security Policy, a `<meta>` because GitHub Pages sets no headers, is in force: an inline script is refused, and `page-console-clean` shows nothing the page needs was. The referrer is `no-referrer`. A page on another origin that frames it gets an empty frame with no buttons. `site` also checks the CSP's `style-src` hash matches the `<style>`, so an edit to the style must update the hash: `page_check.py` prints the new one.
- `stick-local`: the firmware serves the new page in Local. `web_check.py --join` passes on the Stick.
- `stick-online`: the real Stick, Online, driven from the Pages URL. **Needs the operator's home Wi-Fi.**

## How to get to it (user POV)

- Once: Settings → Pages → Source: **GitHub Actions** in the repo on GitHub. The Pages workflow then publishes on each push to `main` that touches `data/`, `web/`, or the workflow.
- Open `https://joseph5105.github.io/Custom-Tamagotchi/`. Fill in the broker host and the `phone` password from the EMQX console, leave the Stick id empty, and tap Connect.

## Driving it with drive.py

No Stick and no serial for the page itself. Make the venv once, outside the sandbox. It drives the Mac's installed Google Chrome, or Playwright's own Chromium when Chrome is missing (`.claude/page-venv/bin/playwright install chromium`):

```bash
python3 -m venv .claude/page-venv && .claude/page-venv/bin/pip install paho-mqtt==2.2.0 playwright==1.66.0
```

- **Page.** `.claude/page-venv/bin/python .claude/skills/verify-tamagotchi/scripts/page_check.py`. Every line reads `== PASS`, and the last says `14 of 14 checks passed`. About 35 s.
- **The page's link, offline.** `<python with playwright> .claude/skills/verify-tamagotchi/scripts/page_link_check.py`, with no broker and no secrets. The last line says `21 of 21 checks passed`. About 25 s.
- **The Stick's own page.** Test build flashed, under the Stick lock: `~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/web_check.py --join`.

## Gotchas

- The page reads `at` as the Stick's clock, local time counted as Unix seconds, so the age is right only when the phone is in the Stick's time zone.
- Playwright serves the files at the Pages URL from this checkout, so the check runs on the real origin without a deploy. It proves the page, not GitHub's hosting.
- The fake Stick takes a random id and clears its retained topics at the end. A Stick id the page finds alone is filled in. With more than one on the broker, the page lists them and the check types the fake one.
- The page's CSP refuses a string evaluated as code, so Playwright's `wait_for_function` with a string fails on it. Poll from Python, as `first_stat()` does. `page.evaluate` itself skips the CSP.
- The screenshots mask the login inputs. The transcript shows `<host>`, `<id>` and `********` in place of the broker's secrets, and the script fails if one reaches it.
