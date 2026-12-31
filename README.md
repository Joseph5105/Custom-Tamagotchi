# 🐣 Custom Tamagotchi

A virtual pet built from scratch for the **M5StickC Plus SE** (ESP32), written in C++ with PlatformIO and VS Code.

The pet is a pixel-art kitten that hatches from an egg, grows up, and needs feeding, play, cleaning, and sleep. You look after it with the Stick's buttons, or from a phone. The phone can reach it in two ways: on the Stick's own Wi-Fi network, or from anywhere through a free online message broker. The Stick is being built as a gift for someone far away, so it also takes firmware updates over the internet, and notes typed on the phone are on the way.

For diagrams of how the system works and the full hardware specs, see **[ARCHITECTURE.md](ARCHITECTURE.md)**.

---

## How it works at a glance

The Stick runs the pet. A phone shows the same pet on a web page and sends care actions to it. The **Net** entry on Settings' **Network** page picks one of three modes: **Off**, **Local**, or **Online**. Only one mode runs at a time.

```mermaid
flowchart LR
    subgraph LOCAL["Local: no internet needed"]
        PHONE1["📱 Phone"] -- "joins the Wi-Fi Tamagotchi-XXXX<br/>opens http://192.168.4.1" --> STICK1["🟧 Stick<br/>runs its own network<br/>and serves the page"]
    end

    subgraph ONLINE["Online: from anywhere"]
        PHONE2["📱 Phone"] -- "1. loads the page" --> PAGES["GitHub Pages<br/>the page, and signed firmware"]
        PHONE2 -- "2. sends actions, reads the pet" --> BROKER["EMQX broker<br/>free, holds messages"]
        STICK2["🟧 Stick on home Wi-Fi"] -- "publishes the pet, takes actions" --> BROKER
        STICK2 -. "downloads an update" .-> PAGES
    end

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    class PHONE1,PHONE2 out
    class PAGES,BROKER svc
    class STICK1,STICK2 brain
```

- **Local** needs only the Stick and a phone. The page lives inside the firmware, and every request stays in the room. Steps: [Wi-Fi companion app](#wi-fi-companion-app).
- **Online** works away from home. The page is on GitHub Pages, and the phone and the Stick both connect out to the broker, so the Stick never opens a port to the internet. Steps: [Playing from anywhere](#playing-from-anywhere).
- **Updates** come from GitHub Pages too. The Stick installs only firmware signed with the project's key, and it goes back to the old firmware if the new one fails. Details: [ARCHITECTURE.md § 16](ARCHITECTURE.md#16--updates-over-the-internet-milestone-12).

### Where to read next

| You want to | Go to |
|---|---|
| Use the pet: buttons, care, growing up, Wi-Fi | [Using the pet](#using-the-pet) |
| Build the firmware and put it on the Stick | [Getting Started](#getting-started) |
| Find a file, or a command | [Project Structure](#project-structure), [Everyday Commands](#everyday-commands) |
| Fix a problem | [Troubleshooting](#troubleshooting) |
| Understand how a part works, and why | [ARCHITECTURE.md](ARCHITECTURE.md): start with its [How to use this doc](ARCHITECTURE.md#how-to-use-this-doc) table |
| See every milestone with its design and its records | [ARCHITECTURE.md, Milestone status](ARCHITECTURE.md#milestone-status) |

---

## Status

✅ means done, 🟡 means partly built, and ⬜ means planned. The [milestone status table in ARCHITECTURE.md](ARCHITECTURE.md#milestone-status) has each part of each milestone, with links to its design and its pull requests.

| Milestone | State |
|---|---|
| 0. Toolchain + first upload (text, both buttons, buzzer) | ✅ Done |
| 1. Sprite on screen (orange kitten, `include/sprites.h`) | ✅ Done |
| 2. Idle animation (bob, hop on A, blink on B) | ✅ Done |
| 2b. Settings screen (brightness, volume, battery, clock, device info) | ✅ Done |
| 3a. Screen interface + one shared screen canvas (no visible change) | ✅ Done |
| 3b. Action bar (Feed / Play / Clean / Sleep / Stats), idle blink | ✅ Done |
| 4. Pet model: stats that decay, care actions, Stats screen, native tests | ✅ Done |
| 5. Save data + RTC catch-up, Set clock | ✅ Done |
| 6. Dim, screen off, deep sleep, hourly care check | ✅ Done (a night's battery drain not measured yet) |
| 7. Egg, evolution, neglect sickness, jingles | ✅ Done (sound clips not built) |
| 8. Wi-Fi companion web app (the Stick's own network, a page at 192.168.4.1) | ✅ Done |
| 9. Action scenes: a fish for Feed, a ball for Play, bubbles for Clean, and more ([plan](ARCHITECTURE.md#13--action-animations-milestone-9)) | ✅ Done (the motion on the Stick not yet watched by a person) |
| 10. Online play: the page on GitHub Pages, the Stick through a free EMQX broker ([plan](ARCHITECTURE.md#14--online-play-milestone-10)) | ✅ Done (the operator played from a phone on 2026-12-17) |
| 11. Security hardening: a patched MQTT library, setup confirmed on the Stick, WPA3, broker rules ([plan](ARCHITECTURE.md#15-️-security-hardening-milestone-11)) | ✅ Done (the broker rules are set in the EMQX console and pass `online_check.py`, 2026-12-20: [the rules](ARCHITECTURE.md#setting-the-broker-rules)) |
| 12. Updates over the internet: signed firmware from GitHub Pages, Install from the page, automatic rollback ([plan](ARCHITECTURE.md#16--updates-over-the-internet-milestone-12)) | 🟡 Signed versions, download, install and rollback (12a, 12b), and the Install button on the page (12c) built. The first install over the internet waits for the v1.3.0 release |
| 13. Notes: type a message on the page with emoji and stickers, and the cat says it in a speech bubble, with read receipts ([plan](ARCHITECTURE.md#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15)) | 🟡 The Stick receives and stores notes (13b). The page's composer, the bubble and read receipts (13c) are planned |
| 14. Ready to give: quiet hours, setup with only her Wi-Fi, New egg, her own login, a dress rehearsal ([plan](ARCHITECTURE.md#18--ready-to-give-milestone-14-planned)) | ⬜ Planned |
| 15. Voice messages through the SPK2 Hat ([plan](ARCHITECTURE.md#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15)) | ✅ Done: record on the online page, Listen on the Stick, through the Hat (15a, 15b, played from a phone 2026-12-26) |

---

## Using the pet

This part is for whoever holds the Stick. The Stick has three buttons: **A** on the front, **B** on the right side, and **PWR** on the left side.

### Controls

| Screen | Button | Does |
|---|---|---|
| 🐱 Pet | **A** (front), short press | Kitten hops. While a voice message waits (a speech bubble in the corner), play it instead |
| 🐱 Pet | **B** (right side) | Show the action bar |
| 🐱 Pet | **PWR** (left side), click | Squeak |
| 🐱 Pet | **Hold A** for 1 s | Open ⚙️ Settings (also with the bar shown) |
| 🐱 Pet, bar shown | **B** | Select the next icon: Feed, Play, Clean, Sleep, (Medicine,) (Listen,) Stats, then back to Feed |
| 🐱 Pet, bar shown | **A** | Do the selected action and hide the bar. On Stats, open 📊 Stats. On Listen, play the voice message again |
| 🐱 Pet, bar shown | **PWR** | Hide the bar |
| 📊 Stats | **A**, **hold A**, or **PWR** | Return to the kitten |
| ⚙️ Settings menu | **B** | Move to the next entry: Bright, Volume, Network, Clock, Pet, Controls, About, Language |
| ⚙️ Settings menu | **A** | Change Bright (20–100%), Volume (Off/Low/Med/High) or Language (English / 繁體中文), or open the entry's page |
| ⚙️ Settings menu | **Hold A** or click **PWR** | Save and return to the kitten |
| ⚙️ A Settings page | **Hold A** or click **PWR** | Back to the menu |
| 📡 Network | **B** / **A** | Move between Net and New pass / step Net Off, Local, Online, or ask about a new password |
| 🎮 Controls | **B** | The next card of what the buttons do: on the pet, on the care bar, in Settings, any time |
| 🥚 Pet | **A** on New egg | Ask whether to replace the pet with a new egg. Yes starts the egg and shows it on the pet screen |
| ❓ A question (New pass, New egg) | **B**, then **A** | It starts on **No**. B moves to Yes, A picks. A on No, **hold A** or **PWR** answer No |
| 🕐 Clock (Set clock) | **B** | Move to the next field: hour, minute, year, month, day |
| 🕐 Clock (Set clock) | **A** | Add 1 to the field (it wraps) |
| 🕐 Clock (Set clock) | **Hold A** or click **PWR** | Set the clock and return to the menu |
| Any, "Save Wi-Fi setup?" showing | **A** / **B** | Save the setup the page just sent, or throw it away. With no answer it goes after 60 s |
| Any, screen dim or dark | **Any button** | Light the screen. That press does nothing else |
| Asleep (dark, on battery) | **A** | Wake the Stick. B and PWR don't wake it |
| Any | **Hold PWR** ~6 s | Turn off |

The bar hides by itself after 5 s without a press, and it reopens on the icon you used last.
The kitten blinks on its own every 3 to 7 seconds.

### Saving power

With no button pressed, the screen dims after 30 s and goes dark after 60 s. On battery, after 5 minutes the Stick saves the pet and deep sleeps. Press A to wake it. It boots again, and the pet has lived the time it slept. Once an hour the Stick wakes by itself to check on the pet. If the pet needs care (a stat under 25, sick, or 3 poops), it beeps and lights the screen. Otherwise it goes back to sleep without lighting it. On USB power the screen still dims and goes dark, but the Stick never deep sleeps, so any button brings it back at once. A phone joined to the Stick's Wi-Fi keeps it awake the same way.

### Caring for the pet

The pet has four stats from 0 to 100: fullness, happiness, hygiene, and energy. While it is awake, they drop a little every minute, and it poops every 3 hours. While it sleeps, only fullness drops, at half speed, and energy comes back. The Stats item on the bar shows them all.

| Icon | Does |
|---|---|
| 🍙 Feed | +25 fullness |
| 🎾 Play | +25 happiness, but costs some fullness, hygiene, and energy. A sick pet won't play |
| 🧽 Clean | Clears the poops and sets hygiene to 100 |
| 💤 Sleep / Wake | Puts the pet to sleep, or wakes it. Asleep, it regains energy and wakes by itself when rested. The icon reads Wake while it sleeps |
| ➕ Medicine | Cures a sick pet. It appears on the bar only while the pet is sick |

A sleeping pet refuses everything but Wake. A refused action buzzes instead of hopping. Each action plays its own short jingle.
Leave a stat at 0, or 3 poops, for 15 minutes and that counts as a care mistake. A pet left dirty that long also gets sick.
The icons at the top of the pet screen show what the pet needs. Poops sit along the bottom.
Neglect the pet for 12 hours in a row (a stat stuck at 0, or 3 poops) and it gets sick, whatever it needs. It never dies. Any care that fixes the need ends the streak, and Medicine cures it.
The pet is saved to flash. Turn the Stick off and on and it comes back as you left it, and it lives the time it was off (up to 7 days), so set the clock first: hold A, B three times to Clock, A. Without a set clock, the pet simply picks up where it stopped.

### Growing up

A new pet is an egg, and it waits in its box: it doesn't age until the first press of A, B or PWR, or the first action from the phone. It hatches 5 minutes after that and grows by age: Baby, Child at 1 day, Teen at 3 days, Adult at 6 days, Elder at 14 days. The kitten gets bigger as it grows. At 6 days, its care mistakes so far pick the adult it becomes:

| Care mistakes | Adult |
|---|---|
| 24 or fewer | Golden |
| 25 to 72 | Tabby |
| 73 or more | Scruffy |

To start over, open Settings, then **Pet**, then **New egg**, press B to move to **Yes**, and press A. The pet you have now is replaced and can't come back. The new egg waits in its box like any new pet.

An egg takes no care: it refuses every action, and nothing decays. Hatching and growing up each play a jingle. An Elder stays an Elder. The Stats screen shows the stage and, for an adult, its form.

### Wi-Fi companion app

The Stick can run its own Wi-Fi network, so a phone can look after the pet:

1. Hold A for Settings, press B twice to reach **Network**, and press A. On **Net**, press A. It reads **Local**.
2. The Network page now shows the network's name (`Tamagotchi-XXXX`), its **password**, the address to open, and how many devices joined.
3. On your phone, join that network with that password, then open **http://192.168.4.1**.

The page shows the pet's stats, stage, and age, and refreshes every 3 seconds. Its buttons (Feed, Snack, Play, Clean, Sleep, Wake, Medicine) act as if you pressed them on the Stick, with the same jingle. Buttons the pet can't take right now are grey. Snack is only on the page: +10 fullness and +10 happiness.

The network is WPA2/WPA3, never open: a phone that speaks WPA3 uses it, and a WPA2-only device joins with the same password. Each Stick makes its own password the first time Wi-Fi turns on and keeps it. Wi-Fi is off until you turn it on, and the setting is saved. The radio drains the battery: while a phone is joined, the Stick stays awake, and a full battery lasts roughly an hour. With no phone joined, it sleeps after 5 idle minutes as usual and turns Wi-Fi back on when it wakes. Only Settings' Network page shows that Wi-Fi is on. Turn it off there when you're done.

Settings' **About** page shows live **battery %/voltage, charging state, firmware version, uptime, chip model and free RAM**. The **Network** page shows the running network under its entries: in Local the network's name, password, address, and joined count, in Online the home network, its status, and the address or the problem.
The same info prints once a second to `pio device monitor` while Settings is open.
Brightness and volume are saved to flash and come back after a power-off.

### Playing from anywhere

The same page also runs on GitHub Pages and reaches the Stick through a free EMQX broker, so you can look after the pet away from home. The Stick needs your home Wi-Fi and the broker saved through the local page's **Home Wi-Fi setup, for Online** form, and Net set to **Online** in Settings ([how it works](ARCHITECTURE.md#14--online-play-milestone-10)).

1. Turn on Pages once: on GitHub, open the repo's **Settings → Pages**, and under **Build and deployment** set **Source** to **GitHub Actions**. The **Pages** workflow publishes the page on the next push to `main` that changes `data/` or `web/`. To publish at once, run it from the **Actions** tab (**Pages → Run workflow**).
2. Open **https://joseph5105.github.io/Custom-Tamagotchi/** on your phone.
3. In **Broker login**, enter the broker host from the EMQX console, the user `phone`, and its password. Leave **Stick id** empty: the page finds your Stick on the broker and fills it in. Tap **Connect**.

The login stays in this browser only, never in the repo or on GitHub. **Forget this login** clears it. The page says **Online** while the Stick is connected, or **Offline, last seen** with how long ago. On battery the Stick checks in once an hour, so the page can be up to an hour old, and an action you send waits for that check-in. On USB it is live.

### Voice messages

From the page on GitHub Pages you can send a voice message of up to 10 seconds, and the cat says it through the SPK2 Hat ([how it works](ARCHITECTURE.md#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15)). The Stick always needs the Hat on: without it the Stick makes no sound at all.

1. On the page, under the pet, tap **Record** and allow the microphone. Speak, then tap **Stop**, or let the countdown run out.
2. Tap **Preview** to hear exactly what the Stick will play. **Re-record** starts over.
3. Tap **Send**. The line below says **Sent**, then **Delivered** once the Stick has it, and **Heard ✓** with her time once she has listened.

On the Stick, a new voice message plays a short chime if the screen is on, and a speech bubble shows in the top right corner until she listens. She presses **A** to play it, and the cat's mouth moves with the voice. The bar's **Listen** icon plays it again later. The Stick keeps only the newest voice message. On battery, a message arrives at the next hourly check-in.

Recording works only on the GitHub Pages page: browsers allow the microphone only on a secure (https) page, and the Stick's own page at 192.168.4.1 is not one.

### Updating the firmware from the page

When a new firmware is released, the page on GitHub Pages offers it in its **Firmware** line, under the status. The Stick downloads it over the internet and installs it only if its signature checks out, so no USB cable is needed ([how it works](ARCHITECTURE.md#16--updates-over-the-internet-milestone-12)).

1. Check that the page says **Online**. The Stick needs 50 % battery or USB power.
2. When the page says **Update 1.3.0 available**, tap **Install**, then **OK**.
3. The Stick restarts, shows **Updating** with a progress bar, and restarts again. After about a minute the page says **Firmware 1.3.0. Up to date.**

If the new firmware doesn't start, the Stick goes back to the old one by itself, and the page says so. If that was a passing problem, such as the Wi-Fi going down during the restart, tap **Try again** to install the same version once more.

To release a firmware, set `version.txt` to the new version in a PR and merge it. Then push a matching tag, such as `git tag v1.3.0 && git push origin v1.3.0`. The **Release** workflow builds and signs it, and the **Pages** workflow then publishes it next to the page.

---

## For developers

This part is for building the firmware and changing the code.

### Requirements

**Hardware**
- M5StickC Plus SE (ESP32-PICO-D4, 4 MB flash)
- USB-C cable that carries **data**, not a charge-only one

**Software**
- [VS Code](https://code.visualstudio.com/)
- **PlatformIO IDE** extension. It installs the compiler, esptool, and libraries by itself.
- Optional: the **Markdown Preview Mermaid Support** extension, to view the diagrams in `ARCHITECTURE.md`
- USB driver: macOS includes it. If the Stick doesn't show up as a port, get the driver from M5Stack's docs.

---

### Getting Started

```bash
# 1. Get the code and open it
git clone https://github.com/Joseph5105/Custom-Tamagotchi.git
code Custom-Tamagotchi

# 2. Plug in the Stick and turn it on (press the power button once)

# 3. Check that the Mac sees it. You should see /dev/cu.usbserial-XXXX
ls /dev/cu.*

# 4. Build and upload
~/.platformio/penv/bin/pio run -t upload
```

Until the v1.3.0 release has been installed over the internet, don't USB-flash `main` (version 1.3.0) onto the gift Stick: it would block that first update ([12c notes](ARCHITECTURE.md#12c-install-from-the-page)).

Expected result: on a first upload an egg appears and bobs. It waits until you press a button, and 5 minutes after that it hatches into a small orange kitten with a jingle. (A Stick with a saved pet shows that pet.) Press A (front) and it hops, and `pio device monitor` prints `BtnA: hop`.

> **Tip:** to type `pio` instead of the full path, add this line to `~/.zshrc` and open a new terminal:
> ```bash
> export PATH="$HOME/.platformio/penv/bin:$PATH"
> ```
> The commands below assume you did this.

---

### Everyday Commands

| Task | Command | VS Code UI |
|---|---|---|
| Build only (check for errors) | `pio run` | ✓ icon, top-right of the editor or the bottom bar |
| Build + upload | `pio run -t upload` | → icon |
| Serial monitor (see `Serial.println`) | `pio device monitor` (Ctrl+C to quit) | 🔌 plug icon |
| Upload, then watch the monitor | `pio run -t upload && pio device monitor` | |
| Clean build files | `pio run -t clean` | 🗑️ in Project Tasks |
| Upload the test build (serial chars act as buttons) | `pio run -e m5stick-c-test -t upload` | |
| Check the web app over Wi-Fi (test build, takes the Mac off its network for a minute) | `~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/web_check.py --join` | |
| Run the unit tests on your Mac | `pio test -e native` | |
| Chip / flash info | `pio pkg exec -p tool-esptoolpy -- esptool.py flash_id` | |

If you can't find the toolbar icons, open the **PlatformIO sidebar** (the ant-head icon) and go to **Project Tasks → m5stick-c → General**.

**Typical loop:** edit a file in `src/` → save (Cmd+S) → `pio run -t upload` → look at the Stick, or watch `pio device monitor`.

> ⚠️ Close the serial monitor before uploading. Only one program can use the USB port at a time.

More commands, such as copying the pet's save off the Stick, are in [ARCHITECTURE.md § 22](ARCHITECTURE.md#22--command-cheat-sheet).

---

### Project Structure

```
Custom-Tamagotchi/
├── platformio.ini     # Board, framework, libraries, upload/monitor speed
├── version.txt        # The firmware's version name (1.3.0). The build and the release read it (12a)
├── src/
│   ├── main.cpp       # Entry point: setup() runs once, loop() runs forever. Owns the screen table
│   ├── display.cpp    # The one full-screen canvas every screen draws into
│   ├── input.cpp      # Buttons → one InputEvents per loop (+ serial in the test build)
│   ├── settings.cpp   # Brightness + volume values
│   ├── storage.cpp    # Flash (NVS): the settings and the pet save
│   ├── save_format.cpp # The pet save's bytes and CRC (no M5 code)
│   ├── clock.cpp      # What time it is: the RTC, or counting on from the save
│   ├── power.cpp      # Dim, screen off, deep sleep, and the wake (button A or the hourly timer)
│   ├── sound.cpp      # The non-blocking melody player and the jingles
│   ├── pet.cpp        # The pet's rules: decay rates, catch-up, the action table, and the growth table (no M5 code)
│   ├── net.cpp        # Wi-Fi: Local (the Stick's own WPA2/WPA3 network and the web server: GET /api/pet, POST /api/action) or Online (home Wi-Fi and the MQTT link)
│   ├── web_api.cpp    # The web app's rules: the action parser, the action queue, the pet as JSON (no M5 code)
│   ├── anim.cpp       # The action scenes as data, and sceneAt(), which samples them (no M5 code, M9)
│   ├── messages.cpp   # Notes and voice messages from the phone: the chunk parser, reassembly, the note slots, and the voice slot (no M5 code, 13b, 15b)
│   ├── note_store.cpp # The notes' place in the spiffs partition, on the Stick (13b)
│   ├── voice_store.cpp # The voice message's place in the spiffs partition, and Listen (15b)
│   ├── adpcm.cpp      # Voice clips: the IMA ADPCM format and decoder (no M5 code, 15a)
│   ├── voice.cpp      # Plays a voice clip through the SPK2 Hat, a few blocks at a time (15a)
│   ├── update.cpp     # Signed firmware manifests: the parser and the signature check (no M5 code, 12a)
│   ├── update_crypto_psa.cpp    # The Stick's signature check, through mbedTLS (12a)
│   ├── update_crypto_native.cpp # The same check on the Mac and in CI, through OpenSSL (12a)
│   ├── update_ota.cpp # The Stick's side of an update: check, download, install, roll back (12b)
│   └── screens/
│       ├── pet_screen.cpp       # The pet in its form (bob, blink, hop, squeak), its condition, and the action bar
│       ├── stats_screen.cpp     # The Stats screen
│       ├── setup_prompt.cpp     # "Save Wi-Fi setup?" over any screen (11b)
│       ├── update_screen.cpp    # "Updating 47 %", drawn straight onto the panel (12b)
│       └── settings_screen.cpp  # The Settings menu, its pages, and Set clock
├── include/
│   ├── pet.h          # The pet model: PetState, petNew, petTick, petCatchUp, petApply, petGrowUp
│   ├── storage.h      # loadSettings/saveSettings, loadPet/savePet
│   ├── save_format.h  # encodeSave/decodeSave
│   ├── clock.h        # clockNow, clockSet
│   ├── calendar.h     # Calendar date <-> Unix seconds (no M5 code)
│   ├── power.h        # powerBoot/powerBegin/powerUpdate/powerSleep
│   ├── sound.h        # soundPlay/soundTone/soundUpdate, Note {hz, ms}, the jingles
│   ├── idle.h         # When to dim, turn off, and sleep (no M5 code)
│   ├── net.h          # netSet/netUpdate/netNextAction, the network's name and password
│   ├── web_api.h      # parseAction, postAction, petJson, ActionQueue
│   ├── sprites.h      # Kitten, egg, and action-bar icon pixel art + a color palette per form
│   ├── display.h      # The shared canvas
│   ├── input.h        # InputEvents
│   ├── screen.h       # ScreenId + Screen {enter, update, exit}
│   ├── anim.h         # Scene, Track, Beat, sceneAt()
│   ├── messages.h     # The note chunk header, Notes, notesBegin()
│   ├── adpcm.h        # The clip format, parseClip, clipDecodeBlock
│   ├── voice.h        # voicePlay/voiceUpdate
│   ├── update.h       # updateParseManifest, updateVerifyManifest, updateCheckImage
│   ├── update_ota.h   # updateBoot, updateBootInstall, updateWatch
│   ├── update_key.h   # The public half of the firmware signing key
│   ├── broker_ca.h    # The root certificate the broker's chain ends at
│   ├── pages_ca.h     # The root certificates GitHub Pages' chain ends at, for updates
│   ├── watched_tls.h  # The TLS client that feeds the loop watchdog while it connects
│   ├── settings_menu.h # The Settings menu as a table, and its yes/no question
│   └── settings.h     # Settings values + apply
├── data/              # The web page (index.html, app.js), built into the firmware and published to GitHub Pages
├── web/               # mqtt.min.js (MQTT.js 5.18.0), for the page on GitHub Pages only
├── test/              # Unit tests run on your Mac (pio test -e native): the pet, the save, the calendar, the idle rules, the web app, the HTTP checks, the MQTT frames, the scenes, the updates, the notes, voice clips, and voice messages
├── tools/             # Scripts: the doc checks, the security check, the firmware check, the version hook, the signer, shot.py, and voice_encode.py
├── .github/workflows/ # ci.yml (tests and checks), pages.yml (publishes the page), release.yml (builds and signs a release)
├── .claude/skills/    # verify-tamagotchi: drives the real Stick over serial to prove changes
├── assets/            # Preview images, and 15a's spike clips in voice/ (test build only)
├── lib/               # Your own modules/libraries (optional)
│   └── PubSubClient/  # The MQTT client, vendored with a length check (11a)
├── .pio/              # Build output + downloaded libraries (auto-made, git-ignored)
├── ARCHITECTURE.md    # Diagrams + hardware specs
└── README.md          # This file
```

#### Configuration (`platformio.ini`)

The real file has more comments. These are the settings that matter:

```ini
[platformio]
default_envs = m5stick-c       # plain `pio run` builds and uploads the normal firmware

[env:m5stick-c]
platform = espressif32@9.0.0
board = m5stick-c          # Covers the Plus / Plus SE
framework = arduino
upload_speed = 1500000     # Lower this to 115200 if uploads fail
monitor_speed = 115200     # Must match Serial.begin() in code
lib_deps = m5stack/M5Unified@0.3.1   # Pulls in M5GFX as well. PubSubClient is vendored in lib/
board_build.partitions = min_spiffs.csv   # two 1.875 MB app slots: Wi-Fi made the firmware 1.2 MB
board_build.embed_files = data/index.html data/app.js   # the web page, inside firmware.bin
extra_scripts = pre:tools/version_hook.py pre:tools/test_key_guard.py   # version.txt into FW_VERSION, and refuse a build on the test key

[env:m5stick-c-test]           # Test build: serial chars act as buttons (src/input.cpp)
extends = env:m5stick-c
build_flags = -DTAMA_TEST_HOOK
board_build.embed_files = data/index.html data/app.js assets/voice/spike-8k.ima assets/voice/spike-12k.ima assets/voice/spike-16k.ima   # plus 15a's spike clips

[env:native]                   # Unit tests on your Mac: pio test -e native
platform = native
test_framework = unity
test_build_src = yes
build_src_filter = -<*> +<pet.cpp> +<save_format.cpp> +<web_api.cpp> +<anim.cpp> +<update.cpp> +<update_crypto_native.cpp> +<messages.cpp> +<adpcm.cpp>   # the rest of src/ needs M5Unified
build_flags = -std=c++20 -fsanitize=address -fno-omit-frame-pointer   # plus OpenSSL's include and lib paths (brew install openssl)
```

To add a library, append it to `lib_deps`. PlatformIO downloads it on the next build.

---

### Hardware Quick Reference

| Thing | How to use it in code (M5Unified) |
|---|---|
| Screen, 135×240 portrait (this project) | `M5.Display.setRotation(0)`, `fillScreen()`, `drawBitmap()`, `println()`. Rotation 1 gives 240×135 landscape |
| Button A (front) | `M5.BtnA.wasPressed()`, `.isPressed()`, `.wasHold()` |
| Button B (side) | `M5.BtnB.wasPressed()` |
| Power button | `M5.BtnPWR.wasClicked()` |
| Buzzer | `soundPlay(jingle::Hatch)` or `soundTone(freqHz, ms)` (`include/sound.h`), over `M5.Speaker.tone()`. Neither blocks |
| Real-time clock | `clockNow()` / `clockSet()` (`include/clock.h`), over `M5.Rtc` |
| Battery | `M5.Power.getBatteryLevel()`, `M5.Power.isCharging()` |
| Save data | `loadPet()` / `savePet()` (`include/storage.h`), over `Preferences` |
| Sleep | `powerSleep()` (`include/power.h`): button A (`ext0` on GPIO 37) and a timer wake, over `M5.Power.deepSleep(us, false)` |
| USB present | `M5.Power.Axp192.isVBUS()` |
| Wi-Fi | `netSet(on)` (`include/net.h`), over ESP-IDF's `esp_wifi_*` and a `NetworkServer` socket. `netUpdate()` moves one web request on each loop without waiting (11b) |

⚠️ Always call `M5.update()` once per `loop()`, or button presses won't register.

Full specs and pinout are in [ARCHITECTURE.md § Hardware](ARCHITECTURE.md#4--hardware-whats-inside-the-stick).

---

### Development Guidelines

- **Never block the loop.** Use `millis()` timers instead of long `delay()` calls, so buttons and animations stay responsive. Sound goes through `sound.h`, which plays a melody a note per loop.
  ```cpp
  static uint32_t last = 0;
  if (millis() - last > 1000) { last = millis(); /* tick stats */ }
  ```
- **Keep `main.cpp` thin** as the project grows. The planned modules and who owns what are in [ARCHITECTURE.md § 7](ARCHITECTURE.md#7--module-map).
- **Sprites:** draw small (the kitten is 32×40) and scale up when drawing (×2 for a Baby, ×3 for a Child, ×4 grown). Make them with Piskel → image2cpp. Store them as `const` arrays so they live in flash, not RAM.
- **Save sparingly.** Flash wears out with heavy writing, so save pet state every few minutes or on sleep, not every loop.
- **Watch the budget.** `pio run` prints RAM and flash use. The normal build after 12c uses 70.1% of the program slot and 18.9% of RAM (61,808 B static); its `firmware.bin` is 1,407,920 B. After PR #35 (Notes from 12b in ARCHITECTURE.md) it was 69.6% (1,369,231 B) and about 19%. At milestone 8 it was 17% RAM and 62% of the program slot.
- **Commit after each milestone.** Before committing a firmware change, run the device regression (`.claude/skills/verify-tamagotchi/scripts/regress.py`, test build flashed).
- **Keep the pet rules in `pet.cpp`, free of M5 code,** so `pio test -e native` can test them on your Mac. Run it after any change to `pet.h`, `pet.cpp`, or the save format.
- **Changing `PetState`'s fields changes the save.** Bump `PET_VERSION`, update the pinned bytes in `test/test_save/`, and teach `eachField()` in `save_format.cpp` the old layout, so an old save still loads (M7 does this for version 1). A version it doesn't know reads as "no save" and the Stick starts a new pet.

---

## Troubleshooting

| Problem | Fix |
|---|---|
| No `/dev/cu.usbserial-*` port | Use a data cable, turn the Stick on, try another USB port, install the M5Stack driver |
| `Failed to connect` / `No serial data received` | The Stick is off. Press the power button once, then retry |
| Upload fails or times out | Close the serial monitor. Set `upload_speed = 115200`. Press the power button once to reset, then retry |
| `Resource busy` on upload | Something else has the port open (serial monitor, Arduino IDE). Close it |
| Screen is blank after upload | Make sure `M5.begin(cfg)` runs first in `setup()`. Press power once to reset |
| Buttons don't respond | `M5.update()` is missing from `loop()` |
| Garbled serial output | `monitor_speed` doesn't match `Serial.begin()` |
| Stick won't turn off | Hold the power button for about 6 seconds |
| Screen stays dark when you press B or PWR | It is in deep sleep (on battery, 5 minutes without a press). Press A (front). PWR and B don't wake it |
| Serial is silent after plugging in | The Stick fell asleep on battery before you plugged it in. Plugging in doesn't wake it: press A |
| Phone can't find `Tamagotchi-XXXX` | Turn Wi-Fi on in Settings. On battery, a Stick with no phone joined sleeps after 5 minutes and its network goes away: press A to wake it |
| The page at 192.168.4.1 won't load | Join the Stick's network first. Phones may warn that it has no internet: stay on it anyway |

---

## Resources

- [M5Unified API](https://github.com/m5stack/M5Unified)
- [M5Stack StickC Plus docs](https://docs.m5stack.com/)
- [PlatformIO docs](https://docs.platformio.org/)
- [Piskel](https://www.piskelapp.com/): pixel art editor
- [image2cpp](https://javl.github.io/image2cpp/): converts images into C arrays
