# Updates over the internet

From 12b the Stick installs new firmware with no USB cable (ARCHITECTURE.md § 16). A `{"cmd":"check"}` on its action topic fetches the signed manifest once the screen dims, and `{"cmd":"install","version":N}` shows the Updating screen, streams the image into the other app slot while it hashes it, and reboots into it. The new firmware marks itself valid once it is healthy. Anything else leaves the old firmware running.

## Sub-features

- **Check**: `manifest.json` over HTTPS, its signature against the built-in key, and a version above the running one and `fwfloor`. `fwnew` joins the state.
- **Install**: the same check again, then `tama-<version>.bin`: its length, its SHA-256, and ESP-IDF's own image check, before the bootloader is pointed at it.
- **Health and rollback**: the new image boots pending verify, and marks itself valid once the pet loaded and the screen drew, and in Online once MQTT came up or 90 s passed. A crash or a reset before that makes the bootloader go back, and the old firmware reports `fwfail`.
- **Anti-rollback**: `fwfloor` in NVS, raised to each version that runs healthy, only upward.
- **Retry**: a version that rolled back (`fwfail`) is refused with `already failed`, unless the install command says `"retry":true`, which the page's Try again sends and the hook's `R` sends. `ota_check.py`'s `retry` case installs the crashing 1.4.0 again with `R`, after `already-failed`, and it rolls back again.

## How to get to it (user POV)

12c adds the page's Install button. Until then nothing she can see starts an update. A Stick on the normal build checks GitHub Pages, which has nothing under `/fw/` until 12c's first release.

## Driving it with drive.py

`ota_check.py` runs every case with its own HTTPS rig and keys (SKILL.md). By hand, in the plain test build:

```bash
DRIVE --reset 'send:f' 'send:K' --timeout 40 'expect:Update: failed, http 404'
DRIVE --reset --timeout 180 'send:T' 'expect:Update: timing'
```

The first proves the Pages roots and the fixed URL: TLS to `joseph5105.github.io` succeeds and Pages answers 404. The second times a real 1.37 MB github.io download with the heap it took.

## Gotchas

- A check waits for the screen to dim, so send `f` first. One check a minute; a reset starts that over.
- The rig's images are test builds made with `-DTAMA_OTA_RIG`. Don't flash one by hand: its CA and key are deleted at the end of the run, so it can't update again until the next run.
- An install drops MQTT for the download, and publishes `online` "0" first. The page shows the Stick offline until the new firmware connects.
- `fwfloor` only rises, and the NVS copy is the only way to lower it on the test Stick. `ota_check.py` writes the copy back at the end. Never leave a test image's floor (10300 or more) on her Stick, or the first real 1.3.0 release would be refused.
