# Tamagotchi verification map

This directory is the maintained source for verifying the pet's user-facing behavior on the real Stick. Read this index first, then use the matching feature file as the recipe.

## Baseline preconditions

- The Stick is plugged in, powered on, and running the `m5stick-c-test` build (see SKILL.md, Launch).
- The doctor passes: `DRIVE 'send:?' 'expect:[state]'`.
- No other program has the serial port open.

## Driving conventions

- Start every recipe with `--reset`, so it begins on the pet screen right after `Booted: kitty!`.
- Buttons are serial chars: `a` A click, `A` A hold, `b` B press, `p` PWR click, `?` print state. `t` makes an hour pass for the pet, `m` a minute, and `n` starts a new pet. `f` shortens power's timers to seconds and `u` makes power act unplugged, both until the next reset. `w` posts a web Feed, as `POST /api/action` would. `h` posts the home Wi-Fi `tama-test-nonexistent` and the broker `broker.invalid`, as `POST /api/setup` would, and from 11b it waits for A: `y` (or `a`) saves it, `n` (or `b`) throws it away. `q` hands a Feed to the MQTT message handler, as the broker would. `K`, `U` and `T` check for an update, install the one found, and time a real github.io download (12b). `V` asks to install a version the last check didn't find, `J` installs with the boot join's first try failing, `Z` deep sleeps at once, even while a new firmware is pending verify, `H` hangs the loop, and `L` makes the next DNS lookup take 21 s longer (12b's safety fixes). `r` marks the newest unread note read (13b). `v` feeds the spike clip in as a voice message and `l` listens to it (15b). `R` is `U` with `"retry":true`, which may install a version that rolled back, and `X` and `O` make the pet's save unreadable and `petold` readable again (2026-12-22 scan). `s` prints the screen, which drive.py's `shot:<path.png>` step saves as a PNG.
- Read state with `?` and assert on the `[state]` line, not on timing.
- Recipes that change brightness or volume put them back before they end.
- The pet is saved (milestone 5), so `--reset` brings back the last pet. A recipe that needs a known pet sends `n` right after its `--reset`. That replaces the user's pet: `regress.py` copies the NVS first and writes it back at the end. By hand, do the same (SKILL.md, Cleanup).
- From milestone 7, `n` makes an egg, which takes no care. A recipe that needs a Baby sends `nmmmmm`: the fifth minute hatches it (`Stage: Egg -> Baby`), and its `age=` starts at 5.
- Since the 2026-12-22 scan, a new egg is held (`held=1`): it lives no real time until the first A, B or PWR press, or a phone action (`w`, `q`), which prints `Pet: released by a press` (or `the phone`). The warps still tick it. A recipe that counts real minutes before any press sends `p` first.
- The pet also lives one minute per real minute. A recipe that asserts exact stats finishes inside a minute of its `n` and checks `age=` too, so a real-time tick shows up as a wrong age.

## Proof and skip reporting

- Log every run with `--log .claude/verify-evidence/<feature-id>-<timestamp>.log`.
- A proof shows the input (`>>`), the firmware's response (`<<`), and a `[state]` line after it.
- A flash-saved value needs a `[state]` line read after `--reset`.
- Serial text can't show the display. A screenshot can (see [Screenshots](./screenshot.md)): check its pixels, or read the PNG yourself. Report anything else visual, such as motion or color on the real panel, as "needs a human look", not as verified.
- If the doctor fails, report its output and the unmet precondition. Don't fall back to a compile-only check and call it verified.

## Feature entry contract

Each feature file starts with an H1 title and one paragraph describing the user-visible behavior, then four H2 sections in this order: `Sub-features`, `How to get to it (user POV)`, `Driving it with drive.py`, `Gotchas`.

## Features

- [Pet actions](./pet-actions.md): hop, squeak, and the idle blink on the pet screen.
- [Action bar](./action-bar.md): show the bar with B, move through the icons, do an action or open Stats with A, hide with PWR or the 5 s timeout.
- [Action scenes](./scenes.md): every action plays a short scene with props (Feed's is 1.5 s), one scene at a time, and a shot during it shows where `sceneAt()` put each prop.
- [Pet stats](./pet-stats.md): the stats decay with time, Feed, Clean, Sleep and Wake change them, neglect makes the pet sick, and Medicine cures it.
- [Stats screen](./stats-screen.md): the bar's Stats item opens a screen of the pet's numbers. A, hold A, or PWR returns to the pet.
- [Settings screen](./settings.md): open and close Settings, move between items, change brightness and volume, see the live info line.
- [Setup confirmed on the Stick](./setup-confirm.md): a posted setup waits for A, the web server refuses another site's requests and slow clients, and New pass makes a new Wi-Fi password.
- [Security check](./security.md): every change runs `tools/security-check.py --secrets` and answers seven questions (new input, who can trigger it, topics, secrets, freeze and memory, the pet, the way back) with evidence.
- [Settings persistence](./settings-persistence.md): brightness and volume survive a reset.
- [Save and catch-up](./save-catchup.md): the pet survives a reset and lives exactly the minutes the Stick was off. Saves happen on a change, a screen change, and every 5 minutes, and never for an unchanged pet. A new egg is held in its box until the first press, and a save the firmware can't read is kept in `petold` and restored by one that can.
- [Set clock](./set-clock.md): Settings' Clock entry sets the clock without the pet living or losing that time.
- [Power](./power.md): the screen dims and turns off when idle, and on battery the Stick saves the pet and deep sleeps. A press only wakes the screen. The hourly timer wake beeps when the pet needs care and otherwise sleeps again. On USB the Stick stays awake.
- [Evolution and sound](./evolution.md): a new pet is an egg that hatches at 5 minutes, grows by age into a Child, Teen, and an Adult whose form its care mistakes pick, and then an Elder. It never dies: 12 hours of neglect make it sick, and one visit of care brings it back. Each step plays a jingle that never stalls the loop.
- [Wi-Fi and the web app](./wifi.md): the Net entry on Settings' Network page turns on Local, the Stick's own WPA2/WPA3 network. A phone that joins it opens a page at 192.168.4.1 that reads the pet and sends care actions, which the Stick applies as button presses. A joined phone keeps the Stick awake.
- [Wi-Fi modes and the clock](./wifi-modes.md): Net steps Off, Local, and Online. The local page's setup form saves the home Wi-Fi. Online joins it, retries a failed join with a longer wait each time, and sets the clock over NTP without the pet living the step.
- [The MQTT link and the check-in](./mqtt.md): Online connects to the broker over TLS, publishes the pet, takes actions from it as button presses, and on battery checks in at each timer wake.
- [The page online](./online-page.md): the same page on GitHub Pages reaches the Stick through the broker over secure WebSocket, with a login kept in the browser, and shows online or last seen. From 192.168.4.1 it still uses HTTP.
- [Updates over the internet](./ota.md): the Stick checks a signed manifest, downloads a newer image into the other slot, and boots it. A bad signature, a wrong SHA-256, a cut-off download, an older version, and a power cut are refused with the old firmware still running, and an image that crashes before it is healthy rolls back by itself. A version that rolled back installs again only with `"retry":true`, the page's Try again.
- [Notes from the phone](./messages.md): a note's 13 chunks on `tama/<id>/msg` land in one of 4 slots in the spiffs partition, survive a reset, and a note cut off halfway never counts. `[state]` and the retained state gain `notes` and `read`, and the hook gains `r`.
- [Voice messages](./voice.md): a voice's chunks land at one end of the spiffs partition's second 64 KB, a speech bubble and a chime say one waits, A (or the hook's `l`) plays it with the Talk beat and marks it heard. `[state]` and the retained state gain `voice` and `heard`, and the hook gains `v` and `l`.
- [Screenshots](./screenshot.md): the test build's `s` prints the canvas, and `tools/shot.py` turns it into a PNG. A fresh kitten's shot has the eye color at each eye's center on the night-blue background. `[state]` gains `scene=` and `fps=`.
