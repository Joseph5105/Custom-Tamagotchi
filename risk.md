# Security risks

A diagnostic of main at `6280aa8`, made on 2026-12-26. Three read-only reviews covered the firmware's network and update code, the pet and storage code, and the page and tooling. Each finding below was checked against the source, and the ones marked *tested* were run against the live broker. Plain bugs are in [bugs.md](bugs.md).

**Overall:** no high-severity risk. Input parsing, the manifest signature, the update floor, TLS checks and the page's HTML handling all hold. The real exposure is what someone with a leaked `phone` or `her` broker login can do, since those logins sit in the browser's `localStorage` (already accepted in [ARCHITECTURE.md § 14](ARCHITECTURE.md#14--online-play-milestone-10)).

| # | Risk | Severity | Status |
|---|---|---|---|
| R1 | A page login can leave a retained action that replays at every check-in | Medium | Fixed #48 (device: "retained, dropped") |
| R2 | A page login can take over the Stick's MQTT session | Medium | Open: an EMQX setting |
| R3 | A boot-time NVS wipe resets the update floor | Medium | Fixed #50 (platform pin check) |
| R4 | One pinned root per service: a CA change ends updates until a USB flash | Low | Fixed #48 (device: TLS to Pages and broker) |
| R5 | The release build trusts a cache and unhashed packages before signing | Low | Done, not pushed: needs the workflow scope |
| R6 | Two workflows leave the git token on disk | Low | Done, not pushed: needs the workflow scope |
| R7 | The signing key may not be limited to tag runs | Low | Open: a GitHub setting |
| R8 | A page login can make the Stick check and install updates | Low | Accepted |
| R9 | A crafted voice clip can plant a second voice header | Low | Fixed #50 |
| R10 | `online_check.py` doesn't mask `HER_PASS` | Low | Fixed #49 |

## R1. Retained actions replay at every check-in

- **Where:** the broker rules ([§ 15](ARCHITECTURE.md#setting-the-broker-rules)), `src/net.cpp` `linkConnect()` (subscribes on every connect), `lib/PubSubClient` (the callback has no retain flag).
- **What happens:** the `phone` and `her` logins may publish to `tama/+/action` and `tama/+/msg` with the retain flag set. The broker keeps that message and hands it to the Stick on every subscribe: every reconnect and every hourly wake. The Stick can't tell it from a fresh action, so a retained `{"action":"snack"}` feeds the pet every hour until someone clears it.
- **Tested:** on 2026-12-26 a retained action published by the `phone` login on a throwaway topic reached a new subscriber, and an empty retained publish cleared it.
- **Fix:** patch the vendored PubSubClient to pass the retain bit to the callback, and have `net.cpp` drop retained actions and messages. Denying retain to `phone` and `her` in EMQX, if the console allows it, also works.

## R2. Session takeover by client id

- **Where:** `src/net.cpp` `linkConnect()`.
- **What happens:** the Stick connects as `tama-<id>`, and any page login can read the id from `tama/+/online`. A client that connects with the same id under another login kicks the Stick and inherits its persistent session, so queued actions and notes go to it instead. If it keeps reconnecting, the Stick stays offline, and a new firmware never reaches "MQTT up for 60 s", so every update rolls back.
- **Why plausible:** it depends on whether EMQX lets a different user take over a client id. The code can't show that. Not tested, because the test would kick the real Stick.
- **Fix:** in EMQX, allow client ids starting with `tama-` only for the `stick` user, if Serverless offers client-id rules. Otherwise accept it, since it needs a leaked login.

## R3. A boot-time NVS wipe resets the update floor

- **Where:** the Arduino core, `cores/esp32/esp32-hal-misc.c` `initArduino()`, before `setup()`.
- **What happens:** if `nvs_flash_init()` returns `NO_FREE_PAGES` or `NEW_VERSION_FOUND`, the core erases the whole NVS partition. That loses `fwfloor`, so an older signed release can be installed again, and it loses the pet (see [B1](bugs.md#b1-a-boot-time-nvs-wipe-loses-the-pet)). `NEW_VERSION_FOUND` is what an older firmware sees after a rollback from one built on a newer ESP-IDF.
- **Fix:** keep `espressif32` pinned at the same version across every release sent over the air, and write that down as a release rule. B1's fix (a mirror of the save outside NVS) can also carry the floor.

## R4. One pinned root per service

- **Where:** `include/pages_ca.h` (Let's Encrypt roots only), `include/broker_ca.h` (one DigiCert root).
- **What happens:** if GitHub Pages moves `*.github.io` to another CA, every update check fails, and the root that would fix it can only come by USB. The same goes for the broker's CA. It fails safe, but with the Stick far away a USB flash means mailing it back.
- **Fix:** pin a second, independent root for each service, and record this in [§ 19](ARCHITECTURE.md).

## R5. The release build trusts a cache and unhashed packages

- **Where:** `.github/workflows/release.yml`, the build job.
- **What happens:** the sign job signs whatever the build job made. That job restores `~/.platformio` from the Actions cache, installs PlatformIO with pip without hashes, and fetches the toolchain by version. A poisoned package or cache becomes a signed update the Stick accepts. Only Release writes the `pio-release-*` cache key, which narrows this.
- **Fix:** drop the cache from the release build, and install with `pip --require-hashes`.

## R6. Git token left on disk

- **Where:** `.github/workflows/pages.yml` and `ci.yml`, checkouts without `persist-credentials: false` (`release.yml` already sets it).
- **What happens:** the job's `GITHUB_TOKEN` stays in `.git/config` for later steps. In `pages.yml` that job also holds `pages: write`.
- **Fix:** add `persist-credentials: false` to those checkouts.

## R7. The signing key may not be limited to tag runs

- **Where:** `.github/workflows/release.yml` (the `release` environment), 12a steps 6 and 7.
- **What happens:** if `FW_SIGNING_KEY` is still a repository secret, and the `release` environment has no `v*` tag rule, the environment adds nothing. Only the owner can push, so the exposure is small.
- **Fix (yours, in GitHub settings):** move the key into the `release` environment as an environment secret, and limit that environment to `v*` tags.

## R8. A page login can trigger update checks and installs

- **Where:** `data/app.js` (the Firmware row), the action parser.
- **What happens:** a leaked login can send `check` and `install` commands. Only a signed build newer than the floor installs, at most one try a minute and only above 50 % battery, so the worst case is battery drain and restarts.
- **Fix:** accept it, or require a button press on the Stick before an install.

## R9. A crafted voice clip can plant a second header

- **Where:** `src/messages.cpp` `Voices::load()`.
- **What happens:** at boot, voice headers are read at every 4 KB sector start, including sectors inside a kept clip. A sender who builds a clip with a valid-looking header at a sector boundary gets a second "kept" voice, which can wipe the real one. Only the `phone` and `her` logins can publish.
- **Fix:** read headers only where a voice can start, and skip sectors inside the voice already found.

## R10. `online_check.py` doesn't mask `HER_PASS`

- **Where:** `.claude/skills/verify-tamagotchi/scripts/online_check.py`, `Log.secrets`.
- **What happens:** it masks the `stick` and `phone` passwords but not `her`'s. No line prints it today, and the evidence folder is git-ignored, so this stays local.
- **Fix:** add `HER_PASS` to the masked keys.

## Already accepted

These are recorded in ARCHITECTURE.md and weren't re-opened:
- Wi-Fi and broker passwords sit in NVS in plain text, with no flash encryption or secure boot (§ 15).
- Certificate dates aren't checked, and NTP and DNS are plain (§ 15).
- The page's login sits in `localStorage` on the shared Pages origin (§ 14).
- The broker rules use `tama/+`, because one broker serves one Stick (§ 15).

## Checked and fine

- **Local web API:** the request size limits, the Host and Origin checks (these stop DNS rebinding), the `X-Tama` header on setup, and the A press that confirms a setup all hold.
- **Action and update commands:** both parsers follow an exact grammar with a 64-byte cap.
- **Manifest:**
  - The parser is strict, and the signed line is rebuilt from the parsed fields.
  - The size and SHA-256 must match.
  - The version must be above both the running version and the floor.
  - Redirects aren't followed.
- **TLS:** the CA and the hostname are checked for both the broker and Pages.
- **Page:** no `innerHTML`, `eval` or `document.write`. The CSP is `script-src 'self'`. `mqtt.min.js` matches its pinned hash.
- **Workflows:** every action is pinned by SHA, permissions are minimal, and no untrusted `${{ }}` reaches a `run:`.
- **Secrets:** `security-check.py --secrets` passes 9/9, with 0 hits in tracked files and history. The test id `k7m2qz9x` isn't the real Stick's (checked over the broker).
