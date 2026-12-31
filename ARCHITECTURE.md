# 🐣 Custom Tamagotchi: Architecture and Design

> **Viewing in color:** open this file and press **Cmd+Shift+V** (Markdown Preview).
> VS Code's built-in preview does not draw the diagrams. Install the extension
> **"Markdown Preview Mermaid Support"** (by Matt Bierner) and they render in full color.
> GitHub also renders them automatically.

## How to use this doc

Find your question in the left column, then follow the link.

| You want | Go to |
|---|---|
| How the Stick and the page work today, and why they are built that way | [Part A: The system as built](#part-a-the-system-as-built), § 1 to § 16 |
| What is designed but not built yet, and the notes from the phone that are half built | [Part B: Plans and partly built work](#part-b-plans-and-partly-built-work), § 17 and § 18 |
| The open risks and questions | [§ 19 Open risks and questions](#19-️-open-risks-and-questions) |
| Which milestones are done, and where each one is described | [Milestone status](#milestone-status), below |
| What a milestone had to prove, and the evidence that it did | [Part C: Milestone plan and records](#part-c-milestone-plan-and-records) |
| A command to build, flash, test, or back up the pet | [§ 22 Command cheat sheet](#22--command-cheat-sheet) |
| Which file or module owns what | [§ 3 file table](#3--what-the-code-does-today) and [§ 7 Module map](#7--module-map) |
| The broker's topic rules, as a table, as diagrams, and how to set them | [§ 15: the broker rules](#broker-rules) |

New to the project? Read § 1 for the whole system in two pictures, then § 3 for what the code does, then the numbered section of the part you care about.

Section numbers never change. Code comments, scripts, and skills cite them as "ARCHITECTURE.md section 15" or "§ 15", so a new section takes the next free number instead of shifting the others. A milestone's design is in its numbered section. Its checklist and its record, "Notes from 12b" for example, are in Part C under the milestone's id.

## Contents

- [How to use this doc](#how-to-use-this-doc)
- [Milestone status](#milestone-status)
- [Color key](#color-key)
- [Part A: The System as Built](#part-a-the-system-as-built)
  - [1. 🗺️ The Big Picture](#1-️-the-big-picture)
  - [2. 🔄 What Happens When You Hit "Upload"](#2--what-happens-when-you-hit-upload)
  - [3. 🧠 What the Code Does Today](#3--what-the-code-does-today)
  - [4. 🔧 Hardware: What's Inside the Stick](#4--hardware-whats-inside-the-stick)
  - [5. 💾 How the 4 MB of Flash Is Used](#5--how-the-4-mb-of-flash-is-used)
  - [6. 🎯 Goals and Constraints](#6--goals-and-constraints)
  - [7. 🧩 Module Map](#7--module-map)
  - [8. 🐾 The Pet Model (the heart of the design)](#8--the-pet-model-the-heart-of-the-design)
  - [9. 🖥️ Screens and Navigation](#9-️-screens-and-navigation)
  - [10. ⏰ Time, Saving, and Catch-Up](#10--time-saving-and-catch-up)
  - [11. 🔋 Power (milestone 6) ✅](#11--power-milestone-6-)
  - [12. 🔊 Sound (milestone 7) ✅ and 📡 Wi-Fi (milestone 8) ✅](#12--sound-milestone-7--and--wi-fi-milestone-8-)
  - [13. 🎬 Action Animations (milestone 9)](#13--action-animations-milestone-9)
  - [14. 🌍 Online Play (milestone 10)](#14--online-play-milestone-10)
  - [15. 🛡️ Security Hardening (milestone 11)](#15-️-security-hardening-milestone-11)
  - [16. 📦 Updates Over the Internet (milestone 12)](#16--updates-over-the-internet-milestone-12)
- [Part B: Plans and Partly Built Work](#part-b-plans-and-partly-built-work)
  - [17. 💌 Messages from the Phone (milestone 13, partly built; voice in milestone 15)](#17--messages-from-the-phone-milestone-13-partly-built-voice-in-milestone-15)
  - [18. 🎁 Ready to Give (milestone 14, planned)](#18--ready-to-give-milestone-14-planned)
  - [19. ⚠️ Open Risks and Questions](#19-️-open-risks-and-questions)
- [Part C: Milestone Plan and Records](#part-c-milestone-plan-and-records)
  - [The Done-when table](#the-done-when-table)
  - [Notes from milestones 3a to 8](#notes-from-milestones-3a-to-8)
  - [Plan for milestones 9 and 10](#plan-for-milestones-9-and-10)
  - [Milestone 11](#milestone-11)
  - [Milestone 12](#milestone-12)
  - [Milestone 13](#milestone-13)
  - [Milestone 14](#milestone-14)
  - [Milestone 15](#milestone-15)
- [Part D: Reference](#part-d-reference)
  - [20. 📁 Project Files: Current and Planned](#20--project-files-current-and-planned)
  - [21. 🚀 Where This Is Going](#21--where-this-is-going)
  - [22. 🧰 Command Cheat Sheet](#22--command-cheat-sheet)

## Milestone status

This table is the current status. The ✅ marks in Part C's Done-when table, and "planned" or "not yet" notes inside a section, can lag behind it. Milestones 0 to 2 came before this plan ([§ 21](#21--where-this-is-going)).

| Milestone | Status | Design | Checklist and notes | PR |
|---|---|---|---|---|
| 3a | ✅ Built | [§ 9](#9-️-screens-and-navigation) | [3a](#3a-screen-interface-and-shared-canvas) | [#2](https://github.com/Joseph5105/Custom-Tamagotchi/pull/2) |
| 3b | ✅ Built | [§ 9](#9-️-screens-and-navigation) | [3b](#3b-action-bar) | [#3](https://github.com/Joseph5105/Custom-Tamagotchi/pull/3) |
| 4 | ✅ Built | [§ 8](#8--the-pet-model-the-heart-of-the-design) | [4](#4-stats-and-decay) | [#4](https://github.com/Joseph5105/Custom-Tamagotchi/pull/4) |
| 5 | ✅ Built | [§ 10](#10--time-saving-and-catch-up) | [5](#5-save-and-rtc-catch-up) | [#5](https://github.com/Joseph5105/Custom-Tamagotchi/pull/5), [#7](https://github.com/Joseph5105/Custom-Tamagotchi/pull/7) |
| 6 | ✅ Built | [§ 11](#11--power-milestone-6-) | [6](#6-dim-screen-off-deep-sleep-timer-wake) | [#6](https://github.com/Joseph5105/Custom-Tamagotchi/pull/6) |
| 7 | ✅ Built | [§ 8](#8--the-pet-model-the-heart-of-the-design) | [7](#7-evolution-and-jingles) | [#8](https://github.com/Joseph5105/Custom-Tamagotchi/pull/8) |
| 8 | ✅ Built | [§ 12](#12--sound-milestone-7--and--wi-fi-milestone-8-) | [8](#8-wi-fi-companion-app) | [#9](https://github.com/Joseph5105/Custom-Tamagotchi/pull/9) |
| 9a | ✅ Built | [§ 13](#13--action-animations-milestone-9) | [9a](#9a-screenshot-hook-no-visible-change) | [#11](https://github.com/Joseph5105/Custom-Tamagotchi/pull/11) |
| 9b | ✅ Built, operator review open | [§ 13](#13--action-animations-milestone-9) | [9b](#9b-scene-engine-and-the-feed-scene) | [#13](https://github.com/Joseph5105/Custom-Tamagotchi/pull/13) |
| 9c | ✅ Built, operator review open | [§ 13](#13--action-animations-milestone-9) | [9c](#9c-the-other-scenes) | [#15](https://github.com/Joseph5105/Custom-Tamagotchi/pull/15) |
| 10a | ✅ Built | [§ 14](#14--online-play-milestone-10) | [10a](#10a-wi-fi-modes-home-wi-fi-setup-and-the-clock) | [#12](https://github.com/Joseph5105/Custom-Tamagotchi/pull/12) |
| 10b | ✅ Built | [§ 14](#14--online-play-milestone-10) | [10b](#10b-the-mqtt-link) | [#14](https://github.com/Joseph5105/Custom-Tamagotchi/pull/14) |
| 10c | ✅ Built | [§ 14](#14--online-play-milestone-10) | [10c](#10c-the-page-online) | [#16](https://github.com/Joseph5105/Custom-Tamagotchi/pull/16) |
| 11a | ✅ Built | [§ 15](#15-️-security-hardening-milestone-11) | [11a](#11a-a-patched-mqtt-library) | [#20](https://github.com/Joseph5105/Custom-Tamagotchi/pull/20) |
| 11b | ✅ Built | [§ 15](#15-️-security-hardening-milestone-11) | [11b](#11b-setup-confirmed-on-the-stick) | [#22](https://github.com/Joseph5105/Custom-Tamagotchi/pull/22), [#24](https://github.com/Joseph5105/Custom-Tamagotchi/pull/24) |
| 11c | ✅ Built. The broker rules are set and pass `online_check.py` (2026-12-20, [steps](#setting-the-broker-rules)) | [§ 15](#15-️-security-hardening-milestone-11) | [11c](#11c-wpa3-the-pages-csp-broker-rules) | [#23](https://github.com/Joseph5105/Custom-Tamagotchi/pull/23), [#24](https://github.com/Joseph5105/Custom-Tamagotchi/pull/24) |
| Heap floor | ✅ Built | — | [heap floor](#the-heap-floor-fix) | [#27](https://github.com/Joseph5105/Custom-Tamagotchi/pull/27) |
| 12a | ✅ Built, real key in | [§ 16](#16--updates-over-the-internet-milestone-12) | [12a](#12a-versions-and-signed-manifests) | [#29](https://github.com/Joseph5105/Custom-Tamagotchi/pull/29), [#31](https://github.com/Joseph5105/Custom-Tamagotchi/pull/31), [#32](https://github.com/Joseph5105/Custom-Tamagotchi/pull/32) |
| 12b | ✅ Built, with its safety fixes | [§ 16](#16--updates-over-the-internet-milestone-12) | [12b](#12b-download-install-and-roll-back) | [#33](https://github.com/Joseph5105/Custom-Tamagotchi/pull/33), [#35](https://github.com/Joseph5105/Custom-Tamagotchi/pull/35), [#37](https://github.com/Joseph5105/Custom-Tamagotchi/pull/37), [#38](https://github.com/Joseph5105/Custom-Tamagotchi/pull/38) |
| 12c | 🟡 Partly built: the page and the Pages workflow are in. The live check waits for the v1.3.0 tag | [§ 16](#16--updates-over-the-internet-milestone-12) | [12c](#12c-install-from-the-page) | [#41](https://github.com/Joseph5105/Custom-Tamagotchi/pull/41) |
| 13a | ✅ Settled: voice moves to M15 | [§ 17](#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15) | [13a](#13a-spike-can-the-buzzer-speak-) | — |
| 13b | ✅ Built | [§ 17](#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15) | [13b](#13b-the-message-trip-and-its-storage) | [#34](https://github.com/Joseph5105/Custom-Tamagotchi/pull/34) |
| 13c | ⬜ Planned | [§ 17](#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15) | [13c](#13c-the-composer-the-bubble-read-receipts) | — |
| 14a | ⬜ Planned | [§ 18](#18--ready-to-give-milestone-14-planned) | [14a](#14a-quiet-hours-and-at-in-utc) | — |
| 14b | ⬜ Planned | [§ 18](#18--ready-to-give-milestone-14-planned) | [14b](#14b-setup-with-only-her-wi-fi) | — |
| 14c | ⬜ Planned | [§ 18](#18--ready-to-give-milestone-14-planned) | [14c](#14c-the-dress-rehearsal) | — |
| 15a | ✅ Done: clips and jingles play through the Hat, and the operator picked 12 kHz by ear (2026-12-26) | [§ 17](#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15) | [15a](#15a-sound-through-the-spk2-hat) | [#45](https://github.com/Joseph5105/Custom-Tamagotchi/pull/45) |
| 15b | ✅ Done: a recording from the operator's phone played on the Stick through the Hat (2026-12-26) | [§ 17](#17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15) | [15b](#15b-voice-messages) | [#45](https://github.com/Joseph5105/Custom-Tamagotchi/pull/45) |

<a id="color-key"></a>


**Color key used in every diagram**

| Color | Meaning |
|---|---|
| 🟦 Blue | Your Mac / VS Code / software tools |
| 🟩 Green | Your code |
| 🟧 Orange | The ESP32 brain (CPU, memory) |
| 🟪 Purple | Things you see and hear (screen, buzzer) |
| 🟨 Yellow | Inputs (buttons, mic, clock) |
| 🟥 Red | Power (battery, USB, power chip) |

---

# Part A: The System as Built

Sections 1 to 16 describe what runs on the Stick and the page now: the toolchain, the hardware, the code, and the decisions behind them. A few steps inside § 16 (12c) are not built yet. The [milestone status](#milestone-status) table says which.

Some sections were written as plans before their milestone was built. Each one says "as built" where the code differs, and its Part C notes give the details. Where a later milestone changed a section, a note near its top says what changed.

## 1. 🗺️ The Big Picture

Two pictures cover the whole system. The first shows how your code gets onto the Stick. The second shows who the Stick talks to once it runs.

**Building and flashing.**

```mermaid
flowchart LR
    subgraph MAC["💻 YOUR MAC"]
        VS["VS Code<br/>+ PlatformIO"]
        SRC["src/*.cpp<br/>(your pet code)"]
        INI["platformio.ini<br/>(settings)"]
        LIBS["M5Unified + M5GFX<br/>(libraries)"]
        COMP["Compiler<br/>(xtensa-esp32 gcc)"]
        BIN["firmware.bin<br/>(the finished program)"]
        TOOL["esptool<br/>(the uploader)"]
    end

    USB(["🔌 USB-C data cable<br/>/dev/cu.usbserial-…"])

    subgraph STICK["🟧 M5StickC Plus SE"]
        FLASH["4 MB Flash<br/>(program lives here)"]
        CPU["ESP32-PICO-D4<br/>dual core @ 240 MHz"]
        HW["Screen · Buzzer · Buttons<br/>Clock · Mic · IR · Battery"]
    end

    SRC --> COMP
    INI --> COMP
    LIBS --> COMP
    VS -. runs .-> COMP
    COMP --> BIN --> TOOL --> USB --> FLASH --> CPU <--> HW

    classDef mac fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef wire fill:#374151,stroke:#9ca3af,color:#fff
    class VS,COMP,TOOL,LIBS,INI mac
    class SRC,BIN code
    class FLASH,CPU brain
    class HW out
    class USB wire
```

**In one sentence:** you write C++ in `src/`, PlatformIO compiles it into `firmware.bin`, esptool sends it over USB into the Stick's flash memory, and the ESP32 runs it every time it powers on.

**Running.** The Net entry on Settings' Network page picks the mode, and only one runs at a time. Off uses no radio. Local makes the Stick its own Wi-Fi network, and the phone opens the page the Stick serves (§ 12). Online joins the home Wi-Fi: the page comes from GitHub Pages, and the phone and the Stick meet at an EMQX broker (§ 14). Firmware updates come from GitHub Pages too, signed by the release workflow (§ 16).

```mermaid
flowchart LR
    subgraph HOME["🏠 Where the Stick is"]
        STICK["🟧 Stick<br/>the pet, its save,<br/>and the page in its firmware"]
        LPHONE["📱 Phone on the Stick's Wi-Fi<br/>Local mode"]
        ROUTER["Home Wi-Fi router"]
    end

    subgraph CLOUD["🌐 Internet, free services"]
        BROKER["EMQX broker<br/>holds the last state<br/>and queued actions and notes"]
        PAGES["GitHub Pages<br/>the page, and signed firmware"]
    end

    RPHONE["📱 Phone anywhere<br/>Online mode"]
    GH["GitHub Actions<br/>builds, signs, publishes"]

    LPHONE -- "http://192.168.4.1<br/>page, state, actions" --> STICK
    STICK -- "Online: joins" --> ROUTER
    ROUTER -- "MQTT over TLS" --> BROKER
    ROUTER -. "HTTPS: update check and download" .-> PAGES
    RPHONE -- "HTTPS: loads the page" --> PAGES
    RPHONE -- "MQTT over secure WebSocket" --> BROKER
    GH -- "publishes" --> PAGES

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    class LPHONE,RPHONE out
    class BROKER,PAGES,GH,ROUTER svc
    class STICK brain
```

Nothing on the internet ever connects in to the Stick. It always opens the connection itself, to the broker or to GitHub Pages.

---

## 2. 🔄 What Happens When You Hit "Upload"

This is the path of a USB upload from your Mac. An update over the internet takes another path, described in § 16.

```mermaid
sequenceDiagram
    autonumber
    actor You
    participant VS as 🟦 VS Code / pio
    participant C as 🟦 Compiler
    participant E as 🟦 esptool
    participant S as 🟧 Stick (ESP32)

    You->>VS: Click Upload (or `pio run -t upload`)
    VS->>VS: Read platformio.ini<br/>(board = m5stick-c, libs = M5Unified)
    VS->>C: Compile src/ + libraries
    C-->>VS: firmware.elf → firmware.bin (~543 KB)
    VS->>E: Send firmware.bin
    E->>S: Wiggle DTR/RTS lines → reboot into bootloader mode
    E->>S: Write data @ 1,500,000 baud
    E->>S: Verify hash ✅
    E->>S: Hard reset (RTS pin)
    S->>S: Boot → run setup() → loop() forever
    S-->>You: 📺 the kitten appears
```

The ~543 KB in step 4 was the size before Wi-Fi. Today's `firmware.bin` is about 1.37 MB (§ 5).

There are two build environments:

| Env | Command | What it is |
|---|---|---|
| `m5stick-c` | `pio run -t upload` | The normal firmware |
| `m5stick-c-test` | `pio run -e m5stick-c-test -t upload` | Adds `-DTAMA_TEST_HOOK`. Serial characters act as button presses so an agent or script can drive the pet (see `.claude/skills/verify-tamagotchi/`) |

---

<a id="3--what-the-code-does-today-milestone-8"></a>

## 3. 🧠 What the Code Does Today

This section is the map of the firmware: what runs at power-on, what runs in every pass of the loop, and which file owns which job. The diagram shows `setup()` and `loop()` as milestone 8 left them. [Added since milestone 8](#added-since-milestone-8), below it, has the steps that milestones 9 to 13b added. The file table is current.

```mermaid
flowchart TD
    PWR(["🔋 Power on / reset<br/>or a wake from deep sleep"]) --> SETUP

    subgraph SETUP["setup() · runs ONCE per boot"]
        direction TB
        S0["powerBoot(): wake cause<br/>(timer wake: keep the screen dark)"]
        S1["M5.begin(cfg)"]
        S2["loadSettings()<br/>brightness, volume from flash"]
        S4["loadPet() · clockBegin()<br/>petCatchUp(pet, clockNow())<br/>or petNew() if no save · save"]
        S5["powerBegin(): screen on, or dark when a<br/>timer wake finds no need · applySettings()<br/>(Wi-Fi Local or Online? start it)<br/>care jingle · grew while off? → its jingle"]
        S3["displayBegin(): one full-screen canvas<br/>Pet enter(): draw kitten"]
        S0 --> S1 --> S2 --> S4 --> S5 --> S3
    end

    SETUP --> LOOP

    subgraph LOOP["loop() · ~100× per second"]
        direction TB
        L1["M5.update() · soundUpdate()<br/>(next note of a melody)<br/>netUpdate(): answer one web request,<br/>or take the home Wi-Fi join one step"]
        L2["readInput()<br/>buttons → InputEvents<br/>(+ serial in test build)"]
        LT["petCatchUp(pet, clockNow()): a minute at a time<br/>(test build: t = petTick(pet, 60), m = 1 min, n = new pet)"]
        LP{"powerUpdate(): idle 30 s dim · 60 s off<br/>5 min sleep (not on USB, not with a phone joined)<br/>a press that wakes the screen is dropped"}
        LZ(["exit() · save · Wi-Fi off · deep sleep<br/>until A or the hourly timer"])
        L3["next = current screen's update(in, now)<br/>Pet: bob · blink · hop · squeak · condition · action bar → petApply(), Stats item → Stats, hold A → Settings<br/>Stats: A / hold A / PWR → Pet<br/>Settings: B next · A change or open a page · hold A / PWR back to the menu, then → Pet"]
        LW["NTP synced? → setClock(), the last tick moves too<br/>a web action queued? → petAct(): petApply()<br/>· its jingle · a hop, as A on the bar"]
        LS["pet changed? → save<br/>stage changed? → Stage line · jingle · save<br/>5 min since a save? → save"]
        L4{"next ≠ current?"}
        L5["change tone<br/>old exit() · new enter() · save<br/>(Settings exit saves settings)"]
        L6["delay(10 ms)"]
        L1 --> L2 --> LT --> LP
        LP -- sleep --> LZ
        LP -- "awake / dim / off<br/>(off: no screen update)" --> LW
        LW --> L3 --> LS --> L4
        L4 -- yes --> L5 --> L6
        L4 -- no --> L6
        L6 --> L1
    end

    classDef power fill:#991b1b,stroke:#f87171,color:#fff
    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef input fill:#a16207,stroke:#fde047,color:#fff
    class PWR power
    class S0,S1,S2,S3,S4,S5,LT,LP,LW,LS,L4,L5,L6 code
    class LZ power
    class L1,L2,L3 input
```

| File | Owns |
|---|---|
| `src/main.cpp` | `setup()`, `loop()`, the screen table, the only code that changes screens, the one `PetState`, its catch-up, when it is saved (deep sleep included), the jingle for each new stage, the timer wake's care check, applying web actions, `setClock()` (from Set clock or NTP), and the `[state]` test-hook line |
| `include/screen.h` | `ScreenId` and `Screen {enter, update, exit}` |
| `src/screens/pet_screen.cpp` | The pet screen: each form's look (sprite, palette, scale), its animation timers, the pet's condition cues, the action bar and its jingles, `petAct()` (an action with its jingle, from the bar or the web), and the `bar=` and `bob_ms=` fields of `[state]` |
| `src/screens/stats_screen.cpp` | The Stats screen: the four stats as bars, then stage (and an adult's form), age, poops, sleep, health, and care mistakes |
| `include/settings_menu.h` | The Settings menu as one table of entries (page, kind, label), the cursor's moves, and the yes/no question (`confirmStep()`). Pure, tested by `test_settings_menu` |
| `src/screens/settings_screen.cpp` | Draws the Settings menu and its pages (Network, Clock, About), the Set clock editor, the question, the strings it shows (its `text` block of `Str` ids), and the `[settings]` info line |
| `include/settings.h`, `src/settings.cpp` | The brightness, volume, Wi-Fi mode (`WifiMode`) and language (`Lang`), and `tr(Str)`. The volume goes to `sound`, the brightness through `power`, the Wi-Fi mode to `net` |
| `include/strings.def`, `include/i18n.h`, `src/i18n.cpp` | Every string the Stick draws, in English and Traditional Chinese, one row each, and the `Str` ids and `tr()` made from it (§ 9, "Language"). Pure, tested by `test_i18n` |
| `src/font_zh.cpp`, `tools/font_subset.py` | efont's 12 and 16 px Traditional Chinese, cut down to printable ASCII and the table's characters. The script makes the file from the table, and `--check` fails when it is stale |
| `include/net.h`, `src/net.cpp` | Wi-Fi: one mode at a time. Local is the WPA2/WPA3 access point (WPA3 since 11c), its name and password, the web server and its routes, and the action queue. Online joins the home Wi-Fi, retries with backoff, and starts NTP. Since 10b it also runs the MQTT link to the broker, and since 13b the `msg` topic. The only code that uses the radio |
| `include/web_api.h`, `src/web_api.cpp` | The web app's rules: the action body parser, the setup form parser, the action queue, the answers, and the pet as JSON. Plain C++ |
| `data/index.html`, `data/app.js` | The web page, built into `firmware.bin` |
| `include/sound.h`, `src/sound.cpp` | The melody player: `soundPlay()`, `soundTone()`, `soundUpdate()`, the volume, and the jingles. The only code that uses `M5.Speaker` |
| `include/power.h`, `src/power.cpp` | The idle timers, the backlight (dim, off), deep sleep and its wake sources, the wake cause, USB detection, and the `f` and `u` test-hook overrides |
| `include/idle.h` | The idle state machine: `PowerState`, the 30 s / 60 s / 5 min times, and the rule that a press that wakes the screen does nothing else. Plain C++ |
| `include/clock.h`, `src/clock.cpp` | `clockNow()`: Unix seconds from the RTC, or from the save when the RTC has no time, then counting `millis()`. `clockSet()` for Set clock and NTP, and `clockSource()`: millis, RTC, or NTP |
| `include/storage.h`, `src/storage.cpp` | NVS namespace `tama`: the settings keys (`bright`, `volume`, `wifimode`, and M8's `wifi`, moved on the first load), the Wi-Fi password `wifipass`, the home setup (`homessid`, `homepass`, `mqtthost`, `mqttuser`, `mqttpass`, `tz`), and the pet blob `pet`. Skips a pet write that would change nothing. Since 10b it also keeps the Stick id `mqttid`, and since 12b the update keys `fwfloor`, `fwtry`, `fwfail`, `fwget`, and `fwtime`. Since the 2026-12-22 scan, `held` (a new egg still in its box) and `petold` (a save this firmware couldn't read, kept until one that can) |
| `include/save_format.h`, `src/save_format.cpp` | The pet blob's bytes: encode, decode, CRC-16, and `chooseSave()`, boot's choice between `pet` and `petold`. Plain C++ |
| `include/calendar.h` | Calendar date ↔ Unix seconds, for the RTC and Set clock, and NTP's UTC as local time in the saved zone. Plain C++ |
| `include/display.h`, `src/display.cpp` | The one full-screen `M5Canvas` that every screen draws into, and `displayPush()`, which shows it. In the test build: the `s` screenshot dump, and the push times behind `fps=` |
| `src/input.cpp` | `readInput()`: turns M5 button state (and test-build serial chars) into one `InputEvents` per loop. The test build's `s` prints a screenshot at once |
| `tools/shot.py` | Turns the test build's screenshot dump into a PNG, with only the Python standard library. Its docstring is the dump format. `--self-test` round-trips a known image |
| `include/pet.h`, `src/pet.cpp` | `PetState`, `petNew()`, `petTick()`, `petCatchUp()`, `petHold()`, `petApply()`, `petNeedsCare()`, `petGrowUp()`, `petClockMoved()`: the decay rates, the growth table, neglect and sickness, the catch-up guards, the action table, and what counts as needing care. Plain C++ with no M5 include |
| `test/test_pet/`, `test/test_save/`, `test/test_calendar/`, `test/test_idle/`, `test/test_web/` | Native unit tests for the pet model, the save blob, the calendar math, the idle rules, and the web app's rules, run on the Mac with `pio test -e native` |
| `include/sprites.h` | The 32×40 kitten and a palette for each adult and the Elder. The 16×20 egg. The 10×10 icons, drawn ×2: the action bar, Medicine, and the poop |
| `include/anim.h`, `src/anim.cpp` | The action scenes as data (`SCENES`), and `sceneAt()`, which says what to draw at a time into a scene. Plain C++ (§ 13) |
| `include/messages.h`, `src/messages.cpp` | Notes and voices from the phone: the chunk header parser, the reassembly, the start limit, the note slots, and the voice slot. Plain C++ (§ 17) |
| `src/note_store.cpp` | The notes' 64 KB of the spiffs partition on the Stick, written with `esp_partition_write` (§ 17) |
| `src/voice_store.cpp` | The voice's 64 KB of the spiffs partition, mapped into memory so the clip plays from flash, and Listen (§ 17) |
| `include/update.h`, `src/update.cpp` | The signed manifest: the parser, the signature check, and the image's length and SHA-256 check. Plain C++ (§ 16) |
| `src/update_crypto_psa.cpp`, `src/update_crypto_native.cpp` | The ECDSA check itself: mbedTLS's PSA API on the Stick, OpenSSL on the Mac and in CI |
| `include/update_ota.h`, `src/update_ota.cpp` | The Stick's side of an update: the check over HTTPS, the install at boot, the health mark, the rollback deadline, and `fwfloor` (§ 16) |
| `include/update_key.h` | The public half of the firmware signing key |
| `include/broker_ca.h`, `include/pages_ca.h` | The root certificates the broker's chain and GitHub Pages' chain end at |
| `include/watched_tls.h` | The TLS client of the broker and of `httpsGet()`, which feeds the loop watchdog between a connect's stages |
| `src/screens/setup_prompt.cpp` | The "Save Wi-Fi setup?" prompt, over any screen, for 60 s (11b) |
| `src/screens/update_screen.cpp` | The "Updating 47 %" screen, drawn straight onto the panel because the canvas doesn't exist yet (12b) |
| `lib/PubSubClient/` | The MQTT client 2.8, vendored with a length check (11a), and a callback that sees the retain flag and decides the PUBACK |
| `test/test_anim/`, `test/test_http/`, `test/test_mqtt_frame/`, `test/test_update/`, `test/test_messages/` | Native tests added from M9 on: the scenes, the web server's request checks, malformed MQTT frames, signed manifests and installs, and notes |
| `tools/` | Besides `shot.py`: `security-check.py`, `check-firmware.sh`, the version hook and test-key guard, `make-manifest.py` (the signer), `update-key-header.py`, `signing-key.sh`, and the doc checks `doc-lossless-check.py` and `doc-anchors.py` |

<a id="added-since-milestone-8"></a>

**Added since milestone 8.** The boot now runs in this order. The new steps are in orange.

```mermaid
flowchart TD
    B0["powerBoot: the wake cause"] --> B1["M5.begin"]
    B1 --> B2["loadSettings"]
    B2 --> B3["loadPet, clockBegin,<br/>petCatchUp or petNew, save"]
    B3 --> B4["updateBoot, 12b:<br/>read fwfloor, note an update<br/>that didn't start"]
    B4 --> B5["notesBegin, 13b:<br/>load the kept notes"]
    B5 --> B6["powerBegin"]
    B6 --> B7{"updateBootInstall, 12b:<br/>an install waiting?"}
    B7 -- "yes" --> B8["download into the other slot,<br/>check it, restart into it"]
    B7 -- "no, or it failed" --> B9["loop watchdog on, 12b:<br/>a loop stuck 30 s restarts the Stick"]
    B9 --> B10["applySettings:<br/>start Local or Online"]
    B10 --> B11["displayBegin, the screen's enter"]
    B11 --> LOOP(["loop"])

    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    class B0,B1,B2,B3,B6,B10,B11,LOOP code
    class B4,B5,B7,B8,B9 brain
```

The loop gained these steps. Each still does a little work and returns, so the loop never blocks.

| Step in `loop()` | Added in | What it does |
|---|---|---|
| `netUpdate()` also runs the MQTT link | 10b | In Online, it keeps the broker connection, publishes the state, and queues actions and update commands from the broker |
| The scene | 9b, 9c | `pet_screen` draws the running scene each pass. Short presses and web actions wait until it ends (§ 13) |
| The check-in hold | 10b, 13b | On a timer wake in Online, the Stick stays awake for the check-in, longer while a note's chunks arrive |
| `updateWatch()` | 12b | A minute after MQTT first came up, it marks a new firmware valid and raises `fwfloor` |
| `netNextCommand()` then `updateCommand()` | 12b | A `check` from the broker runs once the screen dims. An `install` saves the pet and restarts into the boot install above |

The sections that explain them: § 13 for scenes, § 14 for the MQTT link, § 16 for updates, and § 17 for notes.

> 💡 **Key idea:** every microcontroller program has this shape. `setup()` prepares
> everything once, then `loop()` repeats forever. The design below keeps that shape.
> It only changes what the loop calls.

---

## 4. 🔧 Hardware: What's Inside the Stick

The parts on the board and how they connect. The spec sheet after the diagram says what each part means for the pet.

```mermaid
flowchart TB
    subgraph POWER["🟥 POWER"]
        USBC["USB-C port<br/>5 V in + data"]
        PMIC["AXP192<br/>power management chip"]
        BAT["120 mAh LiPo battery"]
        PBTN["Power button<br/>click = on · readable in code<br/>hold ~6 s = off"]
    end

    subgraph BRAIN["🟧 BRAIN: ESP32-PICO-D4"]
        CORE["2 × Xtensa LX6 cores<br/>240 MHz"]
        RAM["520 KB SRAM<br/>(~320 KB free for you)"]
        FL["4 MB Flash<br/>program + saved data"]
        RADIO["📡 Wi-Fi 2.4 GHz<br/>+ Bluetooth"]
    end

    subgraph IN["🟨 INPUTS"]
        BA["Button A (front)<br/>GPIO 37"]
        BB["Button B (side)<br/>GPIO 39"]
        RTC["BM8563 real-time clock<br/>keeps time while asleep"]
        MIC["SPM1423 microphone"]
    end

    subgraph OUT["🟪 OUTPUTS"]
        LCD["1.14″ color LCD<br/>135 × 240 px · ST7789V2"]
        BUZ["Passive buzzer<br/>GPIO 2"]
        IR["IR transmitter<br/>GPIO 9"]
        LED["Red LED<br/>GPIO 10"]
    end

    USBC --> PMIC
    BAT <--> PMIC
    PBTN --> PMIC
    PMIC -- "3.3 V" --> BRAIN
    USBC <-. "serial (USB-UART bridge)" .-> CORE
    BA --> CORE
    BB --> CORE
    RTC <-- "I²C" --> CORE
    MIC --> CORE
    CORE -- "SPI" --> LCD
    CORE -- "PWM" --> BUZ
    CORE --> IR
    CORE --> LED
    CORE <--> RAM
    CORE <--> FL
    CORE <--> RADIO

    classDef power fill:#991b1b,stroke:#f87171,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    classDef input fill:#a16207,stroke:#fde047,color:#fff
    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    class USBC,PMIC,BAT,PBTN power
    class CORE,RAM,FL,RADIO brain
    class BA,BB,RTC,MIC input
    class LCD,BUZ,IR,LED out
```

### 📋 Spec Sheet

| | Part | Spec | What it means for your pet |
|---|---|---|---|
| 🟧 | **CPU** | ESP32-PICO-D4, rev v1.1, dual core, 240 MHz ✅ | Plenty fast for animation, menus, and Wi-Fi |
| 🟧 | **Flash** | 4 MB ✅ (your app partition: 1.875 MB since M8) | Program, sprites, the web page, save data |
| 🟧 | **RAM** | 520 KB (327 KB usable, 61.6 KB static use after 12b's fixes, 57 KB at M8) ✅ | Room for game state, one full-screen buffer (~65 KB), and Wi-Fi (~65 KB while on) |
| 🟧 | **Crystal** | 40 MHz ✅ | Internal timing |
| 🟧 | **Wireless** | Wi-Fi 2.4 GHz + Bluetooth ✅ | Companion web app (milestone 8): the Stick is its own access point. Since M10 it can join home Wi-Fi instead, for online play, updates, and notes |
| 🟪 | **Screen** | 1.14″ TFT, 135×240, ST7789V2 ✅ | Portrait, kitten drawn ×4 |
| 🟪 | **Buzzer** | Passive piezo | Beeps, jingles, rough sound clips |
| 🟪 | **IR LED** | Transmitter | Fun extra: "talk" to TVs or other pets |
| 🟨 | **Buttons** | A (front), B (side), Power ✅ | Select / confirm / cancel |
| 🟨 | **Clock** | BM8563 RTC ✅ at I²C 0x51 | Pet ages and gets hungry while the Stick is off. It came never set, so reads failed until Set clock wrote it (§ 13, risk 1) |
| 🟨 | **Mic** | SPM1423 PDM | Could record sounds or react to noise |
| 🟥 | **Power** | AXP192 PMIC ✅ at I²C 0x34 + 120 mAh LiPo | Charge with USB-C, use deep sleep to save battery |
| ⬛ | **Not on SE** | No motion sensor (IMU) | No "shake to play" |

✅ = read directly from **your** device or from the build output. ⚠️ = documented but not confirmed on your device.
Everything else comes from M5Stack's M5StickC Plus documentation.

---

## 5. 💾 How the 4 MB of Flash Is Used

The flash is cut into fixed regions by a partition table. Each region has one job.

```mermaid
flowchart LR
    A["🟧 Bootloader<br/>+ partition table"] --> D["🟨 NVS · 20 KB<br/>settings + pet save<br/>(0x9000, the same in both tables)"]
    D --> B["🟩 YOUR APP<br/>1.875 MB slot<br/>(1.22 MB used = 62%)"]
    B --> C["🟦 2nd app slot<br/>1.875 MB<br/>(for over-the-air updates)"]
    C --> E["🟪 SPIFFS · 128 KB<br/>(unused)<br/>+ 64 KB core dump"]

    classDef a fill:#c2410c,stroke:#fdba74,color:#fff
    classDef b fill:#166534,stroke:#4ade80,color:#fff
    classDef c fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef d fill:#a16207,stroke:#fde047,color:#fff
    classDef e fill:#6b21a8,stroke:#c084fc,color:#fff
    class A a
    class B b
    class C c
    class D d
    class E e
```

Since M8 the Stick uses the `min_spiffs.csv` table that ships with the ESP32 Arduino core, in place of the default one. Wi-Fi, its network stack, and the web server made `firmware.bin` 1.2 MB, 93 % of the old 1.25 MB slot. The page lives inside the firmware, so the 1.4 MB of SPIFFS had no use, and the change moved it to the app slots. NVS and `otadata` keep their offsets (0x9000 and 0xe000), so an upload in either direction leaves the saved pet and settings alone. That was checked on the Stick (Notes from 8).

**Since the diagram was drawn.** The diagram shows M8's sizes. After 12b's fixes, the normal firmware is 1,369,231 B, 69.6 % of the slot (Notes from 12b). After 12c, `pio run` reports 70.1 % (the image file is 1,407,920 B). The second app slot is now in use: an update over the internet downloads into it (§ 16). The SPIFFS partition is no longer unused either: since 13b, its first 64 KB hold the notes, with no file system (§ 17), and since 15b the other 64 KB hold the voice. The last 8 KB of the 64 KB core dump partition (0x3FE000) hold the save mirror (§ 10).

---


## 6. 🎯 Goals and Constraints

The design has to support everything left on the roadmap: a menu, stats that decay, saving, catching up after time away, deep sleep, evolution, sound, and a Wi-Fi app. These constraints shape it:

| Constraint | Consequence |
|---|---|
| One thread, a loop that must never block | Every module exposes `update()` and does a little work per call. No `delay()` beyond the loop's 10 ms |
| ~320 KB RAM, and Wi-Fi takes 50–80 KB when on | One shared screen buffer, no per-screen allocations |
| Deep sleep wipes RAM and runs `setup()` again | Anything that must survive sleep lives in flash (NVS) or in time from the clock |
| Flash wears out with writes | Save on events and every few minutes, never every loop |
| Buttons can't be pressed by a script | Every rule that matters is testable off the device or through the test hook |

## 7. 🧩 Module Map

A module is a pair of files, a header in `include/` and its code in `src/`, that owns one job. This section shows which module may call which, and what each one owns.

The rule: **each piece of state has exactly one owner, and only that module changes it.** The pet rules are plain C++ with no M5 include, so they compile and run on your Mac.

```mermaid
flowchart TB
    subgraph APP["🟩 main.cpp · the conductor"]
        MAIN["setup() · loop()<br/>owns: current screen"]
    end

    subgraph SCREENS["🟩 Screens · src/screens/"]
        SPET["pet_screen<br/>kitten + action bar"]
        SSTATS["stats_screen"]
        SSET["settings_screen"]
    end

    subgraph CORE["🟩 Pure logic · no M5 includes · unit-tested on the Mac"]
        PET["pet<br/>owns: PetState<br/>petTick() · petApply()"]
        EVO["evolution table<br/>(data, in pet)"]
    end

    subgraph SERVICES["🟦 Device services"]
        INPUT["input<br/>buttons → InputEvents"]
        CLOCK["clock<br/>owns: 'what time is it'"]
        STORE["storage<br/>owns: NVS reads/writes"]
        DISP["display<br/>owns: the one screen canvas"]
        SOUND["sound<br/>owns: the melody player"]
        POWER["power<br/>owns: idle timers, dim, deep sleep"]
        NET["net<br/>owns: Wi-Fi + web server"]
    end

    MAIN --> INPUT
    MAIN --> SCREENS
    MAIN --> POWER
    MAIN --> NET
    SCREENS --> PET
    SCREENS --> DISP
    SCREENS --> SOUND
    MAIN --> CLOCK
    MAIN --> STORE
    PET --> EVO
    NET -. "queues actions,<br/>reads a snapshot" .-> PET

    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class MAIN,SPET,SSTATS,SSET,PET,EVO code
    class INPUT,CLOCK,STORE,DISP,SOUND,POWER,NET svc
```

| Module | Files | Owns | Never does |
|---|---|---|---|
| `pet` | `include/pet.h` ✅, `src/pet.cpp` ✅ | `PetState`, the decay and action rules, evolution ✅ | Touch M5, the screen, flash, or time sources |
| `clock` | `src/clock.cpp` ✅ | Current Unix time, from the RTC or a fallback | Know about the pet |
| `storage` | `src/storage.cpp` ✅, `src/save_format.cpp` ✅ | Serializing `PetState` and `Settings` to NVS | Decide *when* to save (`main` decides) |
| `input` | `src/input.cpp` ✅ exists | One `InputEvents` per loop | Know which screen is showing |
| `display` | `src/display.cpp` ✅ exists | The single full-screen `M5Canvas` | Hold game state |
| `screens/*` | `src/screens/*.cpp` ✅ pet, stats, settings | Their own cursor and animation timers | Change the screen directly. They *return* the next screen |
| `sound` | `include/sound.h` ✅, `src/sound.cpp` ✅ | A non-blocking melody player | Block the loop |
| `power` | `src/power.cpp` ✅, `include/idle.h` ✅ | Idle timers, the backlight, entering deep sleep, the wake cause | Save the pet (`main` saves before it sleeps) |
| `net` | `src/net.cpp` ✅, `src/web_api.cpp` ✅ | Wi-Fi, the web server, the web action queue | Change `PetState` directly (`main` applies each queued action) |
| `anim` | `include/anim.h` ✅, `src/anim.cpp` ✅ (M9) | The scenes as data, and `sceneAt()` | Draw anything. `pet_screen` draws what `sceneAt()` returns |
| `messages` | `include/messages.h` ✅, `src/messages.cpp` ✅, `src/note_store.cpp` ✅ (13b), `src/voice_store.cpp` ✅ (15b) | Note and voice reassembly, the note slots and the voice slot in flash | Touch NVS or the pet |
| `update` | `include/update.h` ✅, `src/update.cpp` ✅, `src/update_ota.cpp` ✅ (12a, 12b) | Manifest checks, the download, the install, the health mark, `fwfloor` | Act on anything the signature doesn't cover |

The diagram above predates M9. The three rows after `net` are the modules added since: `anim` is called by `pet_screen`, `messages` gets its chunks from `net`, and `update` gets its commands from `net` through `main`.

## 8. 🐾 The Pet Model (the heart of the design)

The pet is one struct, `PetState`, and a few pure functions that change it. Time, buttons, and the web all go through them, so the rules live in one place and run on the Mac in tests.

```cpp
// include/pet.h — pure C++, no M5Unified
enum class Stage  : uint8_t { Egg, Baby, Child, Teen, Adult, Elder };
enum class Action : uint8_t { Feed, Snack, Play, Clean, Sleep, Wake, Medicine };

struct PetState {
  uint8_t  version;        // save-format version, for migrations
  Stage    stage;
  uint8_t  fullness;       // 0..100, all stats: 100 = good
  uint8_t  happiness;
  uint8_t  hygiene;
  uint8_t  energy;
  uint8_t  poops;          // 0..4
  bool     asleep;
  bool     sick;
  uint16_t careMistakes;   // drives which adult it becomes
  uint32_t ageMinutes;
  uint32_t lastTickEpoch;  // when petTick last ran (Unix seconds)
};

PetState petNew(uint32_t nowEpoch);
void     petTick(PetState&, uint32_t minutes);  // time passes
bool     petApply(PetState&, Action);           // a player acts; false = not allowed now
```

**Decision: one function moves time forward, whether you're playing or away.**

`petTick(s, n)` is defined as *n* repeats of a one-minute step. That one function is used:

- live, once per real minute, from `main`'s loop
- at boot, for the minutes since `lastTickEpoch` (after deep sleep, a power-off, or a flash)
- in the test build, by a "time warp" serial command
- in unit tests on the Mac

There is only one way for time to affect the pet, so the decay you test is the decay you ship. Even 3 days of catch-up is only 4,320 small steps, a few milliseconds of CPU.

**What the one-minute step does:**

```mermaid
flowchart LR
    T(["+1 minute"]) --> A{"asleep?"}
    A -- yes --> AS["energy +2<br/>fullness −0.5<br/>wake when energy = 100"]
    A -- no --> AW["fullness −1 / 4 min<br/>happiness −1 / 5 min<br/>energy −1 / 6 min<br/>poop every ~3 h"]
    AS --> C
    AW --> C{"any stat 0<br/>or poops ≥ 3?"}
    C -- "yes, for 15 min" --> M["careMistakes +1<br/>maybe sick"]
    C -- no --> G
    M --> G["age +1 → evolution check"]

    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef input fill:#a16207,stroke:#fde047,color:#fff
    class T input
    class AS,AW,M,G,A,C code
```

The rates above are a starting point to tune, not part of the design. To keep fractional rates like "−1 per 4 minutes" exact, the step keeps per-stat accumulators: integer math with no floating-point drift.

**Life cycle:**

```mermaid
stateDiagram-v2
    [*] --> Egg
    Egg --> Baby: 5 min
    Baby --> Child: 1 day
    Child --> Teen: 3 days
    Teen --> Adult: 6 days
    Adult --> Elder: 14 days
    note right of Adult
        which adult sprite depends
        on careMistakes (good / ok / bad)
    end note
    note right of Elder
        no stage ends in death: 12 h of neglect
        make the pet sick, and care cures it
    end note
```

Evolution is **a table, not `if` statements**: `{fromStage, minAgeMinutes, maxCareMistakes, toStage, spriteId}`. Adding a form means adding a row. Built in M7 as `GROWTH` in `pet.cpp`, with a `Form` where the design has `spriteId` (Notes from 7).

**Invariants.** These must always hold. Unit tests check them, and a formal verification skill can prove them later:

1. Every stat stays in 0..100 and `poops` stays in 0..4, whatever sequence of ticks and actions happens.
2. `petTick(s, a + b)` gives the same result as `petTick(s, a)` followed by `petTick(s, b)`. Catch-up equals live play.
3. No pet is beyond care. Whatever ticks and actions came before, one visit that meets its needs (wake, medicine, clean, play, feed, then bed if tired) leaves it well: not sick, and `petNeedsCare()` false. The pet never dies.
4. `petApply` never changes `ageMinutes` or `lastTickEpoch`.

## 9. 🖥️ Screens and Navigation

How the Stick moves between the pet, Stats, and Settings, and how the action bar works on the pet screen.

```cpp
// include/screen.h
enum class ScreenId : uint8_t { Pet, Stats, Settings };

struct Screen {
  void     (*enter)();
  ScreenId (*update)(const InputEvents&, uint32_t nowMs);  // returns the next screen
  void     (*exit)();
};
```

Milestone 3a shipped `Pet` and `Settings`. M4 added `Stats` and its screen.

**Decision: a screen *returns* where to go next. It never switches by itself.** `main` holds `ScreenId current` and a table of `Screen`s. When `update()` returns a different id, `main` calls `exit()` on the old screen and `enter()` on the new one. Every screen change then goes through one code path. That's where saving on exit (as Settings does today) and the change sound belong.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Pet
    Pet --> Stats: action bar → Stats, A
    Pet --> Settings: hold A (kept from today)
    Stats --> Pet: A / PWR
    Settings --> Pet: hold A / PWR on the menu (saves)

    state Pet {
        direction LR
        [*] --> Idle
        Idle --> Bar: B
        Bar --> Bar: B = next icon
        Bar --> Acting: A = do action
        Acting --> Idle: animation done
        Bar --> Idle: PWR or 5 s idle
    }
```

**The menu (milestone 3) is an action bar on the pet screen, not a separate screen.** Icons along the bottom: 🍙 Feed · 🎾 Play · 🧽 Clean · 💤 Sleep · 📊 Stats, plus ➕ Medicine while the pet is sick. You see the pet react right where you are.

| Pet screen | Button | Does |
|---|---|---|
| Bar hidden | **A** | Kitten hops (kept) |
| Bar hidden | **B** | Show the bar |
| Bar shown | **B** | Next icon |
| Bar shown | **A** | Do the selected action |
| Bar shown | **PWR** | Hide the bar |
| Any | **Hold A** | Settings (kept) |

Blinking moved from button B to an idle animation that runs every 3 to 7 s, at random. This controls change was chosen during the autonomous build run, following this section's proposal. The operator has not confirmed it yet. It is easy to change in `src/screens/pet_screen.cpp`.

**Settings is a menu of sections** (2026-12-30, from the operator's report that Settings was clumped and New pass easy to hit). `include/settings_menu.h` holds one table, `ENTRIES`. Each entry names the page that lists it, its kind, and its label. A Value entry steps in place (Bright, Volume, Language, Net). An Open entry opens a page (Network, Clock, About). A Confirm entry asks first (New pass, New egg).

- **The menu** lists Bright, Volume, Network, Clock, Pet, Controls, About and Language. The two everyday knobs stay one press away, and nothing live shows there. **Network** lists Net and New pass, with the running network's rows under them. **Clock** is the Set clock editor. **Pet** lists New egg. **Controls** shows four cards of what the buttons do (on the pet, on the care bar, in Settings, any time), and B moves to the next (`Controls: card <n>`). The cards are `CONTROL_CARDS` in `settings_menu.h`, written from `input.cpp` and each screen's handlers, and `test_settings_menu` checks that every line fits. It leaves out turning the Stick on, which a dark screen can't show. **About** shows battery, charging, firmware, uptime, chip and free RAM.
- **Buttons.** B moves down the page and wraps. A picks. Hold A or PWR goes back one level: from a page to the menu, on the entry that opened it (`Settings: menu`), and from the menu to the pet, which saves. A opening a page prints `Settings: page <name>`.
- **`[state]`** reports `page=` and `sel=`, the entry's name, or `none` on a page with no entries.
- **Words.** Every string a screen draws is a row of `include/strings.def` (below). A row has 123 px, label and value together with a 3 px gap, and `test_settings_menu` measures each entry against its widest value in both languages. The old list started labels at x = 18, so `Bright` ran into `100%` and `Volume` into `High` (by the font's width, not seen on the Stick).

**Language** (2026-12-30) is the menu's last entry, a Value: A switches English and 繁體中文 (Traditional Chinese, Taiwan usage) at once, with no question, since it's harmless and must be easy to switch back. Every screen redraws in the new language on its next draw. It sits on the menu, not under a page, so someone who can't read the language in use finds it by pressing B, and last, so the existing B counts to every other entry stay as they were. Its row shows the language in use named in its own script, `English` or `繁體中文`, and on the right, small and grey, the word for "language" in the other one: `語言` beside English, `Language` beside 繁體中文. Either reader finds the row in either language. A label of `Language 語言` beside the value was the first idea, but `Language` and `English` at text size 2 are 180 px, and the screen has 123. Serial prints `Settings: lang=en|zh`, `[state]` shows `lang=en|zh`, and Settings' exit saves it as the NVS key `lang`, one byte. No key (a Stick from before) or a value no language has reads as English (`savedLang()`, tested).

**How the strings work.** `include/strings.def` has one row per string: `S(Id, "English", "繁體中文")`. `include/i18n.h` makes the `Str` enum from it, and `tr(Str)` (settings.h) gives the string in the Settings' language. Screens hold `Str` ids, never text: the menu's labels and titles, the Controls cards, each screen's `text` block. Serial, `[state]` and the JSON the page and the broker get stay English, because recipes and the page read them, so their name lists (`VOLUME_NAMES`, `ACTION_NAMES`, the stage and form names, `NET_PROBLEM_NAMES`) stay, and each screen maps the enum to a `Str` through an array with a `static_assert` on its length. `net.h` gives the screen `NetStatus` and `NetProblem` for the same reason.

**The fonts.** English draws with Font0, as before. Chinese draws with efont's 12 and 16 px bitmaps from M5GFX, cut down by `tools/font_subset.py` to printable ASCII and the 201 characters the table uses: 16.7 KB, where the whole efontTW 12 px adds 387 KB. `display.h`'s `useFont(Text::Small|Large)` picks the font: Small is Font0 at size 1 (8 px tall) or the 12 px Chinese, Large is Font0 at size 2 or the 16 px Chinese, both 16 px tall, so Large rows keep their places. A Small row steps by `smallH() + 4`, 12 px in English and 16 in Chinese, and the stat bars, the Controls cards' second lines and the action bar's icons move down by the same 4 px. The action bar can't grow (scene props stop at its top), so its label moves 2 px up and its icons 2 px down into the 2 px it had spare. Digits that aren't words (the clock editor, the update percent) stay Font0. A Wi-Fi name or password with a character outside the subset draws as a box.

**Adding a string.** Add a row to `strings.def` and use `Str::<Id>` in the screen. Then run `python3 tools/font_subset.py` (after `pio run` once, which fetches M5GFX), which checks the row (ASCII English, the same printf conversions in both columns, every character in efont, every row used somewhere) and rewrites `src/font_zh.cpp`. `--widths` prints each Chinese string's width at 12 and 16 px. `test_i18n` fails when a table character is missing from the font or a Chinese string is wider than a Small line, and CI runs `--check`. Mark a translation that wants a native reader's eye with `// CHECK`.

**Decision: one yes/no question for a step that can't be undone.** It starts on No. B moves between No and Yes, A picks the one shown, and hold A or PWR answer No. Before, New pass took a hold of A as yes, the same hold that leaves Settings, so the habit of leaving made a new password and cut every phone off. A 3 s hold with a countdown was the other choice. It keeps a hold of A meaning yes on one screen and back on every other. Serial prints `Settings: newpass asks`, `Settings: newpass on yes`, then `Settings: newpass, yes` or `Settings: newpass, no`. `test_settings_menu` checks that a hold of A or PWR never says yes, Yes picked or not.

**New egg** asks "Replace your pet with a new egg? The pet you have now can't come back." Yes calls `petNewEgg()` in `main`, the same path as the test hook's `n`: the egg is held (§ 10), and `main`'s check for a changed pet saves it in that loop (`Saved: change`), which writes the save mirror too. Settings then returns to the pet screen, so the new egg shows at once. Serial prints `Settings: newegg, yes` and `Pet: new, held`.

**Decision: one shared screen canvas, owned by `display`.** Before 3a the pet screen kept a 128×240 canvas (~61 KB), and Settings allocated another full-screen canvas (~65 KB) each time it opened. With one shared canvas, peak RAM stays flat and the heap doesn't fragment. That matters once Wi-Fi needs its 50–80 KB. Measured in 3a: free heap with Settings open went from 167 KB to 229 KB.

## 10. ⏰ Time, Saving, and Catch-Up

The pet keeps living while the Stick sleeps or is off. At boot the Stick loads the save, asks the clock how long it was away, and runs the missed minutes through the same one-minute step as live play.

```mermaid
sequenceDiagram
    autonumber
    participant M as 🟩 main (setup)
    participant ST as 🟦 storage
    participant CL as 🟦 clock
    participant P as 🟩 pet

    M->>ST: loadPet()
    alt no save, or one it can't read (kept as petold first)
        ST-->>M: none
        M->>P: petNew(now), held
    else save found, or a petold it reads (written back as pet)
        ST-->>M: PetState
        M->>CL: nowEpoch()
        CL-->>M: now (from RTC)
        M->>P: petTick(state, (now − lastTickEpoch) / 60)
        Note over P: same 1-minute step as live play.<br/>A held egg runs petHold(): none of it
    end
    M->>ST: savePet(state)
```

**Clock.** `clockNow()` returns Unix seconds. If the RTC has a valid time, it uses the RTC. If not, it uses `millis()` added to the last saved time, which keeps play working but can't count time while the Stick is off. A "Set clock" item in Settings sets it. M8 did not add NTP: the Stick is its own access point and never reaches the internet (Notes from 8).

M10 added NTP for Online mode: once the Stick is on the home Wi-Fi, it sets the clock from the internet (§ 14). Set clock is still the way for Local and Off.

**Guards on catch-up.** If time appears to go backwards (RTC reset), skip catch-up and keep the state. If more than 7 days pass, cap it. *The cap is a game-design choice. Revisit it.* The cap bounds the boot's work. Catch-up runs the same neglect rules as live play, so a pet left alone a week comes back sick and starving, never dead (Notes from 7).

**Save format.** One NVS blob, `tama/pet`, written with `putBytes`: `{magic, version, PetState, crc16}`. Settings stay as their own keys (`bright`, `volume`), as today.

**A new egg waits in its box** (from the 2026-12-22 scan). Every new pet starts held: the first boot with no save, the test hook's `n`, and 14b's New egg. While held, boot and the loop run `petHold()` instead of `petCatchUp()`. It moves `lastTickEpoch` the same whole minutes and lives none of them, so a week in transit leaves an egg aged 0 that doesn't live that week later. The first A, B or PWR press releases it, the A that wakes the Stick from deep sleep and a press that only lights the screen included, and so does the first action from the phone, over the Stick's Wi-Fi or MQTT. A power-on with PWR is a reset, not a press, so the egg waits for the first press after it. The release saves the pet, with its last tick at now, and only then clears the key, so a reset between the two writes leaves it held. Held is the NVS key `held`, not a `PetState` field, so the save keeps version 2 and a rollback to 1.2.0 still reads it. The hook's `m` and `t` still tick a held egg, so recipes hatch it as before. Serial prints `Pet: new, held`, `Pet: loaded, held, caught up 0 min`, and `Pet: released by a press` (or `the wake`, `the phone`), and `[state]` gains `held=`.

**A save it can't read is kept** (from the 2026-12-22 scan). If `pet` holds bytes this firmware can't decode, such as a newer firmware's save after a rollback, a bad CRC, or an odd size, `loadPet()` copies them to `petold` before the boot's save writes a new egg over them, unless `petold` already holds one: `Pet: save unreadable (33 B, v3), kept as petold`. At each boot, a `petold` this firmware decodes comes back instead of `pet`, as after a later firmware that reads it installs. It is written as `pet`, `held` is cleared, and only then is `petold` removed, so a reset at any point restores it again, and the boot catches it up from its own last tick: `Pet: restored from petold`. `chooseSave()` in `save_format` makes the choice, and `test_save` checks it with real blobs. A `petold` over 264 B (8 saves' worth) can't be read, so it is lost like before. The test hook's `X` rewrites the pet's save as version 3 and `O` rewrites `petold` back to version 2, so a device run can go the whole way.

**A mirror outside NVS** (from the 2026-12-26 diagnostic, B1 and R3). Before `setup()`, the Arduino core's `initArduino()` erases all of NVS when `nvs_flash_init()` returns `NO_FREE_PAGES` or `NEW_VERSION_FOUND`. The second is what an older firmware sees after a rollback from one built on a newer ESP-IDF. That loses `pet`, `petold`, `held`, `fwfloor` and the logins before `loadPet()` runs, so `petold` can't help. So `storage` copies the pet's save, `held` and `fwfloor` to a mirror each time it writes one of them (`include/save_mirror.h`, pure, `test_mirror`).

- **Where.** The last two 4 KB sectors of the core dump partition, 0x3FE000 to 0x3FFFFF. The SPIFFS partition has no free sector: the notes take all 16 of theirs, and a voice may lie in any of its 16, so carving one out would shorten the longest voice and move a kept one. ESP-IDF writes a core dump from the partition's start and erases only the sectors it fills, so a dump reaches the mirror only past 56 KB. Ours hold the task stacks in use, not DRAM (`CONFIG_ESP_COREDUMP_CAPTURE_DRAM` is off), far under that (inferred, not measured). A dump that did reach it would cost the mirror until the next save, not the pet. Nothing in this repo reads core dumps.
- **Records.** 64 bytes each, little-endian: `magic` u32 ("MIRR"), `seq` u32, `floor` u32, `held` u8, `size` u8, the save's bytes (46 at most, so a later version's longer save fits), then a CRC-32 of the 60 bytes before it. Records go one after another into a sector, 64 to a sector. When it is full, the other sector is erased and the next record goes there, so the newest record is never in the sector being erased. A record cut off by a power loss fails its CRC, and the newest whole one counts. A write happens only when the three values differ from the newest record.
- **Wear.** One erase per 64 records, the two sectors in turn, so each sector is erased once per 128 records. A save every 5 minutes, day and night, is 105,120 records a year, about 820 erases of each sector (`test_mirror` runs that year). A sector lasts about 100,000, so over 100 years. Even a save every minute would last 24 years.
- **Restore.** At boot, before the pet loads, when NVS has neither `pet` nor `petold` and the mirror has a record, `fwfloor` (if higher), `held` and the save go back into NVS, the save last, so a reset partway restores it all again. Then `loadPet()` reads them as usual: `Pet: restored from the mirror, seq 412, 33 B, held, floor 10300`. A save this firmware can't read goes back too, and `chooseSave()` keeps it as `petold`. With `pet` there, nothing comes back, so a copy of NVS written back by USB (as `regress.py` does) keeps its own pet and floor, and the mirror follows it at that boot's save. Every boot logs `Mirror: seq <n>` or `Mirror: empty`.
- **New egg.** The egg is saved, so it is the newest record: a wipe after New egg brings back the held egg, never the pet before it. The mirror holds what NVS holds, including for the moment between `held` and the egg's save.
- **What it doesn't keep.** The Wi-Fi and broker logins, `fwfail` and `fwtry`: after a wipe the Stick needs its setup again, by the page or USB. To start from nothing, erase NVS and the mirror (`esptool erase-region 0x9000 0x5000` and `erase-region 0x3FE000 0x2000`), or use New egg.
- **Release rule.** Keep `espressif32` at one version for every release sent over the air, so a rollback never meets a newer NVS format. `tools/security-check.py` fails when `platformio.ini`'s platform differs from its `OTA_PLATFORM` (9.0.0). Change both only for a release flashed by USB.

**A save past its range loads in range** (B14). `decodeSave()` clamps the four stats to `STAT_MAX` and `poops` to `MAX_POOPS`, so a save with a valid CRC that a firmware bug wrote can't draw bars wider than full or poops over the bubble.

- **Why a blob:** the whole pet is written in one call, so a half-saved pet can't happen, and `version` gives an obvious place to migrate old saves.
- **Why not one key per stat:** many separate writes, and a crash between two of them leaves the stats out of sync.

**When to save.** `main` saves when:

- the pet's state changes after an action
- every 5 minutes of play
- the screen changes
- the pet hatches or grows (M7)
- just before deep sleep

That's a few hundred writes a day, well within what NVS handles. NVS spreads writes across the flash to limit wear.

## 11. 🔋 Power (milestone 6) ✅

The battery is 120 mAh, so the Stick dims, turns the screen off, and deep sleeps when nobody uses it. This section shows the steps and the rules for waking.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Awake
    Awake --> Dim: 30 s no input
    Dim --> Awake: any button
    Dim --> ScreenOff: 60 s
    ScreenOff --> Awake: any button
    ScreenOff --> DeepSleep: 5 min, not on USB,<br/>no phone on its Wi-Fi
    DeepSleep --> Boot: button A (GPIO 37)<br/>or timer (hourly)
    Boot --> Awake: setup() → load → catch-up
    Boot --> DeepSleep: timer wake,<br/>pet needs nothing
```

**Decision: deep sleep needs no separate wake path.** Waking runs `setup()` again, which already loads the save and catches up (§ 10). Sleep is "save, then sleep". The hourly timer wake lets the pet beep when it needs care, then sleep again without turning the screen on. `power` decides *when* to sleep, and `main` does the saving, so `power` never touches pet state.

**Decision: the press that wakes the screen does nothing else**, as on a phone. A dim or dark screen lights the moment a button goes down, and that press's click, hold, or B event is dropped. The button that wakes the Stick from deep sleep is dropped the same way if it is still down when the boot ends.

**Decision: no deep sleep on USB power.** The screen still dims and turns off, but the Stick stays awake. On USB, sleep saves no battery and costs the user: only A wakes a sleeping Stick, after a reboot of about half a second, while any button wakes a dark screen at once. It also keeps `pio device monitor` talking. The design said "not charging". The code asks the AXP192 whether USB is present instead, because a full battery stops charging while the Stick is still plugged in. The cost: while plugged in with the screen off, nothing beeps for care, because only the sleep's timer wake checks.

## 12. 🔊 Sound (milestone 7) ✅ and 📡 Wi-Fi (milestone 8) ✅

How the buzzer plays jingles without stopping the loop, and how the Stick serves its own web page to a phone in Local mode.

**Sound.** `soundPlay(const Note* melody)` starts a melody. `soundUpdate()` runs each loop and starts the next note when the current one ends. A melody is a `const` array of `{freqHz, ms}` stored in flash. Every effect goes through `sound`, so the volume setting is applied in one place. Built in M7 (Notes from 7): one voice, and a new melody or tone replaces the one playing.

**Wi-Fi companion app.** Off by default. Turned on from Settings because it drains the battery. Built in M8 (Notes from 8): the page is built into the firmware instead of LittleFS.

```mermaid
flowchart LR
    PHONE["📱 Phone / laptop browser"] -- "Wi-Fi (Stick as access point<br/>'Tamagotchi-XXXX')" --> WS
    subgraph STICK["🟧 Stick"]
        WS["net: one connection<br/>read without waiting, each loop"]
        Q["action queue"]
        PET["pet"]
        FS["firmware.bin:<br/>index.html, app.js"]
        WS -- "GET /" --> FS
        WS -- "GET /api/pet → JSON snapshot" --> PET
        WS -- "POST /api/action" --> Q
        Q -- "main applies, next loop" --> PET
    end

    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    class PET,Q code
    class WS,FS svc
    class PHONE out
```

**Decision: use the built-in synchronous `WebServer`, called from the loop, not an async server.** Requests are handled on the same thread as everything else, so `PetState` has one writer and needs no locks. Web actions go through the same `petApply` as button presses. 11b keeps the loop and the one thread but drops `WebServer`, whose reads wait for each line and body chunk: `net` reads one connection without waiting, and the checks live in `web_api` (Notes from 11b).

The rest of this section explains Local mode, as M8 built it. Online mode, from M10, joins the home Wi-Fi and reaches the internet (§ 14). 11c made the Local network WPA2/WPA3 (§ 15).

**No internet, no ISP, no online server.** The Stick doesn't join a Wi-Fi network, and the page isn't hosted online. The Stick *is* the network, and it serves the page itself. A home router does two jobs. It runs a local network: it broadcasts a Wi-Fi name, checks the password, and hands each device an address. It also connects that network to an ISP, which is what reaches the internet.

```mermaid
flowchart LR
    PHONE["📱 Phone"] -. "Wi-Fi" .- ROUTER["Home router"] -- "cable" --> ISP["ISP"] --> NET["🌐 Internet"]

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class PHONE out
    class ROUTER,ISP,NET svc
```

The first job needs no ISP, because a Wi-Fi network is just devices talking to each other by radio. The ESP32's radio can run as an access point (SoftAP), which does only that first job. It broadcasts `Tamagotchi-XXXX`, checks the WPA2 password, and gives the phone an address, while the Stick takes 192.168.4.1. There is no cable behind it. So the network has two members, the phone and the Stick, and no internet. That is why a phone warns "no internet" when it joins. Some phones keep using cellular data for everything else.

```mermaid
flowchart LR
    PHONE["📱 Phone<br/>192.168.4.2"] -. "Wi-Fi 'Tamagotchi-XXXX'<br/>WPA2" .- STICK["🟧 Stick (access point)<br/>192.168.4.1"]

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class PHONE out
    class STICK svc
```

A web page is files, and a web server is any program that hands them out when a browser asks. The build packs `data/index.html` and `data/app.js` into `firmware.bin` (`board_build.embed_files`), so flashing the Stick puts the page on it. With Wi-Fi on, `net` runs a small web server in the loop, as in the first diagram.

1. The phone opens `http://192.168.4.1`.
2. The Stick answers with `index.html` and `app.js` from flash.
3. `app.js` asks `GET /api/pet` every 3 seconds and sends button taps as `POST /api/action`.

Every request crosses a few feet of air and never leaves the room.

**Decision: the Stick runs its own network. It doesn't join one, and it doesn't report to an online server.**

| Option | What it needs | Why not |
|---|---|---|
| ✅ Stick as its own access point, page on the Stick | Nothing but the Stick and a phone | Chosen. It works anywhere, even with no Wi-Fi around, and it stores no one else's password |
| Join the home Wi-Fi, page on the Stick | The home network's password kept on the Stick (NVS) | Only works at home. The password would sit unencrypted in flash. Captive-portal networks (campus, café) need a person to click through a login page, and the Stick has no browser |
| Join Wi-Fi, page online (a cloud server the Stick reports to) | The password above, a hosted server, and an account or a key for the Stick | Lets you check the pet from anywhere. Planned for M10 (§ 14) as a second mode beside this one, with a free broker in place of a server to run |

Either of the other two can be added later. The pet only sees the action queue, so changing how requests arrive doesn't change `pet` or `main`.

M10 built the third option as Online mode, beside this one, with a free broker in place of a server (§ 14).

## 13. 🎬 Action Animations (milestone 9)

Before milestone 9, an action played a jingle and a 200 ms hop. Milestone 9 gave each action a short scene with props. A fish drops in for Feed, and a ball is thrown for Play. The stats still change the moment the action starts, so the scene is only a picture.

**Status.** Built in 9b and 9c, and checked from screenshots. The operator has not yet watched the motion on the Stick or heard the jingles with it (Notes from 9c). This section was written as the plan. Where the code differs, Part C's notes for 9b and 9c say how.

The storyboards below are drawn from the real kitten sprite at the planned timings, by a throwaway script. The props are first drafts. The real art is reviewed in 9b and 9c.

![Feed storyboard: six frames](assets/storyboard-feed.png)

Feed at 0, 300, 550, 750, 950, and 1300 ms. The fish falls with gravity, and the kitten opens its mouth and chews twice. Then the bones drop beside it, and a heart rises.

![Play storyboard: six frames](assets/storyboard-play.png)

Play at 0, 250, 500, 700, 1000, and 1300 ms. The ball flies in an arc from the lower right. The kitten jumps and catches it over its head, then bats it away to bounce off the left edge.

| Action | Props | The kitten | Length |
|---|---|---|---|
| Feed | A fish falls into the mouth, then bones and a heart | Mouth opens, two chews, happy eyes | 1.5 s |
| Snack (web only) | A cookie falls | One chew, happy eyes | 1.0 s |
| Play | A ball thrown in an arc, a sparkle, a heart | Jumps to catch it, bats it away | 1.5 s |
| Clean | Bubbles rise, a sponge wipes left to right, the poops slide off the screen | Eyes shut | 1.5 s |
| Sleep | The screen darkens in three steps, a moon slides in, Zz rises | Eyes close | 1.2 s |
| Wake | The screen brightens, a sun rises | Stretches: squashes down, then springs up | 1.2 s |
| Medicine | A pill drops in, green plus signs | A sour face, then happy eyes | 1.2 s |
| Refused (any action) | A red X | Shakes its head | 0.6 s |

**Data shape.** A scene is data, as `ACTION_JINGLES` is. One pure function samples it.

```cpp
// include/anim.h: plain C++ with no M5 include, so it runs in pio test -e native
enum class Prop : uint8_t { Fish, FishBitten, Bones, Cookie, Ball, Bubble, Sponge, Pill, Moon, Sun, Heart, Sparkle, Cross };
enum class Face : uint8_t { Normal, MouthOpen, Happy, Sour, Shut };
enum class Ease : uint8_t { Linear, Fall, Settle };      // Fall speeds up like gravity. Settle slows to a stop
enum class Anchor : uint8_t { Screen, Mouth, Head, Floor };  // where a track's (0, 0) is for this form

struct Key   { uint16_t atMs; int16_t x, y; Ease ease; };  // the prop is at (x, y) at atMs
struct Track { Prop prop; Anchor anchor; uint16_t fromMs, toMs; const Key* keys; uint8_t nKeys; };
struct Beat  { uint16_t atMs; Face face; int8_t dx, dy; uint8_t dim; };  // the kitten from atMs on
struct Scene { const char* name; uint16_t ms; const Track* tracks; uint8_t nTracks;
               const Beat* beats; uint8_t nBeats; };

struct Anchors { int16_t mouthX, mouthY, headY, floorY; };  // screen points for the pet's form
struct PropAt  { Prop prop; int16_t x, y; };
struct Pose   { Face face; int8_t dx, dy; uint8_t dim; uint8_t nProps; PropAt props[4]; };

Pose sceneAt(const Scene& s, uint32_t tMs, const Anchors& at);  // what to draw tMs into the scene
extern const Scene SCENES[];  // in Action order, then REFUSED
```

**Decision: scenes are a table, and `sceneAt()` is pure.** A new scene adds rows, not branches in `pet_screen.cpp`. A native test checks the timing that a storyboard promises, such as "the fish reaches the mouth at 550 ms", with no screen.

**Decision: props are placed relative to the pet, not the screen.** A Baby is drawn ×2, a Child ×3, and a Teen and up ×4, so the mouth sits at a different point for each form. `pet_screen` works out the `Anchors` (mouth, top of the head, feet line) from the form's `Look`, and each track picks one. An Egg refuses every action, so it needs no anchors.

**Decision: the stats change first, and the scene follows.** `petAct()` still calls `petApply()` at once, so the save, `[state]`, and `GET /api/pet` don't wait for the scene. A refused action keeps its low buzz and plays the Refused scene.

**Decision: one scene at a time.** While a scene plays, short presses of A, B, and PWR are dropped, and `main` leaves web actions in the 4-slot queue until the scene ends. Hold A still opens Settings, which ends the scene. No scene lasts longer than 1.5 s, so a dropped press costs little.

**Decision: the kitten's faces are pixel overrides, not new frames.** Each `Face` lists the few pixels it changes, as the blink already does for the eyes. The props are sprites of 13×7 pixels or smaller, with one shared `PROP_PALETTE`, drawn ×3. Estimated flash cost: under 10 KB.

**Decision: a scene redraws every loop.** Today the pet screen redraws about twice a second. A canvas push takes about 34 ms (M7's `loop_ms`), so a scene can reach about 29 frames a second (inferred). The bob pauses during a scene, and the jingle plays alongside it, as it does now.

**New test hook.** `s` prints the canvas as run-length-encoded lines between `[shot begin]` and `[shot end]`. `tools/shot.py` turns them into a 135×240 PNG. The shot's header names the scene and its time, so a check can compare the picture with `sceneAt()`. `[state]` gains `scene=<name|none>` and `fps=`, the redraws in the last second.

## 14. 🌍 Online Play (milestone 10)

Milestone 10 lets you open the pet's page from anywhere, not only on the Stick's own network. It uses two free services and no server code.

```mermaid
flowchart LR
    PHONE["📱 Phone browser"] -- "HTTPS: the page" --> PAGES["GitHub Pages<br/>index.html · app.js · mqtt.min.js"]
    PHONE -- "MQTT over secure WebSocket<br/>(wss, port 8084, path /mqtt)" --> BROKER["EMQX Cloud<br/>Serverless (free)"]
    STICK["🟧 Stick on home Wi-Fi<br/>(station mode)"] -- "MQTT over TLS<br/>(port 8883)" --> BROKER

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    class PHONE out
    class PAGES,BROKER svc
    class STICK brain
```

MQTT is the usual messaging protocol for small devices. Each side connects out to a broker and publishes or subscribes to named topics. Neither side accepts an incoming connection, so the Stick never opens a port to the internet.

| Topic | Who publishes | What |
|---|---|---|
| `tama/<id>/state` | The Stick, on every change and every 60 s while connected | The same JSON as `GET /api/pet`, plus `at` (the Stick's clock), the firmware fields `fw`, `fwnew` and `fwfail` (12b), and `notes` and `read` (13b). **Retained**, so the broker keeps the last one and a page that opens later sees it at once |
| `tama/<id>/action` | The page | `{"action":"feed"}`, the same body as `POST /api/action`. QoS 1, and the Stick keeps a persistent session, so the broker holds actions sent while the Stick sleeps and delivers them when it connects |
| `tama/<id>/msg` | The page | A note's chunks, QoS 1, not retained (13b, § 17) |
| `tama/<id>/online` | The Stick | `1` when it connects. Its Last Will is `0`, which the broker publishes if the Stick drops off. Retained, so the page can show "online" or "last seen 23 min ago" |

`<id>` is 8 random characters that the Stick picks once and keeps in NVS.

**One tap, end to end.** This is the trip of a Feed tapped on the page. The broker holds the action when the Stick is asleep, so nothing is lost while it sleeps.

```mermaid
sequenceDiagram
    autonumber
    actor You
    participant P as 📱 Page from GitHub Pages
    participant B as EMQX broker
    participant S as 🟧 Stick on home Wi-Fi

    S->>B: Connect over TLS as stick, publish online 1 and the state, both retained
    You->>P: Open the page
    P->>B: Connect over secure WebSocket as phone
    B-->>P: The retained state and online flag
    You->>P: Tap Feed
    P->>B: Publish the action feed, QoS 1
    alt The Stick is awake
        B-->>S: The action, within seconds
    else The Stick sleeps on battery
        Note over B: Holds the action in the Stick's persistent session
        S->>B: The hourly timer wake connects
        B-->>S: The queued action
    end
    S->>S: The same parser and petApply as a button, then the scene and jingle
    S->>B: Publish the new state, retained
    B-->>P: The new state
    P-->>You: The stats update, and the status line says how old they are
```

**What it costs: $0.**

| Piece | Service | Free tier (check at sign-up, tiers change) | Why this one |
|---|---|---|---|
| The page | GitHub Pages | Free for public repos, with HTTPS | It lives in this repo. `.github/workflows/pages.yml` publishes `data/index.html`, `data/app.js`, and `web/mqtt.min.js` on each push to `main` that touches them, and from 12c the newest release's firmware under `fw/` |
| Messages | EMQX Cloud Serverless | A monthly allowance of session minutes and traffic, far above one Stick and one phone, no credit card | Retained messages hold the last state, and persistent sessions hold queued actions, so no database is needed. The browser speaks MQTT over WebSocket, so no server code is needed. It replaced HiveMQ Cloud Serverless, which was retired before 10b |

**Decision: a broker and a static page. No backend, database, or user accounts.** An earlier proposal used Vercel functions and Supabase. With one owner, those add two accounts and server code. They would store nothing that retained messages and sessions don't already hold. If the pet ever gets more than one owner, accounts can be added in front of the broker without touching the firmware.

| Option | Why not |
|---|---|
| Forward a router port to the Stick's web server | It puts a server with no TLS and no login on the open internet, where bots scan all day |
| A tunnel (Cloudflare Tunnel, ngrok) to the Stick's page | It needs a computer running at home to host the tunnel. The Stick can't run one |
| Vercel and Supabase | The extra parts described above |

**Wi-Fi modes.** The Net entry on Settings' Network page cycles **Off → Local → Online**. As built in 10a, the item reads Net, because "Wi-Fi" runs into "Online" at text size 2.

- **Local** is M8 as it is: the Stick's own WPA2 network and its page at `192.168.4.1`.
- **Online** joins your home Wi-Fi as a normal device (station mode) and connects to the broker. Only one mode runs at a time.

An enum `WifiMode {Off, Local, Online}` replaces `bool wifi` in `Settings`. The NVS key `wifi` becomes `wifimode`, and a saved `wifi=1` reads as Local. The first load writes `wifimode` and removes `wifi`, so M8 firmware put back on the Stick reads Wi-Fi as off.

In 10a, Online joins and sets the clock, with no broker yet. A join that fails waits 15 s, then 30 s, doubling up to 10 min, and Settings shows why: not found, bad password, or no answer. Joining never holds the loop: `esp_wifi_connect()` returns at once, and `netUpdate()` checks for an address each pass.

**Setup, with no secrets in the repo.** You create the EMQX Serverless deployment and two credentials in its web console: `stick` and `phone`. Then you switch the Stick to Local, join its network, and open its page. A new setup form takes your home Wi-Fi name and password, the broker's host name, the `stick` credential, and a time zone. `POST /api/setup` saves them in NVS. Only someone who can read the Stick's screen knows the password of its network, so only they can reach the form. As built, the form posts a URL-encoded form body (`ssid`, `pass`, `host`, `user`, `key`, `tz`), which the browser encodes with `URLSearchParams`. Six text fields need no JSON parser, only percent decoding. The online page asks for the broker host, the `phone` credential, and the Stick's id once and keeps them in the browser's `localStorage`. As built, the id can stay empty: the page then subscribes to `tama/+/online` for 2 s and takes the one Stick whose retained online flag it finds. With more than one, it lists them. Nothing secret is in the repo or on GitHub Pages.

**Security.**

- **TLS everywhere.** The Stick checks the broker's certificate against DigiCert Global Root G2, a public root built into the firmware (`include/broker_ca.h`). The chain is `*.aka.eu-central-1.emqxsl.com`, then DigiCert Encryption Everywhere DV TLS CA - G2, then that root. ISRG Root X1 (Let's Encrypt) is built in too, so a move to that CA doesn't cut the Stick off until a USB flash (§ 19, risk 16). It never turns verification off. The certificate's dates are not checked, because this framework builds mbedTLS without `CONFIG_MBEDTLS_HAVE_TIME_DATE`, so the Stick needs no clock before it connects.
- **Serial never shows the broker.** Neither build prints the broker's host, user, or password. The host's first label is the deployment's id.
- **The cluster is yours alone.** A client without one of your two credentials can't connect. You can revoke either credential in the console at any time.
- **One parser.** An action from the broker goes through the same parser as `POST /api/action`: exactly `{"action":"<key>"}`, 64 bytes at most. Anything else is dropped and logged.
- **No retained actions, and a PUBACK only for what was taken.** The broker would hand a retained message on `action` or `msg` to the Stick at every subscribe, so one retained `{"action":"snack"}` would feed the pet every hour. The Stick drops and acks any retained message there; the page never sets retain on them. Otherwise it acks a QoS 1 message once it is handled, and an action refused because the 4-slot queue is full (503) gets no PUBACK, so the broker sends it again (in the same session after its retry interval, or at the next connect). A malformed or unknown one is acked and dropped, since it would fail again. So is a chunk that fails to write to flash, since that drops the whole note in progress and the chunk alone can't finish it, and one too long for the 1,100-byte buffer. A failed subscribe at connect drops the link and retries, and a state publish that fails is tried again next loop.
- **The setup form is bounded too.** `POST /api/setup` keeps 935 bytes at most (every field at its longest, each byte as `%XX`; 256 until 11b's review) and checks each field's length after decoding: the Wi-Fi name 32 bytes, its password empty or 8 to 63. Neither password is ever printed on serial, in either build.
- **Known risk: the secrets in NVS are not encrypted.** Anyone holding the Stick and a USB cable can read the home Wi-Fi password and the `stick` credential with one `esptool` command. A guest network limits the damage, and the broker credential can be revoked. ESP32 flash encryption would fix it, but it burns eFuses and can't be undone, so it is not part of this plan.
- **Known risk: the phone's login sits in `localStorage` in plain text.** Every GitHub Pages site of the account shares the origin `https://joseph5105.github.io`, so a page in another of its repos could read it. The account's owner writes all of those pages. A phone left unlocked shows the password to whoever holds it. "Forget this login" on the page clears it, and the console can revoke the `phone` credential.
- **Known limit: no captive portals.** Campus and café networks that need a login page won't work, because the Stick has no browser.

**Power.** Online uses the radio, so it follows the battery rules from § 11.

- While the Stick is awake, it stays connected and publishes the state on every change.
- On battery, deep sleep works as before. Each hourly timer wake also checks in. It joins Wi-Fi, connects, publishes the state, applies any queued actions, and sleeps again.
- The estimate is 4 to 6 s at about 120 mA per check-in, so about 0.2 mAh, or 5 mAh a day (inferred). 10b measures it.
- So on battery, the page can be up to an hour old, and an action you send applies within the hour. On USB it is live. The page says which.

**Decision: the MQTT client runs in the loop, like the web server.** `PubSubClient` is synchronous, so `netUpdate()` calls its `loop()` each pass, and `PetState` keeps one writer. The cost: a TLS connect blocks the loop for an estimated 1 to 2 s. Connects happen at boot, at the dark timer wake, or after a reconnect delay that backs off from 15 s to 10 min, and never during a scene. If 10b measures a stall that people notice, the connect moves to its own task. As built, the TCP connect, the TLS handshake, and the wait for CONNACK are each capped at 3 s, so a broker that doesn't answer can't hold the loop longer than that per step. The live stall is not measured yet (Notes from 10b).

Later runs measured it. In 13b, `loop_ms` reached 1.2 to 1.9 s only during the MQTT connect (Notes from 13b). In 12b's 10-minute soak, the longest loop gap was 2,117 ms, with an update check in it (Notes from 12b, Second safety fixes).

**The clock gets fixed too.** Online can reach the internet's time servers, so it sets the RTC with `configTzTime()` and the time zone from setup. Set clock stays for Local and Off. This closes the NTP gap from the M5 and M8 notes. As built, `configTzTime()` sets the zone and starts SNTP once the Stick has an address. At each sync (the first, then every 3 hours, ESP-IDF's `CONFIG_LWIP_SNTP_UPDATE_DELAY`), `main` writes the local time through `setClock()`, the path Set clock uses, and the pet's last tick moves by the same step, so a clock fix neither ages the pet nor sends it back in time. Not yet seen live: it needs the operator's home Wi-Fi.

**The page has one UI and two transports.** `data/app.js` checks where it was loaded from. From `192.168.4.1` it uses HTTP, as today. From GitHub Pages it loads `mqtt.min.js` and talks to the broker. The firmware never holds `mqtt.min.js`, only the few lines that choose the transport. As built, `location.hostname === "192.168.4.1"` picks HTTP, and any other host picks MQTT. Both share `show()` and the buttons, and each returns its own `act(key)`. The MQTT side keeps what it knows in one `link` object (the phase, the online flag, the last state's `at`, and the last action's note), and the status line is drawn from it once a second: "Online. Updated 2 min ago." or "Offline, last seen 23 min ago." The state's age is the phone's local clock minus `at`, since the Stick counts local time as Unix seconds, so it assumes the phone is in the Stick's time zone. After a tap, on either transport, the buttons stay off until the next state has arrived and 1.5 s, the longest scene, have passed, or 4 s if no state comes. So taps can't fill the Stick's queue of 4 faster than its scenes drain it. `web/mqtt.min.js` is MQTT.js 5.18.0 from npm (`dist/mqtt.min.js`, MIT), and the workflow checks its sha256, `f5a911dd…72a71b`, before it publishes.

**Measured before the plan.** A throwaway build linked `WiFiClientSecure`, `PubSubClient` 2.8, station Wi-Fi, and `configTzTime()` into the M8 firmware. Flash grew 129,864 B (1,221,747 to 1,351,611 B, 62.1 % to 68.7 % of the app slot), and static RAM grew 868 B. Still unmeasured: the heap that a live TLS connection takes, which needs a real network (§ 19).

## 15. 🛡️ Security Hardening (milestone 11)

Milestone 11 fixes what the security scan of `main` (d4c15ba, 2026-12-17) found. It comes first, before the update system and the messages, because both of them add new ways in. The scan found nothing critical and no dependency with a known flaw that an attacker can reach in this build. These are the gaps, worst first.

| # | Gap | Who can use it | The fix | Milestone |
|---|---|---|---|---|
| 1 | `PubSubClient` 2.8 trusts the topic length in a PUBLISH and copies that many bytes into its 512-byte buffer (`PubSubClient.cpp:397`). The library has had no release since 2020 | A broker that is not the user's. TLS pins the real one, so the way in is #2 | Vendor the library into `lib/PubSubClient/` with a length check, and drop it from `lib_deps` | 11a ✅ |
| 2 | `POST /api/setup` needs nothing beyond the access point's password, and that password never changes | Anyone who has seen the Settings screen | The Stick asks "Save Wi-Fi setup? A yes, B no" and saves only on A. Settings gains **New Wi-Fi password** | 11b ✅ |
| 3 | The web server checks no `Host`, `Origin`, or `Content-Type` | A web page open in a phone joined to the Stick's network can send a blind POST. DNS rebinding can read `GET /api/pet` | Refuse a `Host` other than `192.168.4.1`. Refuse a POST whose `Origin` is present and is not `http://192.168.4.1`. `/api/action` needs `Content-Type: application/json`, and `/api/setup` needs `X-Tama: 1`. Either one makes a browser ask the Stick first, and the Stick never says yes | 11b ✅ |
| 4 | The body loop has no overall deadline, and a negative `Content-Length` reads as huge | Anyone on the Stick's network can freeze the loop | Close the socket once a body passes its limit, and give a whole request 2 s | 11b ✅ |
| 5 | The access point is WPA2-PSK without protected management frames | Anyone in range can knock the phone off. Anyone who knows the password and captures the phone's join can decrypt the setup POST, which carries the home Wi-Fi and broker passwords | WPA2/WPA3 transition mode with PMF capable. WPA3 gives every client its own keys | 11c ✅ |
| 6 | The page sets no Content Security Policy and can be framed. The login fields auto-capitalize, which turned `stick` into `Stick` on a phone (2026-12-17) | Another site can frame the page. A phone keyboard breaks logins | A CSP `<meta>`, `referrer` no-referrer, a frame-buster, and `autocapitalize="off" spellcheck="false"` on every login field (that last part landed in 11b) | 11c ✅ |
| 7 | The broker has no topic rules. `phone` can publish a fake `state`, and `stick` can send actions | Anyone holding a leaked login | EMQX authorization rules (the user sets them in the console, steps below). `online_check.py` checks them | 11c ✅, rules set and checked 2026-12-20 |
| 8 | The workflows pin actions by tag, not commit | A moved tag could deploy a defaced page | Pin each action to a commit SHA, and let Dependabot bump them | 11c ✅ |

**Accepted, not fixed.** The NVS keeps the home Wi-Fi password and the `stick` login in plain text, and the build has no flash encryption or secure boot. Anyone holding the Stick and a USB cable can read them with `esptool`. Flash encryption and secure boot burn eFuses for good, need a custom ESP-IDF build because the Arduino libraries come precompiled, and rev v1.1 silicon can still be glitched around them (CVE-2019-15894, CVE-2019-17391). The cheaper defense: put the Stick on a guest Wi-Fi network, and change the `stick` password if the Stick is lost. Also accepted: plain NTP and DNS (TLS rejects a spoofed broker, and a spoofed clock can't age the pet), and certificate dates going unchecked (`CONFIG_MBEDTLS_HAVE_TIME_DATE` is off in the framework).

<a id="broker-rules"></a>

**The broker rules (the operator sets these in the EMQX console, Access Control → Authorization).**

| User | Allow publish | Allow subscribe | Everything else |
|---|---|---|---|
| `stick` | `tama/+/state`, `tama/+/online` | `tama/+/action`, `tama/+/msg` (M13) | Deny |
| `phone` | `tama/+/action`, `tama/+/msg` (M13) | `tama/+/state`, `tama/+/online` | Deny |
| `her` (M14) | Same as `phone` | Same as `phone` | Deny |

**The same rules as a flow.** In the first two diagrams, each solid arrow is an Allow row of the table. Every topic is `tama/+/…`, where `+` stands for any one Stick id. [The paragraph after the diagrams](#why-plus) says why the rules use `+` and not the id.

The page's actions and notes go from `phone` (and `her`) to the Stick:

```mermaid
flowchart LR
    subgraph PAGE["📱 The page"]
        PHONE["phone"]
        HER["her (M14)"]
    end
    ACT["tama/+/action"]
    MSG["tama/+/msg (M13)"]
    STICK["🟧 stick"]
    PAGE -- publish --> ACT
    PAGE -- publish --> MSG
    ACT -- subscribe --> STICK
    MSG -- subscribe --> STICK

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    class PHONE,HER out
    class ACT,MSG svc
    class STICK brain
```

The Stick's state and online flag go the other way:

```mermaid
flowchart LR
    STICK["🟧 stick"]
    STATE["tama/+/state"]
    ONLINE["tama/+/online"]
    subgraph PAGE["📱 The page"]
        PHONE["phone"]
        HER["her (M14)"]
    end
    STICK -- publish --> STATE
    STICK -- publish --> ONLINE
    STATE -- subscribe --> PAGE
    ONLINE -- subscribe --> PAGE

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    class PHONE,HER out
    class STATE,ONLINE svc
    class STICK brain
```

`her` gets the same four rows as `phone`, so both diagrams draw them as one box. The All Users rule, `#` Deny, refuses everything that no user row allows, because the console checks a user's own rows first. So `stick` can't send an action, and `phone` can't publish a fake state:

```mermaid
flowchart LR
    STICK["🟧 stick"] -- "publish tama/+/action" --x DENY
    PHONE["📱 phone or her"] -- "publish tama/+/state" --x DENY
    DENY["🛑 All Users: # Deny<br/>no user row allows it,<br/>so the broker refuses"]

    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    classDef power fill:#991b1b,stroke:#f87171,color:#fff
    class PHONE out
    class STICK brain
    class DENY power
    linkStyle 0,1 stroke:#f87171,stroke-width:2px
```

<a id="why-plus"></a>

The rules use `+`, not the Stick's id, for three reasons. The page finds the Stick by subscribing to `tama/+/online`, so `phone` and `her` need the wildcard. `online_check.py` and `page_check.py` run on throwaway ids, which rules naming the real id would refuse. And one broker serves one Stick, so `+` lets no login reach anything more.

<a id="setting-the-broker-rules"></a>

**Setting them, step by step.** EMQX Serverless can't switch to deny-by-default with one click, so the last step adds a rule that denies everything the others don't allow. The console checks a user's own rules before the All Users rules.

1. Sign in to the EMQX Cloud console and open the Serverless deployment.
2. In the left menu, open **Access Control → Authorization**.
3. Open the **Username** tab. For each of the 8 rows below, click **+ Add**, type the Username and Topic, pick the Action, set Permission to **Allow**, and click **Confirm**.

   | Username | Topic | Action |
   |---|---|---|
   | `stick` | `tama/+/state` | Publish |
   | `stick` | `tama/+/online` | Publish |
   | `stick` | `tama/+/action` | Subscribe |
   | `stick` | `tama/+/msg` | Subscribe |
   | `phone` | `tama/+/action` | Publish |
   | `phone` | `tama/+/msg` | Publish |
   | `phone` | `tama/+/state` | Subscribe |
   | `phone` | `tama/+/online` | Subscribe |

4. Open the **All Users** tab, click **+ Add**, type `#` as the Topic, pick **Publish & Subscribe**, set Permission to **Deny**, and click **Confirm**. Do this step last: from then on, a login without its own rules can do nothing.
5. Run `online_check.py` from the Mac (verify-tamagotchi's `features/mqtt.md`). Every `rule-*` line should read PASS where it read NOT SET. Open the page on the phone and tap Feed to see the Stick still answers.
6. In M14, when you add the user `her` under **Access Control → Authentication**, give it the same 4 rows as `phone` in the Username tab.

If the page or the Stick stops working after step 4, delete the All Users rule. Everything is allowed again, and `online_check.py` names the row that is missing.

**The setup confirmation.** A POST that parses returns `202 {"ok":true,"confirm":"on the Stick"}` and opens a prompt on the Stick for 60 s, over whatever screen is up. A saves, B or the timeout throws it away. Only one setup can wait at a time: a second POST while one waits gets `409`. The page says "Press A on the Stick to save". The parsed setup waits in RAM only and is cleared after either answer.

**Keeping it fixed.** From 2026-12-17 every change passes a security check: `tools/security-check.py` runs in CI (the `security` job), and each PR answers the seven questions in verify-tamagotchi's `features/security.md` with evidence. Every milestone block from 12a on has a box for it.

## 16. 📦 Updates Over the Internet (milestone 12)

Milestone 12 lets a new firmware reach the Stick without a USB cable. GitHub builds and signs it, GitHub Pages hosts it next to the page, and the Stick downloads it when you tap **Install** on the page. USB flashing still works and stays the way back from anything.

**Status.** 12a (versions and signed manifests) and 12b (download, install, and rollback on the Stick) are built. 12c is next: the page's Firmware row and Install button, and `pages.yml` copying each release's files to Pages. Until 12c, nothing on the page sends the `check` and `install` commands. The device tests send them from the Mac. The overview below is the plan. The sequence after it is the install as 12b built it.

```mermaid
flowchart LR
    TAG["🏷️ You push a tag<br/>v1.3.0"] --> CI["GitHub Actions<br/>build + sign"]
    CI --> PAGES["GitHub Pages<br/>/fw/manifest.json<br/>/fw/tama-10300.bin"]
    PAGE["📱 The page"] -- "1. sees fw=10200, fwnew=10300<br/>2. you tap Install" --> BROKER["EMQX"]
    BROKER -- "{cmd: install}" --> STICK["🟧 Stick"]
    STICK -- "HTTPS download<br/>into the other app slot" --> PAGES
    STICK -- "checks signature + sha256,<br/>reboots into it" --> STICK

    classDef svc fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    class CI,PAGES,BROKER svc
    class STICK brain
    class TAG,PAGE out
```

**An install, step by step, as 12b built it.** The steps marked 12c use the page's Install button, which 12c built. They wait for the first release.

```mermaid
sequenceDiagram
    autonumber
    participant P as 📱 Page
    participant B as EMQX broker
    participant S as 🟧 Stick
    participant G as GitHub Pages

    P->>B: The check command, 12c
    B-->>S: check
    S->>G: HTTPS GET manifest.json, once the screen dims
    S->>S: Verify the signature, and that the version is above the running one and fwfloor
    S->>B: The state gains fwnew
    B-->>P: The page offers Install, 12c
    P->>B: The install command for that version, 12c
    B-->>S: install
    S->>S: May it install? Battery and retry rules. Save the pet, write fwget, restart
    Note over S: At boot, before the canvas and the speaker: the Updating screen
    S->>G: Fetch manifest.json again and verify it
    S->>G: Stream the image into the other app slot, hashing as it goes
    S->>S: Length, SHA-256, and image check pass. Point the bootloader at the new slot, restart
    Note over S: The new firmware boots pending verify, with a 10-minute deadline and the 30 s loop watchdog
    alt MQTT has been up a minute and the loop still runs
        S->>S: Mark the image valid, raise fwfloor
    else A crash, a reset, a hung loop, or no broker by the deadline
        S->>S: The bootloader goes back to the old slot
        S->>B: The old firmware reports fwfail
    end
```

**What makes it safe.** The signature is the security boundary, not TLS. An update installs only if all of these hold:

1. The manifest's ECDSA P-256 signature checks out against the public key built into the firmware (`include/update_key.h`). The private key lives only in the repo secret `FW_SIGNING_KEY` and in the operator's offline backup. Without it, nobody can make an update the Stick accepts, whoever controls the network, the broker, or the page.
2. The downloaded image's SHA-256, hashed while it streams in, equals the manifest's.
3. Its version is higher than the running one and than the highest version this Stick has ever run, kept in NVS as `fwfloor`. An attacker can't replay an old signed firmware that has a known bug.
4. The battery is at least 50 %, or USB power is on. A download that dies at 10 % would leave nothing broken, since the old slot still boots, but the user would be confused.

There is no route that takes an unsigned image, no HTTP upload on the Stick's own network, and no "skip the check" flag in the normal build.

**The data.** `manifest.json` on Pages:

```json
{"version": 10300, "name": "1.3.0", "size": 1371328,
 "sha256": "<64 hex>", "sig": "<base64 DER ECDSA over the line below>"}
```

The signed bytes are one line, `tama-fw <version> <size> <sha256>\n`, so the Stick checks exactly what it parsed and never has to put JSON back together. `version` is `major * 10000 + minor * 100 + patch`. A new file, `version.txt`, holds the current version name. Local builds read it through an `extra_scripts` hook into `-DFW_VERSION`, and the release workflow refuses a tag that doesn't match it. `name` isn't signed, so the Stick accepts it only when it spells `version` (10300 must say `1.3.0`). Keys the Stick doesn't know are skipped when their value is a string or a number, so a later manifest can add a field without locking out older firmware.

**The Stick's side.** A new module, `update`, is a state machine: Idle → Checking → Available(version) → Downloading(bytes) → Verifying → Rebooting, plus Failed(reason), which returns to Idle.
- **Checking** happens whenever the page sends `{"cmd":"check"}`. A daily check during an Online check-in is planned, not built. It is one HTTPS GET of `manifest.json` from `joseph5105.github.io`. The chain ends at ISRG Root X1 (checked 2026-12-17: leaf, then Let's Encrypt, then Root YR, then cross-signed by ISRG Root X1). `include/pages_ca.h` holds X1 and Root YR, so the Stick keeps working when Let's Encrypt drops the cross-signature. It also holds DigiCert Global Root G2, in case Pages goes back to DigiCert, which signed `*.github.io` before (§ 19, risk 16).
- **Available** adds `"fwnew":10300` to the state JSON, so the page can offer it.
- **Downloading** starts on `{"cmd":"install","version":10300}` from the action topic, for the version the last check found, at most a minute after a failed one, and never for a version that already failed, unless the command adds `"retry":true`, as the page's Try again does (from the 2026-12-22 scan). A check never hid a failed version: `fwfloor` rises only once a version runs healthy, so a check still finds it. The Stick saves the pet, says `online` "0", and restarts. While a note or a voice is coming in, the install waits for it to complete or be dropped, up to 120 s from the command (`updateInstallHolds()`), and logs `Update: install waits for a message coming in`, since the restart would drop its chunks (B4). At boot, before the canvas (64.8 KB) and the speaker take their heap, it joins the home Wi-Fi with MQTT held off, shows an "Updating 47 %" screen with the pet asleep, drawn straight onto the panel, and streams into the inactive slot with `esp_ota_write()`.
- **After the reboot** the bootloader runs the new image in "pending verify" (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`, read from the framework's sdkconfig). The firmware calls `esp_ota_mark_app_valid_cancel_rollback()` only once MQTT has been up a minute with the loop still running. A crash or reset before that makes the bootloader go back to the old slot, and so does the loop watchdog: a loop that stops for 30 s panics and restarts the Stick. So does a 10-minute deadline, an `esp_timer` armed before `setup()`, which catches an image that never reaches the broker or hangs where the watchdog can't see. On a valid image the watchdog's restart boots the same firmware, which loads and catches up the pet. The Stick doesn't sleep meanwhile, since a deep sleep's wake skips the rollback. The old firmware then reports `"fwfail":10300`, and the page says "1.3.0 didn't start, so the Stick went back." with a **Try again** button.
- **The save across a rollback.** A new image saves the pet at boot, before it is marked valid, so if it rolls back, the old firmware reads what the new one wrote. Before any `PET_VERSION` bump, either the old firmware must load the new save, or the new firmware must not write the new format until it is marked valid. Otherwise a rollback reads a save it doesn't know and starts `Pet: new`. Since the 2026-12-22 scan, it first keeps the save it can't read in `petold` (§ 10), so her pet comes back once a firmware that reads it runs again, but until then she has a new egg. A rollback onto a newer NVS format would erase NVS before `setup()`: the release rule in § 10 keeps the platform fixed, and the save mirror brings back the pet and `fwfloor` if it happens anyway.
- `[state]` gains `fw=` and `upd=idle|check|avail|down|verify|fail`.

**The page's side.** A Firmware row: "Firmware 1.2.0. Update 1.3.0 available. [Install]", then a progress line from the state. Install asks "The Stick will restart to install 1.3.0. Install?" first. As built in 12c, the page reads the newest version from `fw/manifest.json` on Pages and from the state's `fwnew`, and sends `{"cmd":"check"}` first unless `fwnew` already names that version ([Notes from 12c](#12c-install-from-the-page)). When `fwfail` is the offered version, the button reads **Try again** and asks "The Stick will restart to try 1.3.0 again. Try again?", then runs the same steps with `"retry":true` in the install command.

**The release workflow** (`.github/workflows/release.yml`) runs on a pushed `v*` tag:
1. Check that the tag matches `version.txt`, build `m5stick-c`, and run `check-firmware.sh`.
2. Hash the image and sign the line with `openssl dgst -sha256 -sign` from `FW_SIGNING_KEY`.
3. Attach `firmware.bin` and `manifest.json` to a GitHub Release.

`pages.yml` also runs when the Release workflow finishes for a tag (`workflow_run`). It copies the newest release's `manifest.json` into `_site/fw/`, and its `firmware.bin` as `_site/fw/tama-<version>.bin`, so the page and the firmware publish together from one site. Every deploy does this, since a deploy replaces the whole site. Pages allows 1 GB, and each image is about 1.4 MB.

**Space.** The two 1.875 MB app slots that M8's `min_spiffs` table made are exactly OTA's slots, so nothing moves. The firmware is 1.35 MB (68 %). The update code adds an estimated 25 KB (a guess: HTTPClient, `Update`, and the PSA ECDSA verify). 12a measured the parser and the PSA check together at about 3.5 KB in the test build, so the guess is mostly HTTPClient and `Update`.

12b measured the whole update code at 34,528 B, and the firmware at 69.5 % of the slot. After its two rounds of safety fixes it is 1,369,231 B, 69.6 % (Notes from 12b).

---

<a id="part-b-plans-not-built-yet"></a>

# Part B: Plans and Partly Built Work

Sections 17 to 19 cover what is designed but not finished: notes from the phone (M13), the gift (M14), voice (M15), and the open risks and questions. Part of M13 is built: 13b carries notes to the Stick and stores them. The rest of § 17, and all of § 18, is still a plan.

<a id="17--messages-from-the-phone-milestone-13-planned-voice-in-milestone-15"></a>

## 17. 💌 Messages from the Phone (milestone 13, partly built; voice in milestone 15)

Milestone 13 lets the giver type a message on the page, with any emoji and stickers, and the cat on her Stick says it in a speech bubble. Voice messages follow in milestone 15, once the SPK2 Hat arrives. They travel the same way, so 13 builds the shared part.

**Status.** 13b is built: the `msg` topic, the chunks, the reassembly, and the note slots in flash, described below under "How it travels" and "Where notes live" (Notes from 13b). 13c is planned: the composer on the page, the bubble and the Read action on the Stick, and read receipts on the page. Voice is built (15b, under "Voice" below and Notes from 15b) and waits for its device and live checks.

**A note's trip.** The steps marked 13c are planned. The rest is built.

```mermaid
sequenceDiagram
    autonumber
    actor G as The giver
    participant P as 📱 Page
    participant B as EMQX broker
    participant S as 🟧 Stick
    actor O as The owner

    G->>P: Type a note, add emoji and stickers, 13c
    P->>P: Draw it as a 127 x 96 picture with 256 colors, 13c
    P->>B: 13 chunks on the msg topic, QoS 1, chunk 0 first
    Note over B: Holds them for a sleeping Stick until its next check-in
    B-->>S: The chunks
    S->>S: Write each chunk into a free slot. Check the CRC. Write the slot header last
    S->>B: The state gains notes, the unread count
    B-->>P: Delivered, 13c
    S->>O: A 💌 above the cat and a chime, 13c
    O->>S: Press A on Read, and the bubble opens, 13c
    S->>B: The state's read names the newest read note
    B-->>P: Read ✓, 13c
```

**Why voice moved to M15 (13a, settled 2026-12-17).** The spike played the same phrase in 8 versions on the buzzer: 8, 11, and 16 kHz, plain and tuned for the buzzer, gain 48 and 96, and output at 48 and 96 kHz. Each version played its full 2.86 s without stalling the loop (`m13a-timing.log`). The operator heard every version as too quiet, while the jingles are loud. A jingle drives the buzzer fully on and off at one pitch near its resonance. A clip is a smooth waveform made of fast pulses, which moves the buzzer far less, most of all at speech's lower pitches. The operator chose M5Stack's SPK2 Hat (an I²S speaker on top of the Stick, supported by M5Unified on the StickC Plus) and is buying it. Branch `spike/m13a-buzzer-voice` keeps the spike.

**The design: the phone draws, the Stick shows.** The Stick has one small font and no emoji. Fonts for every emoji, every sticker, and every language would not fit and would never be done. The phone already draws all of them. So the page draws the message into a picture exactly the size of the bubble, and the Stick shows that picture. Whatever the phone can draw, the cat can say, with no font work on the Stick.

**The note.** A picture 127 × 96 pixels, 8-bit indexed: a 256-color palette (RGB565, 512 B), then 12,192 B of pixels, 12,704 B in all. The Stick draws the bubble's outline and its tail toward the cat's mouth around it. One note is one bubble. The page's preview is drawn by the same code that makes the picture, so what fits on the phone fits on the Stick.

**The composer on the page.** A text box, the phone's own emoji keyboard, and a sticker tray:
- **Built-in stickers** come from `web/stickers/`: pixel hearts, cat faces, "miss you", a sun, and a moon, drawn to match the pet.
- **Custom stickers.** "Add your own" takes any photo or image, crops it square, shrinks it to 32 or 48 px, and keeps it in this browser's storage for next time.
- A sticker is placed by tapping it, and dragged to move it.

The page draws the text with the system font, wraps it to the bubble, picks the largest size that fits (16 down to 10 px), lays the stickers on top, and turns the result into 256 colors.

**How it travels.** The topic `tama/<id>/msg` carries every kind of message, notes now and voice in M15. QoS 1, not retained, so the broker holds it for a sleeping Stick.
- Each MQTT message is a 12-byte header, little-endian: `kind` u8 (1 note, 2 voice), `count` u8, `index` u16, `id` u32 (never 0), and `crc32` u32 of the whole message, the same in every chunk. Then up to 1,024 B. A note is 13 of them, and starts at chunk 0.
- `PubSubClient`'s buffer grows from 512 B to 1,100 B, in the vendored copy from 11a.
- The Stick writes each chunk into its slot and keeps a bitmap. When every chunk is in and the CRC matches, it writes the slot's header last, so a note cut off halfway never shows as complete.
- A check-in stays awake while chunks arrive, up to 20 s instead of 7. While a voice's chunks keep coming, each within 5 s of the last, it stays up to 60 s.
- Once the screen has been lit this boot, a note or a voice coming in holds the deep sleep, as a joined phone does, until it completes or has had no chunk for 120 s (B5). Before, an idle timer that ran out mid-voice slept, and the chunks after the wake were orphans. A dark timer wake keeps the check-in's own caps above.

**Where notes live.** The 128 KB `spiffs` partition, unused since M8, without a file system (`esp_partition_write`):
- The first 64 KB hold 4 note slots of 16 KB. At most 3 notes are kept, so a note always comes into a slot that holds none, and the oldest goes only when a new note completes. Each slot's header holds `magic`, `seq`, `id`, `crc32`, `length`, `at` (the Stick's clock when the note came in), `kind`, and `read`.
- At most 4 notes start at once, then 1 every 5 minutes, since each start can erase each of its slot's 4 sectors once and a sector lasts about 100,000 erases.
- The other 64 KB hold the voice message (below).

**Reading it on the Stick.**
- A new note shows a 💌 above the cat and plays a short chime, except in quiet hours (§ 18).
- A **Read** action appears on the bar while notes are kept. A shows the newest unread: the cat looks up, its mouth moves for a beat, and the bubble opens above it. B steps to older notes, and any other press closes it. On battery, the screen stays on while a note is open.
- On battery, a note arrives at the next hourly check-in. On USB power, or while the Stick is awake, it arrives within seconds.

**Read receipts.** The state gains `notes` (how many are unread) and `read` (the newest read note's `id`). The giver's page shows each sent note with "Delivered" once the Stick has it, and "Read ✓" with her local time once she opens it.

**Who sends.** § 15's rules are set in EMQX (checked 2026-12-20), so only the `phone` and `her` logins may publish `tama/+/msg`, and only `stick` may subscribe to it. Before they were set, any broker login, `stick` included, could publish it. The start limit still keeps a flood from wearing out the flash. The Stick checks every header: the kind, a count of at most 13 for a note, the CRC, and the picture's exact size. Anything else is dropped.

**Space and cost.** About 8 KB of firmware (a guess), 600 B more heap for the bigger buffer, and 64 KB of the partition. A note is about 13 KB of broker traffic, which barely touches EMQX's free tier.

**Voice (15b).** The giver records up to 10.7 s on the page, and the cat says it through the SPK2 Hat. It uses the same topic, chunk header, and start limit as a note.

```mermaid
sequenceDiagram
    autonumber
    actor G as The giver
    participant P as 📱 Page (Pages URL)
    participant B as EMQX broker
    participant S as 🟧 Stick
    actor O as The owner

    G->>P: Record, Stop, Preview
    P->>P: Resample to 12 kHz, peak to -1 dBFS, IMA ADPCM
    P->>B: Up to 64 chunks, kind 2, QoS 1. Sent once all are acked
    B-->>S: The chunks, at once or at the next check-in
    S->>S: Write them beside the kept voice. Check the CRC. Header last
    S->>B: The state's voice names it
    B-->>P: Delivered
    S->>O: A speech bubble in the corner, and a chime if the screen is on
    O->>S: A plays it. The cat's mouth moves with it
    S->>B: The state's heard names it
    B-->>P: Heard ✓
```

- **The clip.** 15a's IMA ADPCM clip at 12 kHz, 6,083 B a second. The longest is 65,504 B, the voice region less its 32-byte header: 129,192 samples, 10.77 s, 64 chunks. The page stops recording at that length.
- **Recording.** Only the online page records: `getUserMedia` needs HTTPS, and the Stick's own page is plain HTTP, so there the Voice section says to use the online page. The page resamples to 12 kHz, scales the peak to -1 dBFS, and encodes as `tools/voice_encode.py` does. Its encoder gives the same bytes as the Python one for the same samples, and Preview plays the encoded clip, decoded in the page, so what she hears is what the giver heard.
- **One voice kept, in the partition's second 64 KB.** 16 sectors of 4 KB. The kept voice sits at one end, and a new one is written at the other, so two voices of up to 8 sectors each (5.3 s) never touch. The kept one plays until the new one completes and its header is written. A longer new voice overlaps the kept one, which is dropped when the new voice's first erase reaches its sectors. From then until the new one completes, she has no voice, and if it never completes, none. That is the price of 10.7 s in 64 KB.
- **The header** is a note slot's 32 bytes at the start of the voice's first sector, little-endian: `magic` u32 ("VOIC"), `seq`, `id`, `crc32`, `length`, `at` (u32 each), `kind` u8 (2), `heard` u8 (0xFF unheard, 0 heard), then 6 bytes of 0xFF. The magic goes last. At boot the Stick reads the sector starts where a voice can begin: sector 0, and a sector from which the header's length ends at the last one. It skips the sectors inside each voice it finds, since a header there would be clip bytes that a sender planted (R9). It keeps the valid voice with the highest `seq` whose CRC matches, and clears the magic of any older one, which a power cut can leave. A header planted in an old clip's bytes past a newer, shorter voice can still read as one; only `phone` and `her` can send it, and they can replace the voice anyway.
- **Taking chunks.** Chunk 0 starts a voice: its first 12 bytes are the clip's header, which gives the length. The Stick refuses a clip over 65,504 B (`bad clip`), a count that isn't the length's, and a size that isn't the index's. Any other chunk of an unknown id is an orphan. A chunk with the kept voice's id and CRC is a duplicate, so a redelivery never erases it. One voice assembles at a time, and a new chunk 0 takes over. Each sector is erased once per voice, and the CRC is read back from flash before the header goes in. Voices have their own start limit: 4, then 1 every 5 minutes, so a flood erases a sector at most 16 times an hour.
- **Listening.** While a voice waits unheard, a speech bubble shows in the top right corner. A plays it, and so does **Listen** on the bar, which stays while a voice is kept, so she can hear it again. Before playing, the Stick checks the CRC of the bytes the speaker will read, straight from flash through a memory mapping. While it plays, the cat talks: its mouth opens for each block of 505 samples whose mean loudness is 1,500 or more, timed by the clock, as the speaker plays it. The screen stays on until it ends. Web actions wait, and a stage jingle stays quiet, since a jingle's rest would stop the clip. An erase under the clip stops it first.
- **The chime.** A new voice plays three rising notes if the screen is on. On a check-in with the screen dark, the bubble waits quietly. Quiet hours (14a) will silence it too.
- **Heard receipts.** The state gains `voice` (the kept voice's id, 0 for none) and `heard` (the same id once she has listened, else 0). Listening writes 0 over the header's `heard` byte, which flash allows without an erase. A new voice starts unheard. The page shows Sent when the broker has acked every chunk, Delivered when `voice` is its id, and Heard ✓ when `heard` is.
- **Who sends.** The same rules as notes: only `phone` and `her` may publish `tama/+/msg`.

## 18. 🎁 Ready to Give (milestone 14, planned)

The Stick is going to someone far away. After that, nobody can plug it into this Mac. Everything it ever needs has to arrive over the internet (M12), its owner has to be able to set it up on her own Wi-Fi in a couple of minutes, and it must never wake her at night. Milestone 14 covers the rest of what that takes. Notes with emoji and stickers (M13), and voice messages once the SPK2 Hat arrives (M15), are the features added for her.

**Two people, one pet.** The gift's owner plays with the Stick in her home and her time zone. The giver looks after the pet and sends notes from the Pages URL in his. Each has their own broker login, and both see the same pet.

| Who | Where | Broker login | What they do |
|---|---|---|---|
| The owner | Her home Wi-Fi, her time zone | `her` (new) | Plays on the Stick and on the page, reads notes |
| The giver | Anywhere | `phone` | Cares for the pet from the page and sends notes |
| The Stick | Her home Wi-Fi | `stick` | As in M10 |

**What changes, and why.**

| # | Change | Why it matters for the gift |
|---|---|---|
| 1 | **Quiet hours.** Settings gains `Quiet 22–8` (off, or start and end hours in her local time; 22 to 8 by default). During quiet hours nothing plays by itself: no care beep at the hourly wake, no jingles on hatching or growing, no chime when a message arrives. A sound she asks for still plays (a button press, Listen) | The hourly care check would otherwise beep at 3 am her time |
| 2 | **`at` in UTC.** The state's `at` becomes Unix seconds in UTC, and the state adds `tz` (her POSIX zone). The page works out "last seen" in UTC and shows her local time beside it: "Last seen 5 min ago (11:42 pm her time)" | Today `at` is her local clock, and the page assumes the viewer shares her time zone (§ 14, Notes from 10c). Across time zones, "last seen" would be off by hours |
| 3 | **Setup with only her Wi-Fi.** On the Stick's own page, the broker fields become "Keep the saved broker (recommended)" and stay empty. Empty broker fields keep what the Stick already has. Her time zone comes from her phone, as it does today | The giver sets up the broker before wrapping it. She types only her Wi-Fi name and password, then presses A on the Stick (11b) |
| 4 | **New egg.** ✅ Built ahead of 14b, in Settings' Pet page behind the yes/no question (§ 9): `New egg`, then B to Yes and A. It starts a new pet through `main`'s `petNewEgg()`, the hook's `n` path: stage Egg, a new hatch. It keeps the settings, the Wi-Fi, and the broker | She unwraps an egg that hatches for her, not the test pet |
| 5 | **Her own login.** The giver adds the user `her` in the EMQX console, with the same rules as `phone` (§ 15). The page already takes any login and finds the Stick by itself | Either login can be changed without touching the other, and nobody has to share a password |
| 6 | **A first-run card on her page.** The first time a login connects, the page shows three lines: what the buttons do, that notes show a 💌, and that it checks in hourly on battery | She has no README |

**The handoff, in order (the giver's checklist, kept in `README.md`).**
1. Flash the last release over USB. It is the last USB flash, so the version on the Stick must already have M12. Flash the release's `firmware.bin`, not a local build: only the release is built with the real key and checked by `release.yml`.
2. On the Stick's own page, set up the broker with the `stick` login and any Wi-Fi. Then in Settings, set Quiet hours, then Pet, New egg, B to Yes, A. The pet screen shows the egg in its box, and the next press lets it out, so turn the Stick off next.
3. Charge it to 100 %.
4. In the EMQX console, add the user `her` and the rules for it. Send her the Pages link and her login.
5. When she has it: she holds the side button to turn it on, sets Net to Local, joins `Tamagotchi-XXXX` with the password on Settings' Network page, types her Wi-Fi on `http://192.168.4.1`, presses A, and sets Net to Online.

**Not in M14.** "Thinking of you" taps, a countdown to the next visit, special days, and doodles. Each of them can come later as an update over the internet, since M12 makes that possible.

## 19. ⚠️ Open Risks and Questions

| # | Risk / question | How to settle it |
|---|---|---|
| 1 | ✅ **Settled before M5 (2026-12-13): the RTC works. It had never been set.** Every `getDateTime()` read failed although `M5.Rtc.isEnabled()` was true. A throwaway probe build found why. **(a)** M5Unified detects the board as M5StickCPlus (`M5.getBoard()` = 4). The `board =` value never reaches it: `m5stick-c` defines `ARDUINO_M5STACK_STICKC`, while M5Unified 0.3.1 and M5GFX only look for `ARDUINO_M5STICK_C` or `ARDUINO_M5STICK_C_PLUS`, then autodetect from the display and the I²C bus. A probe built with `board = m5stack-stickc-plus` (it exists in espressif32 9.0.0) also got board 4. **(b)** An I²C scan of the internal bus (SDA 21, SCL 22) finds 0x34 (the AXP192) and 0x51 (the BM8563). The chip answers. **(c)** Its raw registers had the voltage-low flag set and month 0, though the seconds were counting. M5Unified's PCF8563 driver checks every field (month 1–12, weekday 0–6) and returns false, so a chip that was never set fails every read. **(d)** One `setDateTime()` fixed it: reads succeed, the flag clears, and the time keeps counting through resets and reflashing. | No build change: `board = m5stick-c` stays. Set clock (M5) writes the RTC, and `clock` treats a failed read or the voltage-low flag as "no RTC time" and falls back to the save (§ 10). Evidence: `.claude/verify-evidence/rtc-probe-20261213-205252.log` (local). **Still open:** whether the RTC keeps time through a full power-off (hold PWR 6 s). That needs a person to press the button. |
| 2 | Is the PMIC really an AXP192 on the SE? That changes how deep sleep and power-off work. | ✅ Measured during the risk 1 probe: `M5.Power.getType()` is AXP192, and it answers at I²C 0x34. M6 can use the AXP192 paths. |
| 3 | Controls change in M3 (B shows the action bar, and blink moves to idle). | Built in 3b as § 9 proposes. The autonomous build run chose it, and the operator has not confirmed it yet. To change it, edit `src/screens/pet_screen.cpp`. |
| 4 | Catch-up cap (7 days), the decay rates, and M7's growth: the adult cut-offs (24 and 72 mistakes), and sickness after 12 h of neglect | Game design. Tune them by playing. The time-warp commands make this fast. |
| 5 | Does a live TLS connection fit the heap? M8's lowest was 99 KB with a laptop joined, and TLS takes an estimated 40 to 50 KB. | 10b's spike measures `heap_min` during the connect, against the 60 KB floor. Online replaces the access point, which frees part of what M8 used. |
| 6 | How long does EMQX's free tier keep the session of a Stick that sleeps for an hour? | 10b's spike sends an action during an hour of sleep. The fallback is a retained inbox with sequence numbers (§ 14 plan, 10b). |
| 7 | Does TLS need the clock set before it accepts the broker's certificate? | 10b's spike connects with the RTC unset. If that fails, the Stick sets the clock over NTP first, which 10a already builds. |
| 8 | Can a scene hold 20 frames a second while a jingle plays? | 9b measures `fps` during Feed. If the full-canvas push is the limit, push only the rows that the scene changed. |
| 9 | ✅ Can the buzzer play speech well enough? No: too quiet (13a, 2026-12-17). The SPK2 Hat is on order. For M15: which rate sounds good enough on the Hat? IMA ADPCM fits 8.1 s at 16 kHz in 64 KB, 10.8 s at 12 kHz, and 16.1 s at 8 kHz. 15b uses 12 kHz, the operator's pick, and the operator still listens on the Hat | 15a's spike plays one phrase at each rate on the Hat, and the operator listens (Notes from 15a) |
| 10 | Does EMQX Serverless hold 13 queued QoS 1 messages of 1 KB (a note; a voice is up to 64) for a sleeping Stick, and how big can one message be? | 13b sends a note to a persistent session that stays away for an hour |
| 11 | Does the heap hold an HTTPS download while the rest of the firmware runs? | 12b measures `heap_min` with MQTT dropped first. If it's tight, the download happens right after a reboot, before the pet's screens start. *12b: only just, with MQTT dropped: 60.9 to 66.8 KB during the handshake to GitHub's CDN, two runs at or under the floor. The fix took the fallback: an install restarts and downloads before the canvas, lowest 135.6 to 138.6 KB in 10 runs (Notes from 12b)* |
| 12 | Does the ESP32's access point run WPA2/WPA3 transition mode with the operator's phone? | 11c tries it. If a phone fails, WPA2 with PMF capable stays. *11c: the Mac joins with WPA3 (macOS reports `wpa3_transition`). The operator's phone and a WPA2-only device are still unchecked (Notes from 11c)* |
| 13 | Who keeps the signing key? Losing it means no more OTA until a USB flash brings a new public key. Leaking it means anyone can sign an update | The operator makes it once (`openssl ecparam -genkey -name prime256v1`), puts it in the repo secret, and keeps an offline copy |
| 14 | Does her Wi-Fi let the Stick join? A captive portal (a sign-in page) or WPA2-Enterprise (a user name and password, common in dorms and offices) won't work, because the Stick only does WPA2/WPA3 with a password | Ask her what her Wi-Fi uses before the handoff. The fallback is a phone hotspot, or a cheap travel router |
| 15 | How long does a charge last with hourly check-ins? | 14c records a night on battery. If it's short, the check-in goes to every 2 h |
| 16 | A CA change at GitHub Pages or EMQX would fail every TLS check, and the root that fixes it could only come by USB | ✅ Each service has a second root from another CA: DigiCert Global Root G2 for Pages, ISRG Root X1 for the broker. `test/test_roots/` checks that each bundle parses and spans two CAs. Cost: 3.4 KB of flash, and about 2 KB of heap per connection for the extra parsed root (inferred). A move to a third CA still needs a USB flash |

---

# Part C: Milestone Plan and Records

Each milestone ends in a state you can check. "Native" tests run on the Mac with `pio test -e native` (a new env added in M4). "Device" means the `verify-tamagotchi` skill drives the real Stick.

## The Done-when table

| # | Builds | New / changed modules | Done when |
|---|---|---|---|
| **3a** ✅ | Screen interface + shared canvas. **No behavior change** | `screen.h`, `display`, `screens/pet_screen`, `screens/settings_screen`. `main` shrinks to the table | Device: all existing pet-actions and settings recipes still pass, unchanged |
| **3b** ✅ | Action bar: Feed / Play / Clean / Sleep / Stats | `pet_screen`, `pet.h` (Action enum only, actions not working yet) | Device: B shows the bar and steps through the icons, A on each logs the action |
| **4** ✅ | Stats + decay, the Stats screen | `pet` (full), `screens/stats_screen`, `[env:native]` + `test/test_pet/` | Native: the 4 invariants (§ 8) pass. Device: time warp `t` (+60 min) lowers `fullness` by 15 in `[state]`, and Feed raises it |
| **5** ✅ | Save + RTC catch-up | `storage`, `clock`, Set clock in Settings | Device: change stats, `--reset`, and `[state]` shows the same stats minus exactly the elapsed decay. Risk #1 resolved first |
| **6** ✅ | Dim, screen off, deep sleep, timer wake | `power` | Device: after the idle timeouts, serial shows `sleep`, then on button A `Booted` + catch-up. Battery % measured over a night. *Built and checked with the timer wake and a reset in place of button A. Button A and the night's battery still need a person (Notes from 6)* |
| **7** ✅ | Evolution, jingles | evolution table in `pet`, `sound`, new sprites | Native: a scripted 6-day tick sequence reaches Adult and the right form for a given mistake count. Device: the jingle plays without stalling the loop (bob stays at 500 ms). *Built and checked. The sound and the look of each form need a person (Notes from 7)* |
| **8** ✅ | Wi-Fi companion app | `net`, `web_api`, `data/` (in the firmware, not LittleFS) | Device: `curl http://192.168.4.1/api/pet` returns the same stats as `[state]`. POST Feed changes both. Free heap stays > 60 KB with Wi-Fi on. *Built and checked. The page on a phone needs a person (Notes from 8)* |
| **9a** ✅ | Screenshot hook. No visible change | `input`, `display`, `tools/shot.py` | Device: a shot of a new pet decodes to a PNG with the eye and background colors where they belong. Regress passes |
| **9b** ✅ | Scene engine and the Feed scene | new `anim`, `pet_screen`, `sprites.h`, `test/test_anim/` | Native: the fish reaches the mouth at 550 ms. Device: shots during Feed match `sceneAt()`, and `fps` ≥ 20 |
| **9c** ✅ | The other scenes | `anim` rows, `sprites.h` | Native: each scene's key moment. Device: two matched shots per scene. The operator watches every scene. *Built and checked from screenshots. Watching the motion and hearing the jingles need a person (Notes from 9c)* |
| **10a** ✅ | Wi-Fi Off / Local / Online, home Wi-Fi setup, NTP | `settings`, `net`, `web_api`, `storage`, `clock`, `data/` | Device: Online gives `ip=<home address>` and `clock=ntp` within 2 s of the Mac's clock. `heap_min` > 60 KB. *Built and checked without a home Wi-Fi: modes, setup form, migration, and NTP falling back offline. The live join and NTP need the user's Wi-Fi saved (Notes from 10a)* |
| **10b** ✅ | MQTT link: state, actions, online, the hourly check-in | `net`, `main`, `web_api` | Device: a broker client reads the stats in `[state]`, and its Feed plays on the Stick, across a sleep too. `heap_min` > 60 KB, a check-in ≤ 8 s. *Built and checked against the real broker from the Mac (`online_check.py`). The Stick on the broker needs a home Wi-Fi (Notes from 10b)* |
| **10c** ✅ | The page on GitHub Pages | `data/app.js`, `web/`, `.github/workflows/pages.yml` | Live: from the Pages URL in a browser, Feed reaches the Stick in ≤ 3 s while it is awake, and the page shows "last seen" while it sleeps. *Built and checked in headless Chrome on the Pages origin against the real broker with a fake Stick. The real Stick and GitHub's hosting need a home Wi-Fi and Pages turned on (Notes from 10c)* |
| **11a** ✅ | A patched MQTT library | new `lib/PubSubClient/`, `platformio.ini`, `test/test_mqtt_frame/` | Native, under AddressSanitizer: malformed PUBLISH frames (topic length past the packet, QoS 1 with no room for the id) are dropped with no read or write outside the buffer. The unpatched library fails the same test. Device: regress and `online_check.py --stick` pass |
| **11b** ✅ | Setup confirmed on the Stick, New Wi-Fi password, request checks | `net`, `web_api`, `screens/settings_screen`, `data/app.js` | Native: the request checks refuse a wrong `Host`, a foreign `Origin`, and a missing header. Device: a setup POST saves only after A, B throws it away, and so does 60 s. A blind cross-origin POST changes nothing. A slow 1 MB body is cut off within 2 s while the pet keeps drawing |
| **11c** ✅ | WPA3 on the access point, the page's CSP, broker rules, pinned actions | `net`, `data/index.html`, `.github/workflows/*`, `online_check.py` | Device: a phone joins with WPA3 and a WPA2-only laptop still joins. Live: the page works on both origins under its CSP, and `online_check.py` shows `phone` can't publish `state` and `stick` can't publish `action` |
| **12a** ✅ | Versions and signed manifests | new `update` (parsing + verify only), `version.txt`, `include/update_key.h`, new `release.yml` | Native: a good manifest passes. A flipped byte in any field, a wrong key, a version at or below `fwfloor`, and a malformed line each fail. CI: a test tag on a fork-free dry run builds, signs, and the Stick-side verifier accepts the output |
| **12b** ✅ | Download, install, and roll back | `update`, `main`, `net`, `screens/update_screen` | Device, with a local HTTPS rig and a test key in the test build only: a newer signed image installs and boots with the new `fw=`. A bad signature, a wrong hash, an older version, and a download cut off halfway are refused, and the old firmware keeps running. An image that crashes on boot rolls back by itself. `heap_min` > 60 KB during the download |
| **12c** | Install from the page, firmware on Pages | `data/app.js`, `pages.yml` | Live: after the operator pushes a tag, the page offers the update, Install brings the Stick up on the new version with the pet intact, and the operator's USB cable stays unplugged |
| **13a** ✅ | Spike: can the buzzer speak? | throwaway build only | Settled 2026-12-17: every version too quiet to the operator, who chose the SPK2 Hat. Voice moves to M15 |
| **13b** ✅ | The message trip and its storage | `net`, new `messages`, `web_api` | Native: chunk reassembly in any order after chunk 0, duplicates, a missing chunk, a bad CRC, a wrong size. Device: a note sent by `msg_check.py` while the Stick sleeps arrives at the next check-in, survives a reset, and a note cut off halfway never shows as complete |
| **13c** | The composer, the bubble, read receipts | `data/app.js`, `data/index.html`, `web/stickers/`, `anim`, `pet_screen`, `screens/note_screen` | Live: a note with text, emoji, a built-in sticker, and a custom one, sent from the Pages URL, shows on the Stick in matched shots, pixel for pixel as previewed. The page shows "Delivered", then "Read ✓" after A. The operator reads one |
| **14a** | Quiet hours and `at` in UTC | `settings`, `screens/settings_screen`, `main`, `sound`, `web_api`, `data/app.js` | Native: `quietNow()` across midnight and with quiet hours off. Device: a time-warped care wake inside quiet hours prints `Care: quiet` and plays nothing, and outside them it beeps. Live: a page in another time zone shows the right "last seen" |
| **14b** | Setup with only her Wi-Fi, New egg, her login, the first-run card | `web_api`, `net`, `data/`, `screens/settings_screen`, `pet`, `README.md` | Native: empty broker fields keep the saved ones. Device: a setup with only an SSID and password reaches the broker. New egg gives a fresh Egg and keeps Wi-Fi and broker. Live: the `her` login sees the same pet and can't publish `state` |
| **14c** | The dress rehearsal | no new code | Live, end to end, on a network that is not the giver's (a phone hotspot standing in for her home): the handoff checklist from step 2, a note with stickers, one update over the internet, and a night of quiet hours with the battery at the end recorded |
| **15a** | Sound through the SPK2 Hat | `main`, new `adpcm`, new `voice`, `tools/voice_encode.py` | Device: jingles and a test clip play through the Hat. The gift always has the Hat on, and without it the Stick is silent (the operator's call, 15b). The operator listens |
| **15b** | Voice messages | `messages`, new `voice_store`, `net`, `web_api`, `data/app.js`, `data/index.html`, `anim`, `pet_screen`, `main` | Native: voice reassembly, the slot at either end, power cuts, heard. Live: a recording on the Pages URL plays on the Stick through the Hat, with the Talk beat, and the page shows Delivered, then Heard ✓. The operator listens |

## Notes from milestones 3a to 8

### 3a. Screen interface and shared canvas

**Notes from 3a.** Where the code differs from the design above, and why:

- `Settings` values and `loadSettings()`, `saveSettings()` and `applySettings()` stay in `src/settings.cpp`, apart from the Settings screen. `storage` takes over the NVS part in M5.
- `main` plays the screen-change tone. The Settings screen prints `Open settings` in `enter()` and `Close settings` in `exit()`, so serial output keeps its old order.
- `printState()` (the `[state]` line) lives in `settings_screen.cpp`, because that screen owns the `sel=` cursor it reports. Later milestones that append fields can move it to `main`.
- `displayBegin()` also sets the portrait rotation. The pet screen draws the kitten 3 px from the left edge, where the old 128 px canvas put it.

### 3b. Action bar

**Notes from 3b.**

- Serial lines: `Bar: show`, `Bar: <icon>` when B moves the selection, `Action: <icon>` when A runs it, and `Bar: hide (<why>)` with `why` one of `action`, `pwr`, `timeout`, or `leave`. `[state]` ends in `bar=<hidden|Feed|Play|Clean|Sleep|Stats>`.
- A runs the action and hides the bar, which is the Acting → Idle step in the § 9 diagram. Until M4 an action only gives feedback: its own tone, a hop, and the `Action:` line. Stats only logs, because the Stats screen comes in M4.
- The bar reopens on the icon it last had selected (Feed after a boot), so doing the same action again takes B, A.
- Only showing the bar and B restart the 5 s timer. A and PWR hide the bar at once. The test hook's `?` is not a button press.
- Holding A with the bar shown still opens Settings. The pet screen's `exit()` hides the bar and prints `Bar: hide (leave)`.
- `Action` in `pet.h` is `{Feed, Play, Clean, Sleep, Stats}`, the five bar icons, not the § 8 list. Stats opens a screen instead of changing the pet, so M4 can move it out of `Action` when it adds `petApply()` and the other actions.
- The kitten's top edge moved from y = 40 to y = 36. Its lowest bob now ends at y = 198, 3 px above the 38 px bar, and a hop lifts it to y = 24. A `static_assert` in `pet_screen.cpp` checks the fit.
- `printState()` moved to `main.cpp`, as the 3a notes planned. Each screen exposes one getter for its field: `settingsSelName()` and `petBarName()`.
- The icons are 10×10 pixel art in `sprites.h`, drawn ×2: a rice ball, a ball, a sponge with bubbles, "Zz", and a bar chart. The selected icon gets an orange outline, and its name shows above the row.

### 4. Stats and decay

**Notes from 4.**

- `PetState` is the § 8 struct plus three minute counters at its end: `statMinutes[4]`, `poopMinutes`, and `neglectMinutes`. They keep fractional rates such as "−1 every 4 minutes" exact with integer math. They are state, so invariant 2 holds across calls and, from M5 on, across a save. `operator==` is defaulted, so tests compare whole states.
- A new pet starts as an awake `Baby`: fullness 80, happiness 80, hygiene 100, energy 100. M7 adds the Egg, hatching, and the evolution table. M4 kept § 8's `Gone` stage, which ignored ticks and actions, but nothing led to it. M7 dropped it: the pet never dies (Notes from 7).
- Rates, the `RATES` table in `pet.cpp`. Awake: fullness −1 per 4 min, happiness −1 per 5, hygiene −1 per 8, energy −1 per 6. Asleep: fullness −1 per 8 min, energy +2 a minute, and the pet wakes at 100. Happiness and hygiene hold still while it sleeps. A poop comes every 180 awake minutes, up to 4. Two changes from the § 8 diagram: it gave hygiene no rate, and its "fullness −0.5" asleep is read as half the awake rate. At 0.5 a minute, a sleeping pet would get hungry twice as fast as an awake one.
- Neglect: a stat at 0 or 3+ poops for 15 minutes in a row is a care mistake, and every further 15 minutes is another. If the pet is dirty at that moment (3+ poops or hygiene 0), it also gets sick. The diagram's "maybe sick" is this fixed rule, not a random roll, so tests and catch-up always agree.
- Actions, the `RULES` table in `pet.cpp`. Stats clamp to 0..100. `petApply()` returns false, and changes nothing, when the action isn't allowed:

  | Action | Allowed when | Fullness | Happiness | Hygiene | Energy | Also |
  |---|---|---|---|---|---|---|
  | Feed | awake | +25 | | | | |
  | Snack | awake | +10 | +10 | | | |
  | Play | awake and not sick | −5 | +25 | −5 | −10 | |
  | Clean | awake | | | +100 | | poops = 0 |
  | Sleep | awake | | | | | falls asleep |
  | Wake | asleep | | | | | wakes up |
  | Medicine | awake and sick | | −10 | | | cured |

  Snack has no bar item. The M8 web app can send it.
- Each bar item is a pet action or "open Stats": an `std::optional<Action>`, empty for Stats. Stats left the `Action` enum. The Sleep item is a toggle: while the pet sleeps it reads Wake and sends `Action::Wake`. The model keeps Sleep and Wake as separate actions, so repeating one never flips the pet back, which matters for M8 web requests. The Medicine item shows only while the pet is sick, between Sleep and Stats. A refused action buzzes low and prints `Action: <name> (refused)`.
- A on the Stats item leaves the pet screen the way hold A does: `Bar: hide (leave)`, then `Open stats`. It no longer prints `Action: Stats`. On the Stats screen, A, hold A, or PWR returns to the pet and prints `Close stats`. The screen redraws once a second, because the pet keeps living behind it.
- `main` owns `PetState pet`. `screen.h` declares it so screens can draw it and call `petApply()`. `main` calls `petTick(pet, 1)` each time 60 s of `millis()` pass, and it adds exactly 60 s to its timer so the ticks don't drift. Until M5, each boot makes a new pet with `petNew(0)`, because there is no clock or save yet.
- The pet screen shows the pet's condition. Along the top, it shows the icon of the action each need calls for, for a stat under 25 and for a sick pet. While the pet sleeps, the screen darkens, the eyes stay shut, and Zz shows top right. Poops sit along the bottom, under the bar when it is shown.
- `[env:native]` uses `test_build_src = yes` and `build_src_filter = -<*> +<pet.cpp>`, so it compiles only `pet.cpp`. Every other file in `src/` includes M5Unified. This keeps the § 8 layout (`include/pet.h`, `src/pet.cpp`) instead of moving the pet into `lib/`. `default_envs = m5stick-c` keeps a plain `pio run` from building the native env, which has no `main()`. It also stops `pio run -t upload` from flashing both device builds in turn.
- `test/test_pet/` has 21 tests: 17 examples of the rules, and one property test per invariant. Each property test runs 300 random pets through 100 random ticks and actions, with a fixed xorshift seed.

### 5. Save and RTC catch-up

**Notes from 5.**

- Risk 1 came first and needed no build change (§ 19). The RTC had never been set. Set clock writes it, and `clock` counts a failed read or the BM8563's voltage-low flag as "no RTC time".
- `clock` reads the RTC once at boot and once on Set clock. In between it counts `millis()` from that reading, folding whole seconds into its base each call, so `millis()` wrapping after 49 days does no harm. It never steps backwards while the Stick runs, and it doesn't read I²C 100 times a second. Without an RTC time, it counts from the save's `lastTickEpoch`, because the § 10 blob has no separate "saved at" time. On that path the pet loses the time the Stick was off, plus up to the minute before its last save.
- The Stick has no time zone. The clock keeps local time and counts it as Unix seconds, as if local time were UTC. Catch-up only needs differences, so this is enough until M8's NTP, which will need a time-zone setting.
- `petCatchUp(pet, now)` in `pet` holds the § 10 guards, so they are unit-tested. If the clock went backwards, the pet keeps its stats and its `lastTickEpoch` becomes `now`. Leaving the old time in place would freeze the pet until the clock passed it again. Past the 7-day cap, the extra time is skipped by moving `lastTickEpoch` forward, so the next catch-up doesn't count it again.
- Live play calls the same `petCatchUp(pet, clockNow())` every loop, in place of M4's 60-second `millis()` timer. Catch-up and live play are one path, and a native test checks that catch-up in one call, in many small calls, and as N single ticks all agree.
- The blob is 31 bytes: `TAMA`, then every `PetState` field in order (little-endian, M4's minute counters included), then a CRC-16/CCITT-FALSE. `PetState.version` is the blob's version byte, so there is no second version number. A wrong size, magic, CRC, or version reads as "no save", and the Stick starts a new pet. A native test pins the bytes, so a field change without a version bump fails.
- `main` saves when anything but time changes the pet. It compares the pet before and after the screen's `update()`, which catches actions and Set clock without screens reporting them. It also saves on every screen change, every 5 minutes, and after boot's catch-up. Time passing alone (the live minute, `t`) waits for one of those. `storage` keeps the bytes it last wrote, so an unchanged pet is never written. Each write prints `Saved: <why>`. Saving before deep sleep comes with M6.
- `storage` now owns the settings keys too, moved unchanged from `settings.cpp`, as the 3a notes planned. `DEFAULT_SETTINGS` moved to `settings.h`.
- Set clock is Settings' third item. Its label is Time, because "Clock" next to HH:MM overlapped at text size 2. The editor sets hour, minute, year, month, and day. The date is there whether or not the RTC works. Without an RTC it lasts until power-off, as the time does. Closing applies the change as a step from the time now, which keeps the seconds. `main`'s `setClock()` moves the pet's `lastTickEpoch` by the same step, so setting the clock never makes the pet catch up a jump, or skip one as a backwards clock.
- The info area of Settings shows the date (or "no RTC"), and its Time row went away, since the Time item shows it.
- Free heap with Settings open: 229 KB before M5, 228 KB after. Flash use grew 5.9 KB (542,463 to 548,343 B, 42% of the app slot) and static RAM 72 B.

### 6. Dim, screen off, deep sleep, timer wake

**Notes from 6.**

- `power` (`src/power.cpp`) drives the hardware. Its rules live in `include/idle.h`, plain C++ with 12 native tests: dim at 30 s, off at 60 s, deep sleep at 5 minutes without a press, and never on USB. Each loop, `main` calls `powerUpdate()` before the screens. While the screen is off, `main` skips the screen's `update()`, so nothing draws to a dark panel.
- The wake press. A button that goes down while the screen is dim or off lights it at once, and that press's click, hold, or B event never reaches a screen. `InputEvents` gained `held` (A or B down now) for this, because A's click only arrives on release. The same rule covers the button that wakes the Stick from deep sleep while it is still down at the end of the boot. A hook char is a press with no `held`, so it wakes and is dropped in the same loop.
- The backlight belongs to `power` now. `applySettings()` asks it to show the brightness setting, so a change in Settings still shows at once. Dim is the lowest brightness level (20 %), a fixed level instead of a fraction. M5GFX maps the five levels to the AXP192's LDO2 at 2.5 to 3.3 V, and its driver for the Tough notes that a backlight on an AXP192 LDO does not light below 2.5 V, so nothing dimmer is sure to show. At a 20 % setting, dim looks the same as awake. Off is `M5.Display.sleep()`: LDO2 off and the panel in sleep mode.
- Deep sleep (`powerSleep()`). `main` first calls the screen's `exit()` (so Settings saves its values) and saves the pet (`Saved: sleep` when it changed), then `power` prints `Power: sleep, wake on A or in 3600 s` and sleeps. The AXP192 stays on through deep sleep and keeps DCDC1 (the ESP32 and the RTC) and LDO3 (the panel's logic, which M5GFX must find at the next boot). `power` turns off EXTEN (the 5 V boost for the HAT and Grove pins) and the AXP192's meters. `M5.Power.deepSleep()` turns the panel and the backlight off and starts the ESP32 timer. M5Unified sets no wake pin for the StickC Plus, so `power` arms `ext0` on GPIO 37 (A) itself. M5's `timerSleep()` would wake on the RTC's alarm instead, but it takes `ext0` for GPIO 35, leaving none for A. The ESP32's timer drifts a few percent (60 s came back as 59.2 and 59.6 s), which the catch-up never sees, since it counts with the RTC.
- Every boot prints `Wake: reset|button|timer` first. On a timer wake, `powerBoot()` sets the brightness to 0 before `M5.begin()`, which keeps it. After the catch-up, `petNeedsCare()` decides: `Care: needed` beeps (2400 Hz, 300 ms, at the volume setting, so silent at Off) and starts awake. `Care: none` starts dark and idle as if for the full 5 minutes, so the first loop sleeps again. On USB that start stays at `power=off` instead.
- `petNeedsCare()` is the pet screen's need cues plus 3+ poops: a stat under `NEED_BELOW` (25, moved into `pet.h` so the cues and the beep agree), energy only while awake, sick, or `TOO_MANY_POOPS`.
- On USB the Stick never deep sleeps (§ 11). `power` reads the AXP192's VBUS-present bit (`M5.Power.Axp192.isVBUS()`), measured 1 on this Stick's USB-C port.
- Test hook: `f` restarts the idle count with 3 s, 6 s and 10 s and makes the timer wake come after 60 s. `u` makes power act unplugged. Both sit in RTC memory (`RTC_DATA_ATTR`), so they last through deep sleep and the timer wake, and a reset (`--reset`) clears them, checked by `power-sleep`. `[state]` ends in `power=<awake|dim|off> usb=<0|1> usb_ma=<N> bat_ma=<N>`, the last two read from the AXP192.
- Measured on USB with the battery full (`bat_ma=0` throughout), about one `[state]` a second from a fresh boot, on the pet screen at 60 % brightness: the AXP192 saw a median of 52.5 mA awake (45 to 68, n = 32), 36 mA dim (33 to 59, n = 31), and 31 mA off (29 to 50, n = 33). The meter takes instant samples, so the spread follows the canvas pushes and the beeps. Off still costs about 31 mA, which is the ESP32 running its loop at 240 MHz with the panel and backlight off, so the 4 minutes between off and sleep cost about 2 mAh on battery (inferred). Deep sleep's current can't be read: the ESP32 that reads the meter is asleep. Evidence: `.claude/verify-evidence/power-draw-20261213-230847.log` and `power_draw.py` beside it (local).
- Free heap with Settings open: 228 KB before M6, 226 KB after. Flash use grew 13.7 KB (548,339 to 561,995 B, 43 % of the app slot), mostly ESP-IDF's sleep code, and static RAM 296 B.
- Needs a person: button A waking the Stick from deep sleep (the hook can't drive GPIO 37), the look of dim and off and the dark timer wake, the beep, and a night's battery drain.

### 7. Evolution and jingles

**Notes from 7.**

- Evolution is the `GROWTH` table in `pet.cpp`, one row per step: `{from, minimum age, most care mistakes, to, form}`. After each minute the first row that matches wins. An Egg hatches at 5 minutes, then the pet is a Child at 1 day, a Teen at 3, an Adult at 6, and an Elder at 14. The design's `spriteId` is `Form`, a second field in `PetState`: Egg, Baby, Child, Teen, Golden, Tabby, Scruffy, Elder. The stage says what the pet can do and the form what it looks like, since the stage alone can't tell the three adults apart. An Elder stays an Elder.
- The adult forms. § 8 gave no counts, so a calibration run of `pet.cpp` simulated owners. One who visits every 7 hours or less makes 0 to 6 care mistakes by day 6. Four visits a day with a 9-hour night make 46 to 52, and three a day make 130. So 24 or fewer is Golden, 25 to 72 Tabby, and more Scruffy. Native tests raise a pet for 6 days with visits every 3, 7.5, and 9 hours, and get each form in turn.
- An Egg only ages. Nothing decays, it never poops or counts neglect, it refuses every action, and it needs no care. It hatches with `petNew()`'s stats, so the Baby starts where M4 tuned it.
- **The pet never dies.** The operator asked for it: "dont make the pet die at all just at poor health when neglected." This milestone's first build made a pet Gone after 12 hours of neglect in a row, and the operator's pet died that way, in the boot's catch-up after 18 hours away. Poor health is the `sick` flag M4 already had: the Medicine cue lights, the pet won't play, Stats reads Sick, and Medicine cures it. The rule: every 15 minutes of neglect in a row (a stat at 0, or 3+ poops) is a care mistake, as before. It makes the pet sick when the pet is dirty, as before, or once the neglect has lasted 12 hours (`NEGLECT_SICK_MINUTES`), whatever the need. So a pet that is only hungry, bored, or tired falls sick where it used to die. It falls sick again every 15 minutes while the neglect goes on, so Medicine alone doesn't end it. Care that meets the need ends the streak. Care mistakes still pick the adult form, so neglect shows on the adult for good. This is the smallest rule that keeps neglect visibly bad and always recoverable. It adds no state, so the save stays version 2.
- `neglectMinutes` counts the streak (2 bytes, it was 1) and stops at 12 hours: past it, each 15-minute mark sets it back to 720. It can't wrap, and the mistakes keep coming every 15 minutes. A `static_assert` keeps 12 hours a multiple of 15, and a native test counts the mistakes of a pet left alone for two months, longer than 16 bits of minutes.
- No old age. The Elder row to Gone at 21 days is deleted. A `static_assert` checks that every `GROWTH` row moves to a later stage, so `petGrowUp()` (below) always ends.
- Catch-up equals live play. § 10 promises it and the native tests check it, so a week away runs the same neglect rules: a hatchling left alone a week comes back a Scruffy Adult, sick, with every stat at 0 and 4 poops. One visit (Medicine, Clean, Play, Feed, Sleep) leaves it well. The 7-day cap still bounds the boot's work.
- A Gone save loads alive. The first build saved a dead pet as stage 6 and form 8, and the operator's Stick holds one. `decodeSave()` reads stage 6 as a pet to bring back: it sets the Egg and calls `petGrowUp()`, which walks `GROWTH` to the stage and form that the pet's age and care mistakes reach. Every other value stays, `lastTickEpoch` too, so the boot catches the pet up on the time since it died, and it wakes sick and hungry. The stage is exact up to Teen, which age alone decides. An Adult's form comes from its mistakes at death, which can be more than it had at 6 days. Stage and Form only lost their last value, so the save layout and version didn't change.
- Deleted with death: the `Gone` stage and form, the ghost palette, the "A: start over" line and `petStartOver()`, and the Death jingle.
- Save version 2, 33 bytes. It adds `form` after `stage`, and `neglectMinutes` takes 2 bytes. `eachField()` in `save_format.cpp` lists the fields once for a given version, so encoding, decoding, and the version 1 layout share one list. A version 1 save (M5, M6) still loads with every value kept and the form of its stage. It is written as version 2 at the next save, and the boot prints `Pet: save v1 read as v2`. The operator's pet moved over this way. M6 firmware reads a version 2 save as "no save", so going back to it starts a new pet.
- When the stage changes, `main` prints `Stage: <was> -> <now>, form <form>`, plays the stage's jingle, and saves (`Saved: stage`). Hatching plays Hatch. Child, Teen, Adult, and Elder play Evolve. Growth while the Stick was off plays at the boot, except on a dark timer wake.
- Sound. `sound` has one voice: a new melody or tone replaces the one playing. `soundUpdate()` runs every loop right after `M5.update()` and starts the next note when one ends. `M5.Speaker.tone()` hands the note to the speaker's own task, so nothing waits. `soundTone()` plays a one-note melody. Every beep in the code goes through `sound`, the only file that uses the speaker, and `settings` sets the volume through `soundVolume()`. M6's care beep is `jingle::Care`, the same 2400 Hz for 300 ms. Each bar action has a short jingle in place of M3's single tone. The "sound clips" in the README's old status row (`playRaw`) were not built.
- Looks. Each form is a sprite, a palette, and a scale (`LOOKS` in `pet_screen.cpp`). The egg is 16×20 drawn ×4. The kitten is drawn ×2 as a Baby, ×3 as a Child, and ×4 from Teen on. The three adults and the Elder recolor the kitten with a palette each instead of new art. Every form stands on the grown kitten's feet line, so the cues, poops, and bar never move, and a `static_assert` checks that each one fits. The Stats screen's Stage row reads "Adult (Tabby)" when the form isn't the stage's name.
- The jingle doesn't stall the loop. `[state]` gained `bob_ms` and `loop_ms`, the longest gap between two bobs and between two loops since the last `[state]`. In the `grow-and-neglect` recipe (`grow-and-die` at b5ed900, which also checked the Death jingle), `[state]` during the Evolve jingle (`sound=1`) and after it shows `bob_ms` between 500 and 530 (the bob is every 500 ms, checked each 10 ms loop) and `loop_ms` about 34 (a canvas push), the same as with no jingle.
- Test hook: `m` ticks one minute, to hatch an egg (`nmmmmm`) and to land on a birthday. Recipes that need a known pet now start with `n` and five `m`. New recipes: `egg`, `grow-and-neglect` (a Child left alone a day: no `Stage:` line, `sick=1`), and `neglect-recovers` (one visit: `sick=0`, still well an hour later).
- Native tests: 71 (`test_pet` 32 to 45, `test_save` 7 to 11, `test_idle` 12, `test_calendar` 3). At b5ed900 a throwaway script planted 15 bugs in `pet.cpp` and `save_format.cpp`, one at a time: wrong hatch time, wrong cut-offs, rows out of order, an egg that lives or takes care, a refused or misread version 1 save, and more. Every one failed at least one test.
- The never-dies rule replaced the tests of death, Gone, and start over. The new ones check that a pet left alone a week (in one catch-up, or minute by minute) ends sick, not dead, and one visit brings it back. They also check that 12 hours of hunger alone make it sick, that Medicine alone lasts 15 minutes, that care starts the 12 hours again, that an Elder stays an Elder, and that a Gone save loads alive. Invariant 3 is now "one visit of care brings any pet back to health", over the same random sequences. The script planted 12 more bugs: no sickness at 12 hours, sick only once, 11 hours, a streak that care doesn't end, an uncapped streak, Medicine refused after long neglect, an Elder that changes stage, a cap off the 15-minute beat, and a Gone save refused, loaded as an egg, loaded as a new pet, or grown with no care mistakes. Ten failed a test, and two don't compile.
- Free heap with Settings open: 226 KB before M7 and after. Flash use grew 2.1 KB (561,995 to 564,139 B, 43 % of the app slot), and static RAM 32 B.
- Needs a person: hearing the jingles (hatch, evolve, care, and each action) and seeing each form and Stats' "Adult (form)". Also whether the adult cut-offs and 12 hours to sickness feel right.

### 8. Wi-Fi companion app

**Notes from 8.**

- `net` (`src/net.cpp`) owns the radio and the web server. As § 12 decided, it is the built-in synchronous `WebServer`: `netUpdate()` calls `handleClient()` each loop, which answers at most one request. There is no async server and no extra task, so `PetState` keeps one writer. The rules a test can reach (the POST body parser, the action queue, the answers, the pet as JSON) are plain C++ in `web_api.cpp`, with 11 native tests in `test/test_web/`.
- The radio starts through ESP-IDF calls, not Arduino's `WiFi.softAP()`. That call starts the driver's default open access point and sets the password after it. `net` sets the WPA2 config first and then starts the radio, so the Stick never beacons as an open network. Off is `esp_wifi_stop()` and `esp_wifi_deinit()`: the radio is off and its memory comes back.
- The access point is `Tamagotchi-XXXX`, from the last two bytes of the soft-AP MAC, WPA2-PSK with CCMP, channel 1, at most 4 devices, at 192.168.4.1. Its password is 10 characters from 32 (no l, o, 0 or 1), about 50 bits. The Stick draws it once, with the radio running so the hardware RNG is truly random, keeps it in NVS `tama/wifipass`, and shows it in Settings while Wi-Fi is on. A password from the MAC would be guessable, since the BSSID is the MAC. It is never in the repo. Only the test build prints it on serial, for `web_check.py`, and `drive.py` masks it in every transcript.
- **The page is built into `firmware.bin`, not LittleFS** (`board_build.embed_files` of `data/index.html` and `data/app.js`). One upload carries everything: there is no `uploadfs` step to forget and no filesystem to mount, and CI builds the one image the Stick needs.
- **The partition table changed** to `min_spiffs.csv` (§ 5), because the firmware grew from 564 KB to 1,222 KB. Checked on the Stick: M7 (default table) uploaded over M8, M8 over M7, then both again with M8's Wi-Fi keys in NVS. Every boot read the same pet (stage, age, care mistakes, last tick) and the same brightness and volume. M7 ignores the Wi-Fi keys, and Wi-Fi came back on when M8 returned. Going back to M7 later is safe for the save. Evidence: `.claude/verify-evidence/partition-proof-20261214-194621.log` (local).
- `GET /api/pet` returns the pet fields of `[state]` under the same names (`stage`, `form`, `full`, `happy`, `hyg`, `energy`, `poops`, `asleep`, `sick`, `age`, `mistakes`, `last`), and `can`, the actions `petApply()` takes now, tried on a copy of the pet. `POST /api/action` takes exactly `{"action":"<key>"}`, with `feed`, `snack`, `play`, `clean`, `sleep`, `wake` or `medicine` for the key, and whitespace between tokens. It answers 202 (queued), 400 (anything else), 413 (over 64 bytes) or 503 (the 4-slot queue is full). Other paths get 404 and wrong methods 405. Every body goes through a raw handler that keeps only its first 64 bytes, so a long body never sits in the heap. One gap: a multipart body skips that handler. The library's form parser keeps its fields in the heap, so someone on the Stick's WPA2 network could run the heap low with one. Not tried on the Stick.
- A web action is a button press. `main` takes one queued action a loop and calls `petAct()`, the function A on the bar calls: `petApply()`, the action's jingle, a hop, `Action: <name>`, and the save. An egg and a sleeping pet refuse it the same way. Snack has no bar item, and the page can send it.
- **Power.** A phone joined to the Stick's Wi-Fi keeps it out of deep sleep, as USB does, and the screen still dims and turns off. With none joined, idle on battery ends in deep sleep as before: `main` stops the radio, then sleeps. The setting stays on, so each wake starts the access point again, the hourly timer wake included (about 0.3 s of radio before it sleeps again). Measured on USB: Wi-Fi on adds about 55 mA (`usb_ma` 145 to 200, with the battery charging at 93 mA throughout). Inferred: with a phone joined on battery, the 120 mAh cell lasts roughly an hour. While a phone is joined, the hourly care beep doesn't run, since only the sleep's timer wake checks.
- Only Settings shows that Wi-Fi is on: its Wi-Fi item reads On, and the info rows show the name, password, address, and how many devices joined, in place of charging, date, uptime, and chip. The pet screen shows nothing.
- Timing. Starting the access point holds the loop that does it for 250 to 340 ms, about 200 ms of it configuring the driver (`net-steps-m8-20261214-013454.log`, a step-by-step probe). That loop is the A press in Settings, where nothing animates, or `setup()` at boot. The loops after it are back to about 34 ms. On the pet screen with Wi-Fi on, `bob_ms` stays 501 to 510 and `loop_ms` 34 to 42, through a web action's jingle (`web-action`) and while a client polls `/api/pet` twice a second and posts Feed and Play (`web_check.py`).
- Free heap with Wi-Fi off: 200 KB on the pet screen, 187 KB with Settings open. With Wi-Fi on: 135 KB when it starts at boot, 121 KB when it is turned on from Settings, on either screen. A joined laptop and its requests take 5 to 12 KB more (109 to 117 KB). The lowest seen since a boot was 99,440 B (`heap_min=`, a laptop joined and `web_check.py`'s bad requests running), 39 KB above the 60 KB floor. The first start keeps about 19 KB for good (the network stack and its event loop stay set up). After that, three on and off cycles returned the heap to within 4 bytes.
- NTP was skipped. As its own access point the Stick never reaches the internet, and joining a home network instead would mean keeping that network's password on the Stick. Set clock stays the way to set the time.
- Flash use grew 657.8 KB (563,931 to 1,221,747 B, 62 % of the new 1.875 MB slot), and static RAM 26.7 KB (30,060 to 56,788 B).
- Test hook: `w` posts `{"action":"feed"}` through the POST handler, without the radio. `[state]` gained `wifi=`, `ip=`, `sta=`, `heap=`, and `heap_min=`. New recipes: `wifi-toggle`, `wifi-sleep`, and `web-action`. The HTTP side has its own script, `web_check.py`, since it needs the Mac on the Stick's network.
- Needs a person: the page on a phone (its layout, stats that match the Stick, the buttons), the Settings rows with Wi-Fi on, and whether the pet screen should show that Wi-Fi is on.

### The test hook

**The test hook grows with the design.** In the `m5stick-c-test` build, `?` prints the pet stats as well, and `t` calls `petTick(pet, 60)`. Testing a day of decay takes seconds, and it runs the same code path as real time. Both are built (M4). M5 added `n`, a new pet as at a first boot, so recipes don't depend on the saved pet, and `[state]` fields `epoch=`, `clock=rtc|millis`, `last=` (the pet's last tick), and `board=`. `regress.py` copies the NVS before its recipes and writes it back after, so the user's pet returns. M6 added `f` (power's timers in seconds) and `u` (act unplugged), and `[state]` fields `power=`, `usb=`, `usb_ma=`, and `bat_ma=`. M7 added `m` (`petTick(pet, 1)`, to hatch an egg and land on a birthday), and `[state]` fields `form=`, `sound=` (a melody playing), `bob_ms=`, and `loop_ms=`. M8 added `w` (a web Feed through the POST handler), and `[state]` fields `wifi=`, `ip=`, `sta=` (devices joined), `heap=`, and `heap_min=`. 9a added `s` (a screenshot, which `tools/shot.py` turns into a PNG), and `[state]` fields `scene=` and `fps=` (canvas pushes in the last second). 10a added `h` (a home setup through the setup handler), `wifi=off|local|online`, and `clock=ntp`.


## Plan for milestones 9 and 10

Six pull requests in two independent chains. Each one is one change with its own evidence. Nothing here is built yet. Every PR waits for the operator's review before it merges, because each one changes what you see or do.

```mermaid
flowchart LR
    M8["M8, PR 9"] --> A9["9a screenshot hook"] --> B9["9b scene engine + Feed"] --> C9["9c the other scenes"]
    M8 --> A10["10a Wi-Fi modes, setup, clock"] --> B10["10b MQTT link"] --> C10["10c the page online"]

    classDef done fill:#166534,stroke:#4ade80,color:#fff
    classDef later fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class M8 done
    class A9,B9,C9,A10,B10,C10 later
```

The two chains branch from M8 and touch different files, except for small edits to `main.cpp` and `[state]`. Either chain can go first. Once PRs #8 and #9 merge, both chains branch from `main`.

**Before 10b, you set up the broker.** Create a free EMQX Cloud Serverless deployment and the `stick` and `phone` credentials. Put the `phone` credential in `.claude/online.env` (git-ignored), so the check scripts can publish and subscribe. You type your home Wi-Fi password into the Stick's setup page yourself. It never goes into a file or a chat.

### 9a. Screenshot hook (no visible change)

- [x] Depends on: M8.
- [x] Edits: `src/input.cpp`, `src/display.cpp` (dump the canvas), `src/main.cpp` (`scene=` and `fps=` in `[state]`), new `tools/shot.py`, the `verify-tamagotchi` skill.
- [x] Builds: the `s` hook and `tools/shot.py`, which turns a dump into a PNG. Test build only.
- [x] You see: no change on the Stick.
- [x] Unit: `tools/shot.py --self-test` round-trips a known image through the encoder and decoder.
- [x] Live: on a fresh `nmmmmm` pet, `s` gives a 135×240 PNG. The pixel at each eye's center has palette color 7, and the background has `BG`. All 23 regress recipes pass.
- [x] Perf: a shot takes under 3 s over serial. `loop_ms` stays under 60 outside the shot. The normal build's size doesn't change.

**Notes from 9a.**

- The dump. A run is 3 bytes: its length minus 1, then its RGB565 color, high byte first. 3 bytes are 4 base64 characters, so each line of 30 runs (120 characters) decodes on its own. The CRC is the ROM's `esp_rom_crc32_le()`, the same CRC-32 as zlib's, over the canvas bytes as stored, which are big-endian RGB565. The docstring of `tools/shot.py` is the format. drive.py's new `shot:<path.png>` step sends `s`, checks the dump, and saves the PNG.
- Where the code differs from the plan. `src/input.cpp` prints the shot itself, right after `[hook] s`. It sets no `InputEvents` field for `main`, because a new field would grow the struct in the normal build too. The three screens now push through `displayPush()`, which the test build times for `fps=` and for the shot's `t=`. `t=` is the `millis()` of the frame's push, not a time into a scene, so 9b subtracts the scene's start. The two new `[state]` fields sit inside `#ifdef TAMA_TEST_HOOK`, since the normal build compiles `printState()` even though it never prints.
- The normal build is the same size. `pio run -e m5stick-c` at dd60178 and at this branch both report flash 1,221,747 B and RAM 56,788 B. `xtensa-esp32-elf-nm -S` lists every symbol at the same size. The two `firmware.bin` files differ only in the ELF's SHA-256 inside the app descriptor and in the image's checksum and hash at the end. At first GCC outlined `displayPush()` and the build shrank 44 B, so the normal build's `displayPush()` is `[[gnu::always_inline]]`. `tools/check-firmware.sh m5stick-c` finds no `[hook]` string. The test build is 1,222,639 B of flash and 57,044 B of RAM.
- Unit. `python3 tools/shot.py --self-test` passes. Its known image has single-pixel runs, a black and white checkerboard, a run of exactly 256 pixels, and one of 257. It decodes the dump raw, inside drive.py's log prefixes, and between noise lines. A flipped color bit fails on the CRC, a missing line on the pixel count, and a stray line on base64. It reads its own PNG back with zlib. `pio test -e native` passes 82 of 82.
- Live. `regress.py --only shot-pet` (`regress-20261216-222205.log`) passed. The fresh Baby's shot took 0.31 s from `s` to `[shot end]`, 27 lines. The kitten's box is 64 x 80 at (35, 116), and both eye centers read `0x1882`. The PNG shows the orange Baby on the night-blue background, checked by eye.
- Perf. The shot's own loop took 260 ms, the `loop_ms=` of the `[state]` read right after it. One second later `loop_ms=34`, and the idle pet screen shows `fps=2`. A shot's time follows its size, at about 11.5 KB a second over serial. The operator's Teen on the pet screen, with five need cues and four poops, took 0.68 s (62 lines). Settings, mostly text, took 1.33 s (123 lines). Both are in `shot-heavy-20261216-222302.log`.
- That Settings shot showed the Wi-Fi password in its pixels, and drive.py masks the password only in text. The PNG and its dump lines were deleted, and the verify skill now warns about it.
- Regress. All 24 lines pass at 9202fac (`regress-20261216-225651.log`): the 22 recipes with the new `shot-pet`, then `restore` and `restore-pet`, which reads "the user's pet, 13 min older". In that run `shot-pet` took 0.30 s, with `loop_ms` 34 before the shot, 260 across it, and 34 a second after. An earlier run at the same commit was stopped by hand during the power recipes. Its NVS copy was written back with esptool (hash verified) before the run above started.
- NVS. The run's start copy has sha1 `d07722f9adce14f7a79ec0e2a83b4ce1d59f829a`. The partition read back after the run has sha1 `15cda3cc67270c76eec0481749458fc0340010f4`. They differ because `restore-pet` boots the Stick after the write-back, and that boot saves the pet caught up 13 minutes. NVS writes the new entry to a fresh slot, so 5,916 bytes differ from offset 0x2000 on. `restore-pet` checks the content: the settings are equal, the stage is the same, and the last tick moved exactly 60 s for each minute lived.

### 9b. Scene engine and the Feed scene

- [x] Depends on: 9a.
- [x] Edits: new `include/anim.h` and `src/anim.cpp`, `src/screens/pet_screen.cpp`, `include/sprites.h` (the fish, the bones, the heart, `PROP_PALETTE`, and the face overrides), `src/main.cpp` (hold web actions during a scene), new `test/test_anim/`, `platformio.ini` (native filter), a new recipe `scene-feed`.
- [x] Builds: `sceneAt()` and the Feed scene. The other actions keep today's hop.
- [x] You see: Feed drops a fish that the kitten eats, as in the storyboard.
- [x] Unit: the fish is at the mouth anchor at 550 ms. The scene ends at 1500 ms, and `sceneAt()` holds the last pose after it. Fall makes the fish move further in each step. The fish fits on screen for every form's anchors. A scene never shows more than 4 props.
- [x] Live: `w` gives `Action: Feed` and `[state] scene=feed`. Shots at about 300 ms and 900 ms show the fish's blue within 4 px of where `sceneAt()` puts it for that time. After 1.6 s, `scene=none` and the bob is back. A second `w` during the scene waits and plays when the first scene ends. Regress passes.
- [x] Perf: baseline first, `fps` on the idle pet screen at M8 (about 2). During the scene, `fps` is at least 20 and `loop_ms` at most 60. Flash grows less than 15 KB.
- [ ] Review: the operator watches Feed on the Stick for each kitten size (Baby, Child, Teen).

**Notes from 9b.**

- The shape. `include/anim.h` and `src/anim.cpp` are plain C++, in the native build. A scene is a table of tracks (a prop, an anchor, a time span, and keys) and beats (a face and a lift). `actionScene()` reads a table of `const Scene*` in Action order, with `nullptr` for the actions that still hop, so 9c adds rows. `sceneAt()` is pure: a track shows while `fromMs <= t < toMs`, each key's ease shapes the segment that arrives at it, the latest beat gives the face and `dy`, and from `t = ms` on it holds the pose at `ms - 1`. A `static_assert` over the table checks that no scene shows more than 4 props at any ms.
- Where the code differs from the plan. The enums hold only what Feed uses (props Fish, FishBitten, Bones, Heart; faces Normal, MouthOpen, Happy; anchors Mouth, Head, Floor), and `Beat` has no `dx` or `dim`. 9c adds each with the scene that needs it. Happy is two arcs, because the storyboard's flat line is the blink, which is § 13's Shut face. The fish starts on screen, not above it, so its box is on screen whenever it shows: it falls 106 px, from y=10 for a Teen and y=50 for a Baby. `SCREEN_W` and `PET_BOTTOM` moved to `anim.h`, so `kittenAnchors()` and `pet_screen` share one layout.
- Feed, 1500 ms. The fish falls into the open mouth by 550 ms (Fall), the bitten fish sits at the corner of the mouth from 650 to 999 ms while the kitten chews, the bones drop beside its feet from 1050 ms, and from 1100 ms it hops 12 px with happy eyes and a heart rising (Settle). The props are 13x7 or smaller, drawn x3 from one `PROP_PALETTE`. The fish's blue, `0x447B`, is in no other palette, so a shot can find it. Faces are lists of pixels drawn over the sprite, and a scene has no blink.
- One scene at a time. A scene plays only on the pet screen. While it plays the screen redraws every loop, the bob and the blink wait, short presses of A, B and PWR are dropped (their `[hook]` echo still prints), and `main` leaves web actions in the queue. Hold A opens Settings and ends the scene. At the end the bob's clock restarts, so `bob_ms` doesn't count the pause.
- Test hook. `[state]` reads `scene=feed` while a scene plays. A shot of a scene frame adds `at=<ms into the scene> props=<prop>:<x>,<y>/...` to its header, recorded when the frame was drawn, so a check compares the pixels with `sceneAt()` without a copy of it in Python. `tools/shot.py` reads both fields.
- Unit. `pio test -e native` passes 87 of 87 (5 new in `test_anim`): the fish is at each form's mouth at 550 ms, Feed is 1500 ms and holds its last pose up to `UINT32_MAX`, each of five equal steps of the fall is longer than the last, every prop's box stays on screen at every ms for every form, and no scene shows more than 4 props. Six planted bugs each failed their own test.
- Live. `regress.py` at 2ae83e4 passes all 25 lines (`regress-20261217-001545.log`), with the new `scene-feed`. In it, `w` printed `Action: Feed` and `scene=feed`. The shots 348 and 876 ms in show the fish's and the bitten fish's blue centered exactly where `props=` put them (0 px off). 1.6 s after `w`, `scene=none` and `bob_ms=505`. A second `w` 0.3 s into a scene played 1.50 s after the first. `act()`, `save-triggers` and `web-action` now wait out the scene before the next press. A shot lands 70 to 100 ms after its aim, so the recipe aims the second at 820 ms, inside the bitten fish's 650 to 999.
- Perf. Idle `fps=2`, as in 9a. During the scene `fps=38` and `loop_ms` 34 and 50. The normal build grew 1,828 B of flash (1,221,747 to 1,223,575 B) and 8 B of RAM (56,788 to 56,796 B). The test build is 1,224,783 B and 57,204 B. `tools/check-firmware.sh m5stick-c` finds no `[hook]` string.
- Frames for the review, from the Stick: a Baby 348 and 876 ms in, a Child 640 ms in and a Teen 614 ms in (`scene-feed-*-20261217-0016*.png`, local). They match the storyboard. Motion, the fall's feel, and the Eat jingle with the scene need the operator's eye.
- NVS. The run's start copy has sha1 `a9382f21bb2130446916e473f6702d75caeea7ab`, and the partition read back after it `5e5ea78ad33ab3d28f695e078e26fbdc404dbd09`. They differ for the reason in 9a's notes: `restore-pet` boots after the write-back, and that boot saves the pet caught up 14 minutes. `restore-pet` checked the content.

### 9c. The other scenes

- [x] Depends on: 9b.
- [x] Edits: `src/anim.cpp` (the `SCENES` rows), `include/sprites.h` (the props), `test/test_anim/`, recipes `scene-play`, `scene-clean`, `scene-sleep`, `scene-medicine`, and `scene-refused`.
- [x] Builds: the Snack, Play, Clean, Sleep, Wake, Medicine, and Refused scenes from the § 13 table.
- [x] You see: every action plays its scene.
- [x] Unit: one test per scene for the moment the storyboard promises. The ball is above the head anchor at 600 ms, the sponge crosses the kitten by 1000 ms, and Sleep's `dim` reaches 3 by 900 ms.
- [x] Live: a recipe per scene drives the action and takes two shots, each matched with `sceneAt()`. The Refused recipe feeds a sleeping pet. Regress passes.
- [x] Perf: at least 20 `fps` in every scene. Flash grows less than 25 KB over 9b.
- [ ] Review: the operator watches every scene on the Stick and hears each jingle with it.

**Notes from 9c.**

- The rows. Snack, Play, Clean, Sleep, Wake, Medicine and Refused join Feed in `src/anim.cpp`, with 11 new props in `include/sprites.h` (cookie, ball, sparkle, bubble, sponge, moon, Zz, sun, pill, plus, cross), each 13x7 or smaller, odd-sized, from the one `PROP_PALETTE`. Each scene's key prop has a color no other sprite uses, centered on its sprite, so a shot finds it.
- Where the code differs from the plan. The enums gained what the scenes use: `Anchor::Screen` (the moon and the sun), faces `Sour` and `Shut`, `Beat::dx` and `Beat::dim`, and props `Zz` and `Plus`, which § 13's list lacked. Shut lists no pixels: `pet_screen` draws it as the blink's closed eyes. `dim` defaults to `DIM_REST`, the pet's own light, so only Sleep and Wake step the background (`BG_DIM`, four steps from `BG` to `BG_ASLEEP`), and a sleeping pet that refuses stays dark. With every action a scene, `actionScene()` returns a reference and the actions no longer hop (A's short press still does). Refused is `REFUSED`, outside the Action table. An Egg only buzzes, since its sprite has no head to shake. Clean's poops vanish at once, because the stats change first and the scene can't know how many there were. Snack has no recipe: only the page's POST sends it, and the hook's `w` sends Feed.
- From the 9b review. Feed's bones landed over the first poops (y 209). `PROP_FLOOR` (202, the bar's top) in `anim.h` now bounds every prop, a `static_assert` in `pet_screen` ties it to the bar and the poop row, and `test_anim` checks every prop box for every scene and form. The bones now land at y 197, and Play's ball starts higher. A web action that starts a scene while the bar is shown leaves the bar up, and nothing overlaps it. The shown bar covers the poop row, as before 9c.
- The web queue. It holds 4 and drains one a scene. The page taps at most about every 0.4 s, so a fast user meets 503 (`busy`). `scene-queue` sent `w` every 0.4 s: `202 202 202 202 202 202 503 503 202 503 503 503`, the first 503 at tap 7. The page shows "The Stick said 503". Any finite queue fills at that rate while a scene lasts over 0.4 s, so the limit is documented in `scenes.md`, not fixed.
- The test build was silent from 10b until 2026-12-17, when the operator asked for sound back: it made every press seem quiet while an agent had the Stick. Both builds now play at the saved volume.
- Unit. `pio test -e native` passes 96 of 96 (14 in `test_anim`, 9 new): each scene's length and held last pose, the cookie and the pill at the mouth at 400 ms, the ball above the head anchor at 600 ms with the kitten jumped, the sponge across the kitten and still by 1000 ms with eyes shut, Sleep's dim stepping 0 to 3 by 900 ms and ending Shut, Wake's 3 to 0 with a squash before the spring, Refused's cross and four turns of the head, and only Sleep and Wake dimming. Nine planted bugs each failed a test.
- Live. `regress.py` at 83d1dd4 passes all 31 lines (`regress-20261217-020546.log`), with the new `scene-play`, `scene-clean`, `scene-sleep`, `scene-medicine`, `scene-refused` and `scene-queue`. Every shot's key color was centered within 1.5 px of `props=` (the moon's crescent is 1.5 px off its sprite's middle, the rest 0). Sleep's and Wake's four shots read dim 1, 3, 2, 0 at their times. The caught ball sat at y 94, above the Baby's head at 116.
- Perf. Every scene drew 38 or 39 `fps` with `loop_ms` 34 or 35 (Refused measured across three queued, 1.3 s in). The normal build grew 1,824 B of flash (1,223,575 to 1,225,399 B) and 0 B of RAM (56,796 B). The test build is 1,226,731 B and 57,204 B.
- NVS. The run's start copy has sha1 `4da52c65be13c1f5180039d47c715259a25c91ad`. `restore-pet` checked the content: the user's pet, 16 min older.

### 10a. Wi-Fi modes, home Wi-Fi setup, and the clock

- [x] Depends on: M8.
- [x] Edits: `include/settings.h` and `src/settings.cpp` (`WifiMode`), `src/screens/settings_screen.cpp`, `src/storage.cpp` (the `wifimode` key, its migration, and the setup keys), `src/net.cpp` (station mode, `POST /api/setup`), `src/web_api.cpp` (the setup body parser), `src/clock.cpp` (NTP), `data/index.html` and `data/app.js` (the setup form), `test/test_web/`, recipes `wifi-modes` and `ntp`. As built, `src/settings.cpp` needed no change, and NTP sits in `src/net.cpp` and `src/main.cpp` (Notes from 10a).
- [x] Builds: Off, Local, and Online. Online joins home Wi-Fi and sets the clock, but has no broker yet. The join and the clock are not yet seen on a real network (below).
- [ ] You see: Settings' Wi-Fi item shows three choices. The local page has a setup form. In Online, Settings shows the home network and its address. Needs a person, and the Online rows need the operator's home Wi-Fi.
- [x] Unit: the setup parser rejects a missing field, a body over 256 bytes, and a Wi-Fi name over 32 bytes. A saved `wifi=1` loads as Local. Each mode change leaves one mode running. Also the time zone math and the clock step.
- [x] Live, with a made-up network: in Local, `web_check.py` posts the setup over real HTTP with `tama-test-nonexistent`. Online fails, retries after 15 s and then 30 s, and never crashes. Off stops the radio and returns the heap. Off and Local work after it. Regress passes (all 23 recipes at 56cd221, in 14 min 49 s).
- [ ] Live, on a real network: Online gives `[state] wifi=online ip=<home address> clock=ntp`, and the epoch is within 2 s of the Mac's clock. Needs the operator's home Wi-Fi.
- [x] Perf: joining blocks no loop for more than 400 ms (55 to 58 ms for the switch, 34 ms around each failed try). `heap_min` stays above 60 KB in Off, Local, and a failing Online (lowest 118,812 B).
- [ ] Perf: with Online joined, `heap_min` stays above 60 KB. Needs the operator's home Wi-Fi.
- [ ] Review: the operator runs setup from a phone.

**Notes from 10a.**

- Measured how: `regress.py` and `web_check.py --join` on the Stick, with the test build of this branch. The Stick never joined a real home Wi-Fi. Setup saved a made-up network, `tama-test-nonexistent`, so Online could only fail. Evidence (local): `.claude/verify-evidence/migration-proof-20261216-231348.log`, `.claude/verify-evidence/regress-20261216-233132.log`, and `.claude/verify-evidence/web-check-20261216-232920.log`.
- **Not yet proven, because it needs the operator's home Wi-Fi:** a real join, NTP setting the clock (`clock=ntp`, within 2 s of the Mac), and the heap while joined. The `ntp` recipe already holds the live check. It runs by itself once a home Wi-Fi other than the test network is saved.
- `WifiMode {Off, Local, Online}` lives in `settings.h`. The Settings item reads Net, because "Wi-Fi" runs into "Online" at text size 2. Each A starts the next mode. `wifiPlan()` in `net.h` says what to stop and what to start, and a native test runs every pair of modes through a fake radio: at most one runs, and asking for the running mode does nothing.
- The migration. `loadSettings()` reads `wifimode` and M8's `wifi`. A saved `wifimode` wins, then `wifi` (1 is Local), then Off. When `wifi` exists, `moveM8WifiKey()` writes `wifimode`, removes `wifi`, and prints `Settings: wifi=1 moved to wifimode=local`. A load cut off halfway finds `wifimode` next time and removes `wifi` again, so it is safe to repeat. Proven on the operator's own NVS, which held M8's `wifi=1`: 10a printed the line and started Local at boot, the next boot printed nothing, and M8 put back read Wi-Fi as off.
- `net` keeps one state for the radio: Off, Local, NoSetup, Joining, Joined, or Waiting. `netMode()` is derived from it, so the mode and the radio can't disagree. Online starts the station the way Local starts its access point: ESP-IDF calls, the config set before `esp_wifi_start()`. Its host name is the Stick's `Tamagotchi-XXXX`.
- Joining never holds the loop. `esp_wifi_connect()` returns at once, and `netUpdate()` checks each pass for an access point and an address. ESP-IDF's event task hands a disconnect reason to the loop through an atomic. A try with no address after 20 s is "no answer". The waits are 15 s, then 30 s, doubling to 10 min. Settings shows the network, the status (`joining`, `joined`, `retry in N s`, `not set up`), then the address or the problem (not found, bad password, no answer).
- Measured with the made-up network: the loop that switches Local to Online took 55 to 58 ms (bar 400). Starting Local still takes 252 to 321 ms, as in M8. Each try failed with "not found" 1.4 to 2.4 s after it began, and the loops around it stayed at 34 ms. The retries came 15.0 s and then 30 s later.
- Heap with the made-up network: 124,128 to 124,176 B while Online fails, and the lowest since boot was 118,812 B, set by Local's start, not Online. Off after Online gave back all but 32 B of a warm Off (165,056 against 165,088). The first radio start since boot keeps about 20 KB for good (185,068 to 165,088 B), as M8 found. The first `wifi-modes` run failed on exactly that, so the recipe now warms the radio before it measures. It also measured the wrong `[state]` for the switch loop: `to_mode()` read and reset `loop_ms` first. It now presses into Online itself.
- The M8 web checks still pass with 10a. With a laptop joined and `web_check.py`'s bad requests running, the lowest heap was 100,432 B (M8 saw 99,440). While a client polled twice a second, `bob_ms` stayed 506 to 509 and `loop_ms` 34 to 50. The first `web_check.py` run failed `web-poll-timing`: the new setup checks run first and took the screen past 30 s idle, so the check's first B only woke the screen. It now wakes the screen first, and the second run passed every check.
- `POST /api/setup` takes a URL-encoded form body with `ssid`, `pass`, `host`, `user`, `key`, and `tz`, each exactly once, in any order. Limits count decoded bytes: the name 1 to 32, the password empty or 8 to 63, the broker host 63, user 32, password 64, and the zone 1 to 47. The zone must look like POSIX: a letter or `<` first, a digit somewhere, and only `A-Za-z0-9+-,.:/<>`. Bodies over 935 bytes get 413 (256 until 11b's review). Unknown or repeated keys, bad `%` escapes, and `%00` get 400 with the field and the error, as `{"error":"too long","field":"ssid"}`. A good form answers `{"saved":true}` and goes to NVS: `homessid`, `homepass`, `mqtthost`, `mqttuser`, `mqttpass`, and `tz`. Serial prints `Setup: saved <name>, tz <zone>` or `Setup: 400 ssid too long`, never a password, in either build. `web_check.py` posts with a made-up password and fails if it shows up anywhere in its transcript.
- The page's form is folded under "Home Wi-Fi setup, for Online". It fills the zone from the browser's IANA zone through a table of 14 POSIX strings, and anyone else types the POSIX string. It checks the same limit before it posts, and clears both passwords once the Stick saved them.
- The clock. `ClockSource {Millis, Rtc, Ntp}` replaced `clockFromRtc()`, and `clockSet()` takes `ClockSetBy {Hand, Ntp}`. When the Stick has an address, `configTzTime()` sets the saved zone and starts SNTP with `pool.ntp.org`. On each sync (the first, then every 3 hours, `CONFIG_LWIP_SNTP_UPDATE_DELAY`), `net` turns `time()` into local time with `localEpoch()` in `calendar.h`. `main` calls `setClock()`, which moves the pet's last tick by the same step (`petClockMoved()` in `pet.cpp`, so a native test reaches it) and writes the RTC. It prints `Clock: ntp <date> <time>, step +N s`. Native tests check the zone math in PST8PDT on both sides of each 2026 change, Japan, India's half hour, Sydney, and UTC, and that a step of 3 days or -2 hours ages the pet by nothing.
- Where the build differs from the plan's Edits line: `src/settings.cpp` needed no change. NTP lives in `net.cpp`, since it needs the network, and `main.cpp`, since `setClock()` is there. `clock.cpp` only learned where the time came from.
- Sleep stops the station too: `main` calls `netSet(WifiMode::Off)` before deep sleep, and the `wifi-modes` recipe checks `Wi-Fi: off` before `Power: sleep`. A timer wake in Online starts a join that the next sleep stops. 10b's check-in will use that wake.
- Test hook: `h` posts the made-up network's form through the setup handler. `[state]` gives `wifi=off|local|online` and `clock=ntp`. New recipes: `wifi-modes` and `ntp`. `web_check.py` adds `web-setup` (5 bad forms, GET 405, one good form), `online-fails-safely`, and `setup-password-not-on-serial`.
- Native tests: 94, up from 82 (`test_web` 11 to 21, `test_pet` 45 to 46, `test_calendar` 3 to 4). Five planted bugs each failed a test: a missing field let through, no 413, a mode plan that leaves the old mode running (two ways), and a clock step the pet lives through.
- Flash use grew 15,924 B (1,221,747 to 1,237,671 B, 63.0 % of the app slot), and static RAM 376 B (56,788 to 57,164 B).
- The operator's pet. Before any flash, the NVS was copied once and kept read-only. Its sha1 is `11aebf17f2c6bf5b05b415e7cbcc262946dae78f`. Each time this work put it back, the last time with the normal build flashed, a read before any boot gave the same sha1. `regress.py` and `web_check.py` restore the copy they take at their own start, and each of their read-backs matched that copy.
- Needs a person: setup from a phone, the Settings rows in each mode, and the real join, NTP, and joined heap on the operator's home Wi-Fi.

### 10b. The MQTT link

- [x] Depends on: 10a, and the broker from the step above. The broker is EMQX Cloud Serverless, since HiveMQ Cloud Serverless was retired.
- [x] Edits: `src/net.cpp` (the client, the topics, and the reconnect backoff), `include/net.h`, `src/main.cpp` (the check-in on a timer wake), `src/web_api.cpp` (`at` in the state JSON), `platformio.ini` (`PubSubClient`), the DigiCert Global Root G2 certificate (`include/broker_ca.h`), `test/test_web/`, new `online_check.py` in the skill. Also `src/storage.cpp` (the id's key) and `src/input.cpp` (the hook's `q`).
- [x] First, a throwaway spike against the real broker. Done from the Mac instead of the Stick, which has no home Wi-Fi yet: TLS on 8883 and WSS on 8084 (`/mqtt`) work with both logins, a wrong password is refused, a retained state reaches a new subscriber, and a QoS 1 action sent while a persistent session is away arrives on reconnect. The chain ends at DigiCert Global Root G2, not ISRG Root X1. The retained inbox fallback is not needed so far. A session held through a full hour of sleep is not yet seen.
- [x] Builds: the state topic, the action topic, the online topic, and the hourly check-in.
- [ ] You see: nothing new on the Stick. A broker client sees the pet. Needs the operator's home Wi-Fi.
- [x] Unit: the topic names come from the id. The state JSON is `GET /api/pet` plus `at`. An action payload goes through the POST parser, and another topic queues nothing. The backoff is 15 s doubling to 10 min.
- [x] Live, offline: `q` feeds through the MQTT handler, Online with no network keeps `mqtt=off`, and a timer wake in Online sleeps again 2.4 to 2.5 s after `Wake: timer`. Regress passes (Notes from 10b).
- [x] Live, broker from the Mac: `online_check.py` passes all 7 checks.
- [ ] Live, on the Stick: `online_check.py --stick` subscribes to `tama/<id>/state` and reads the same stats as `[state]`. It publishes `{"action":"feed"}`, and the Stick prints `Action: Feed`. A malformed payload logs and changes nothing. With `u` and `f`, the Stick sleeps, an action goes out, and the timer wake applies it. `online` reads `0` within 90 s of a reset. Needs the operator's home Wi-Fi.
- [ ] Perf: `heap_min` above 60 KB while connected. A timer-wake check-in is awake for at most 8 s, measured from `Wake: timer` to `Power: sleep`. The loop stall of a reconnect is measured and reported, and more than 3 s fails. Needs the operator's home Wi-Fi.
- [x] Perf: flash stays under 75 % of the app slot (67.8 %).

**Notes from 10b.**

- Measured how: `regress.py`, `web_check.py --join`, and `online_check.py` with the test build of this branch, and `pio run` for sizes. The Stick has no home Wi-Fi saved, so it never reached the broker. Evidence (local): `.claude/verify-evidence/regress-20261217-013903.log`, `.claude/verify-evidence/web-check-20261217-015732.log`, and `.claude/verify-evidence/online-check-20261217-020039.log`.
- **Not yet proven, because it needs the operator's home Wi-Fi:** the Stick's own TLS connect, its heap while connected, the loop stall of a connect, a live action and state, a real check-in, and `online` reading 0 after a reset. `online_check.py --stick` holds every one of those checks. It runs once setup has saved the home Wi-Fi and the broker, and Net is on Online.
- The broker moved to EMQX Cloud Serverless, because HiveMQ Cloud Serverless was retired. From this Mac, `online_check.py` passed all 7 broker checks. The chain is `*.aka.eu-central-1.emqxsl.com`, then DigiCert Encryption Everywhere DV TLS CA - G2, then DigiCert Global Root G2. A handshake trusting only that root works, and one trusting only ISRG Root X1 fails. The `stick` login works on TLS 8883, the `phone` login on WSS 8084 `/mqtt`, and a wrong password is refused. A retained state reaches a new subscriber. A QoS 1 action sent while a persistent session is away arrives when it connects again. A client that drops its socket gets its Will in 1.2 s, because the broker sees the socket close. A Stick that loses power instead leaves the Will for 1.5 keepalives, 90 s.
- The link is a state machine in `net.cpp` beside the radio's: Off, Waiting, Up. It only runs while Online is joined. `[state]` ends in `mqtt=off|wait|up`. Joined starts it at once, with no wait for NTP, because this framework builds mbedTLS without `CONFIG_MBEDTLS_HAVE_TIME_DATE`, so the certificate's dates are never checked (read from the framework's sdkconfig, not seen live). That settles the open question of whether TLS needs the clock.
- A connect opens TLS with the root, then MQTT 3.1.1 as `tama-<id>` with a persistent session, keepalive 60 s, and a Will of retained `0` on `tama/<id>/online`. Then it subscribes to `tama/<id>/action` at QoS 1, publishes retained `1` on online, and publishes the state. The TCP connect, the handshake, and CONNACK are each capped at 3 s. A failed connect waits 15 s, doubling to 10 min, through `retryDelayMs()` in `net.h`, which the Wi-Fi join now uses too. The broker login is read from NVS at each connect and never kept in RAM. Neither build prints the host, the user, or the password.
- The state goes out retained on each change to the pet and at least every 60 s: `petJson()` plus `"at"`, the Stick's clock (`stateJson()` in `web_api.cpp`). An action goes through `mqttAction()`: only `tama/<id>/action` counts, and its payload goes through `postAction()`, with the same 64-byte limit and the same queue as the web. `PubSubClient` reads one message per loop, and main applies one action per loop, so the 4-slot queue can't overflow from the broker. Leaving Online with the link up publishes retained `0` and disconnects, so the page can show "last seen" at once.
- `<id>` is 8 characters from the same 32 as the access point's password, drawn while the radio runs, saved once under `mqttid`. `storage` has one pair, `loadText()` and `saveText()`, for both keys.
- The check-in. A timer wake in Online holds its sleep while `netCheckingIn()` is true: the join or the first connect is under way, the link came up under 1 s ago, a message is still unread, an action is queued, or the state on the broker is old. It gives up as soon as a join or connect fails, and `CHECK_IN_MAX_MS` stops it 7 s after boot whatever happens. Serial prints `Check-in: ended at <ms> ms, wifi <status>, mqtt=<link>`. With the made-up network, each timer wake slept again 2.4 to 2.5 s after `Wake: timer` (bar 8 s), and the check-in ended at 2,704 ms.
- Test hook: `q` hands `{"action":"feed"}` on the action topic to the MQTT message handler. `h` now also saves the made-up broker `broker.invalid`, so the check-in has a broker to wait for. New recipes: `mqtt-action` and `checkin-offline`. New script: `online_check.py`, which needs a venv with `paho-mqtt` (SKILL.md).
- Regress passed all 25 recipes at `dee71d9` in 18 min. `web_check.py --join` passed all 12 of its checks, including `online-fails-safely` and `setup-password-not-on-serial`. Online with the made-up network kept `heap_min` at 115,088 to 115,188 B, and Off after Online gave back all but 32 B, as in 10a.
- Two fixes from the 10a verifier. `drive.py` masks `pass <x>` before it logs anything, so `web_check.py`'s leak grep over the transcript could never catch a password printed after `pass `. `drive.py` now keeps every raw line in memory (`RAW_LINES`), and the check greps those too: "not in 271 raw serial lines". A check fed a fake serial line proved it: the old grep missed the leak and the new one caught it. And the NVS copies in `.claude/verify-evidence/` would hold the home Wi-Fi and broker passwords in plain text. `restore_pet()` now deletes the copy and its read-back after a verified restore, so `regress.py`, `web_check.py`, and `online_check.py --stick` all leave none. The log keeps both sha1s. A failed restore keeps the copy.
- Native tests: 100, up from 94 (`test_web` 21 to 27). Five planted bugs each failed a test: no topic check, a state JSON missing its closing brace, a misspelled action topic, a backoff capped at 16 min, and an action that skipped the queue and the size limit. Two other plants changed nothing a user could see, so no test caught them.
- Flash use grew 96,124 B (1,237,671 to 1,333,795 B, 67.8 % of the app slot, bar 75 %), and static RAM 512 B (57,164 to 57,676 B). The throwaway prototype measured +129,864 B over M8 for TLS, `PubSubClient`, station Wi-Fi, and NTP. 10a already paid 15,924 B for station Wi-Fi and NTP, which leaves about 114 KB for the rest. This build adds 96 KB (inferred: 10a reaches the radio through ESP-IDF calls rather than the `WiFi` class the prototype used).
- The operator's pet. Before any flash, this work copied the NVS (sha1 `f6586cc666e999af8962cae026e9284dddedbe79`). Each script restored its own copy and read it back before any boot with the same sha1: `29e1a201…` and `bb6c1149ba871dd2e4c201afa38fbda670452bba` (regress), and `c6c714567836e3884bc50c157c864f218a83a0b7` (web_check). The pet came back each time, older by the minutes the runs took. The Stick ends on the normal build, and it boots with `Pet: loaded`.

### 10c. The page online

- [x] Depends on: 10b.
- [x] Edits: `data/app.js` (the transport choice, the MQTT transport, and the credential form), `data/index.html`, new `web/mqtt.min.js` (a pinned copy, not in the firmware), new `.github/workflows/pages.yml`, `README.md`. Also new `page_check.py` and `features/online-page.md` in the skill.
- [x] Builds: the GitHub Pages site and the page's MQTT transport, over secure WebSocket on port 8084, path `/mqtt`. The site goes live once you turn Pages on (Settings → Pages → Source: GitHub Actions) and the workflow runs on `main`.
- [ ] You see: `https://joseph5105.github.io/Custom-Tamagotchi/` shows your pet from anywhere, with "online" or "last seen". Needs Pages turned on and the operator's home Wi-Fi.
- [x] Unit: the transport choice picks HTTP on `192.168.4.1` and MQTT anywhere else. `page_check.py` loads the page from both origins in a real browser (Notes from 10c).
- [x] Live, with a fake Stick: in headless Chrome at the Pages URL, served from this checkout, entering the `phone` credential shows the fake Stick's stats over `wss://<host>:8084/mqtt`. Feed reaches it, "Offline, last seen" follows its drop, and a Feed sent while it is away arrives when it connects again. The local page at `192.168.4.1` still passes `web_check.py` on the Stick.
- [ ] Live, on the Stick: tapping Feed on the Pages URL makes the Stick print `Action: Feed` within 3 s while it is awake. With the Stick asleep, the page shows "last seen" and delivers the action at the next check-in. Needs the operator's home Wi-Fi.
- [x] Perf: the Pages site loads under 150 KB gzipped (112,850 B). Tap to the fake Stick's receipt 181 to 206 ms (bar 3 s). Tap to the real Stick's `Action:` needs the home Wi-Fi.
- [ ] Review: the operator uses the page from a phone on mobile data.

**Notes from 10c.**

- Measured how: `page_check.py` (new, no Stick) against the real EMQX broker, and `web_check.py --join` on the Stick with the test build of this branch. Evidence (local): `.claude/verify-evidence/page-check-20261217-045216.log` and its two screenshots, and `.claude/verify-evidence/web-check-20261217-045355.log`.
- **Not yet proven, because it needs the operator:** the real Stick behind the page (it has no home Wi-Fi yet), GitHub's own hosting of the site (Pages is off until the operator turns it on), and a phone on mobile data.
- The fake Stick. `page_check.py` takes a random 8-character id and does what 10b's firmware does: a Will of retained `0`, retained `1` on online, the pet as retained JSON with `at`, and a persistent session that answers each Feed with a fuller pet. Playwright serves `data/` and `web/mqtt.min.js` at the Pages URL, so the page runs on its real origin, `localStorage` included, while its WebSocket goes to the real broker. It runs 12 checks, including a dropped socket mid-tap and a re-submitted login during the search.
- Numbers from four runs, the last at this branch's head: tap to the fake Stick 181 to 206 ms, the new state on the page 579 to 747 ms after the tap, the buttons back 1,530 to 1,557 ms after it (the 1.5 s hold), and "Offline, last seen" 0.2 to 0.3 s after the fake Stick dropped its socket. A Stick that loses power instead leaves the Will for 90 s (Notes from 10b).
- Four planted bugs each failed a check: MQTT chosen on `192.168.4.1` (`page-local-http`), no scene hold (`page-feed-reaches-stick`), the Will ignored (`page-shows-offline` and `page-action-while-offline`), and the age taken from the message's arrival instead of `at` (`page-shows-state`).
- Finding the Stick. The Stick shows its id nowhere, neither on its screen nor on its page, so the page finds it: with the id field empty, it subscribes to `tama/+/online` for 2 s and keeps ids of 8 characters from `PASSWORD_CHARS`. One found is filled in and saved. More than one are listed. The `phone` login may subscribe to the wildcard on this broker (seen in `page-finds-stick`).
- A refused login (CONNACK 4 or 5) stops the reconnects and opens the login box: "The broker refused this login: Connection refused: Bad username or password." Any other drop keeps reconnecting every 5 s.
- The pacing. A tap holds every button until the next state and 1.5 s, the longest scene, or 4 s with no state. It runs on both transports, so the local page also sends at most one action per 1.5 s, which 9c's queue of 4 keeps up with (inferred: 9c's scenes are not on this branch). The sends still queue at the broker while the Stick sleeps: one tap per 1.5 s for a minute is 40 actions, and its queue of 4 drops what doesn't fit at the check-in (inferred from 10b's queue, not tried).
- Flash grew 8,976 B (1,333,795 to 1,342,771 B, 68.3 % of the app slot), the growth of `app.js` and `index.html`. `firmware.bin` is 1,371,328 B. Static RAM is unchanged.
- `web_check.py --join` passed all 12 checks at this branch's head, with the new page built in: the page and `app.js` serve, Feed goes 65 to 90, `heap_min` 93,024 B, the polling bob 510 ms, and the Mac came back to its network. An earlier run, before the last change to the status text, passed all 12 too.
- The operator's pet. Before each flash, the NVS was copied (sha1 `9be898fbada4c7ed87c4504133a7564391f03eea`, then `836ff5591352e649ca1c8d12c3ccfa86a24b4c2c`). Each `web_check.py` run took its own copy at its start and read it back before any boot with the same sha1 (`0f6d3e96e12f…`, then `1d787e524faf3cd7935ffba4f550db19a92897ff`). The Stick ends on the normal build of this branch's head and boots with `Pet: loaded, caught up 1 min`. The NVS read after that boot has sha1 `7cbd01ba8b71cde8906af1fb2e10e94f274a56af`, newer by that minute's save. Every copy was deleted, since it would hold any saved passwords.

**Still unproven before any code:** the heap during a live TLS connect, how long EMQX's free tier keeps a sleeping Stick's session, whether the Stick's clock must be set before TLS accepts the certificate (the framework skips certificate dates, so likely not), and whether scenes hold 20 frames a second. Each has a check above that settles it.

---

## Milestone 11

### 11a. A patched MQTT library

- [x] Depends on: main (M10).
- [x] Edits: new `lib/PubSubClient/` (2.8, plus a length check in `loop()`), `platformio.ini` (drop it from `lib_deps`), new `test/test_mqtt_frame/` with a stub `Client`, and an AddressSanitizer flag on the native env. Also `test/test_anim/` (Notes from 11a).
- [x] Builds: a PUBLISH whose topic length or message id runs past the packet is dropped before any copy.
- [x] Unit: the frame tests pass on the patched copy and fail on the original under AddressSanitizer.
- [x] Device: regress passes, apart from `ntp`, which fails on `main` too (Notes from 11a). `online_check.py --stick` passes, now that the Stick is on the home Wi-Fi.
- [x] Perf: flash within 1 KB of main (+24 B).

**Notes from 11a.**

- Measured how: `pio test -e native`, the frame test built against the stock 2.8 source, `regress.py`, `online_check.py --stick`, and `pio run` for sizes, all at `1b0d631`. Evidence (local): `.claude/verify-evidence/mqtt-frame-unpatched-20261217-124253.log`, `mqtt-frame-unpatched-each-20261217-124313.log`, `regress-20261217-125036.log`, `regress-main-99a0405-20261217-131319.log`, `online-check-20261217-131447.log`, `online-check-20261217-131843.log`, and `m11a-final-boot-20261217-132315.log`.
- The bug. `loop()` read the topic length `tl` from the frame and ran `memmove(buffer+llen+2, buffer+llen+3, tl)`, then wrote a NUL at `buffer[llen+2+tl]`, with no check against the packet length `len`. For QoS 1 it read the message id at `buffer[llen+3+tl]`, and the payload length `len-llen-3-tl-2` wrapped to about 4 billion. The fix is one condition: the callback runs only when `llen+3+tl+(QoS 1 ? 2 : 0) <= len`. A dropped QoS 1 frame gets no PUBACK, so the broker sends it again at the next connect. Only a broker that isn't the user's could send one (§15, row 1).
- `lib/PubSubClient/` is the 2.8 release byte for byte (checked against another download), apart from that condition and a note at the top of `PubSubClient.cpp`. `LICENSE.txt` stays. `PubSubClient.h` is unchanged.
- `test/test_mqtt_frame/` builds `PubSubClient.cpp` on this computer against stub `Arduino.h`, `Client.h`, `IPAddress.h`, and `Stream.h`. A stub `Client` feeds raw frames, and its `millis()` moves 1 ms a call, so a read that waits for missing bytes times out. 8 tests: a good QoS 0 and QoS 1 frame (with PUBACK), a topic that exactly fills a 32-byte buffer, and five malformed frames, the last followed by a good one that must still arrive.
- Proof the test catches the bug. Built against the stock 2.8 `PubSubClient.cpp`, `pio test` aborts on AddressSanitizer's `heap-buffer-overflow`, a 65,535-byte read in `memmove` from `PubSubClient::loop()`. Built again with `-fsanitize-recover=address` so every test runs, 5 of 8 fail. Four of them also get an AddressSanitizer report: the 64 KB topic (read and write), the topic 1 byte past a full buffer (read of 29 and a 1-byte write), and QoS 1 with no id or half an id (1-byte reads past the buffer). The fifth, a topic of 300 in a short frame, stays inside the 512-byte buffer, and fails on the wrapped payload length. With the patch, all 8 pass.
- AddressSanitizer on the native env also caught a test bug in `test_anim`: `find()` returned a pointer into the temporary `Pose` that `sceneAt()` returned, which was gone by the next line. `find()` returns a `std::optional<PropAt>` now.
- Native tests: 122, up from 114, all under AddressSanitizer (`test_mqtt_frame` 0 to 8).
- Regress passed 32 of 33 recipes and both restore checks at `1b0d631`, in about 22 min. `ntp` failed "joining held a loop 3454 ms": its 400 ms bar from 10a now also counts the broker connect that 10b starts when Online joins, and that connect failed after 3.4 s this time. `main`'s test build fails the same recipe the same way ("1609 ms", a connect that worked in 1,565 ms), so it predates 11a. The recipe needs a bar of its own for the connect, as `online_check.py` has.
- `online_check.py --stick` ran twice. The second run passed all 8 checks: the connect took 1,276 ms, the longest loop around it 1,308 ms (bar 3,000), `heap_min` 72,440 B, an action reached the Stick in 0.29 s, and the malformed payload changed nothing. The first run failed only `stick-heap-and-stall`: the first connect after boot took 3,278 ms, and the next two 1.2 s. The connect path is outside the patch, so that is the network or the broker (inferred). The first connects measured on this branch took 1,169 to 3,278 ms, and one in regress failed after 3.4 s.
- Flash grew 24 B (1,346,495 to 1,346,519 B, 68.5 % of the app slot). Static RAM is unchanged (57,684 B).
- The operator's pet. Before any flash, the NVS was copied (sha1 `d04cce6a510c2ba084248a7b990ee2aea0f817ab`). Each script restored its own copy and read it back with the same sha1. Last, with the normal build flashed, the first copy went back and read back with sha1 `d04cce6a510c2ba084248a7b990ee2aea0f817ab` before any boot. The Stick boots with `Pet: loaded, caught up 35 min`, joins the home Wi-Fi, and prints `MQTT: up` in 1,449 ms, so the phone page keeps working. Every copy was deleted.

### 11b. Setup confirmed on the Stick

- [x] Depends on: 11a.
- [x] Edits: `net` (the prompt, the request checks, the body deadline), `web_api` (the checks as pure functions), `screens/settings_screen` (New Wi-Fi password), `data/app.js` ("Press A on the Stick to save", and the `X-Tama` header). As built, also a new `screens/setup_prompt.cpp`, `main` (the question over any screen), `power` (`powerKeepAwake()`), `input` (`y`, and `n` as B at the question), `data/index.html` (`autocapitalize="off" spellcheck="false"` on every login and setup field, moved up from 11c), new `test/test_http/`, and `regress.py`'s `ntp` recipe (Notes from 11b).
- [x] You see: after saving the form on your phone, the Stick asks "Save Wi-Fi setup?". A saves it.
- [x] Unit: `Host`, `Origin`, and header checks. The 202, 409, and 413 replies.
- [x] Device: `web_check.py` gains blind-POST, slow-body, B-discards, and confirm-timeout checks. The test hook gets `y` and `n` for A and B at the prompt.
- [ ] Review: the operator confirms a real setup on the Stick.

**Notes from 11b.**

- Measured how: `pio test -e native`, a planted-bug script, `regress.py`, `web_check.py --join`, and `pio run` for sizes. Evidence (local): `.claude/verify-evidence/m11b-planted-bugs-*.log`, `regress-20261217-142236.log`, `web-check-20261217-150451.log`, `m11b-final-boot-*.log`, and the shots `setup-question-20261217-144322.png` and `web-setup-question-*.png`.
- **`WebServer` is gone.** Its reads wait: up to 10 s for the head, and 5 s per body chunk with no overall cap, so a body sent a byte every 4 s held the loop for minutes (§15, row 4). A 2 s cap on it would still freeze the pet for 2 s. `net` now holds one connection and moves it on each loop without waiting: `recv` and `send` with `MSG_DONTWAIT`, into one 2,471-byte buffer (a 1,536-byte head and a 935-byte body, 256 until the review fixes below). 2 s after the connection opened, it closes, done or not. What it decides is in `web_api`: `parseHead()`, `checkHead()`, `answer()`, and `replyHead()`.
- **The checks, in order.** A `Host` other than `192.168.4.1` (or `:80`), none, or two get 421. An unknown path 404, a wrong method 405 with `Allow`, and `OPTIONS` is a wrong method, so no reply carries a CORS header. Then, for a POST: an `Origin` other than `http://192.168.4.1` (an exact match, so `null` too) gets 403; `/api/action` without `application/json` 415; `/api/setup` without `X-Tama: 1` 403; no `Content-Length` 411; one that isn't 1 to 9 digits, comes twice, or comes with a `Transfer-Encoding` 400; one over the route's limit 413, before any body is read, and the connection closes. A head over 1,536 bytes gets 431. Serial prints each refusal as `Web: 403 other origin` or `Setup: 403 no X-Tama`.
- **The setup question.** `SetupPrompt` in `web_api` holds one setup for 60 s in RAM. A second post gets 409 and leaves the first one's wait alone. A, or the hook's `y`, saves it (`Setup: saved <name>, tz <zone>`). B or the hook's `n` throws it away (`Setup: not saved, B`), and so does the timeout (`Setup: not saved, no answer in 60 s`). Either way its bytes are zeroed. The question is drawn over the last frame of whatever screen is up, takes every button while it shows (the screen under it doesn't run), and keeps the screen lit. When it goes, that screen's `enter()` draws it again, so Settings goes back to its first item. The hook's network events (`w`, `h`, `q`) still arrive while it shows: an early build cleared them too, and `setup-confirm` caught it when its second `h` printed no 409.
- **New pass.** Settings' fifth item. In Local, A asks, and a hold of A makes a new password (the radio runs, so `esp_random()` draws on its noise), saves it, and starts the access point again with it. In Off or Online it says "Set Net to Local." and a hold does nothing. To fit a fifth item, the items sit 20 px apart (were 22) and the info rows 12 px (were 14). No shot of Settings was taken: it shows the password.
- Native tests: 136, up from 122 (`test_http` 0 to 14). Eleven bugs planted one at a time in `web_api.cpp` each failed at least one test: no Host check, two Hosts accepted, no Origin check, no JSON check, no `X-Tama` check, `strtol` for `Content-Length` (so `-1` reads as no length), no 413, no 409, B saving too, a wait that never runs out, and a CORS header on every reply.
- Regress passed all 35 recipes (33, plus the new `setup-confirm` and `new-password`) and both restore checks in about 21 min. `ntp` joined the home Wi-Fi in 3,153 ms and connected to the broker in 1,257 ms, and the longest loop was 1,302 ms. Its bar for that loop is now 9,400 ms when a broker is saved (`mqtt` isn't `off`): three 3 s caps (`BROKER_TIMEOUT_S` for the TCP connect, the TLS handshake, and CONNACK), plus the join's 400 ms. Without a broker it stays 400 ms. `online_fails()` still bars every loop of the join itself at 400 ms.
- `web_check.py --join` passed all 17 checks. A feed with another `Origin` got 403, a `text/plain` feed 415, a setup with another `Origin` 403, one without `X-Tama` 403, a rebound `Host` 421, and the `OPTIONS` preflight 405 with no `Access-Control-*` header, and nothing acted. A body sent a byte every 0.25 s was cut at 2.02 s while the loop's longest gap stayed 34 ms and the bob 509 ms. A head that never ends was cut at 2.12 s. `Content-Length: 999999999` got 413 and a close in 0.02 s, and `-1` got 400. B and the hook's `n` each threw a posted setup away, and an unanswered one went 60.1 s after its POST, with the screen still awake 40 s in. `heap_min` 94,132 B with a phone joined (floor 60 KB). The first run failed `web-get-matches-state` and `web-post-feed` only because the Mac took 938 s to get a DHCP lease from the Stick, so the pet had aged past the stats those two checks expect. They run first now, right after the join.
- Flash fell 15,636 B (1,346,519 to 1,330,883 B, 67.7 % of the app slot), mostly `WebServer`. Static RAM grew 2,160 B (57,684 to 59,844 B), the request buffer and the reply.
- **Fixes after review (2ab1ab1).** (1) `netUpdate()` runs before the buttons are read, so a POST and an A press in the same loop saved the setup before its question had drawn. `SetupPrompt` now keeps `shown_`. `answer()` does nothing until the prompt screen calls `show()` after its first draw, and each new setup starts unshown. `setup-confirm` sends `ha` at once, so the `a` lands in the loop after the POST. The 1469d02 test build saved on it, and this one ignores it. (2) Two `Origin` headers already got 403 in `parseHead()`, but only "ours, then another" was tested. Now "another, then ours" and "ours twice" are tested too, and dropping the rule fails the test. (3) `SETUP_BODY_MAX` is computed from the field limits with every byte as `%XX`: 3 × 301 + 32 = 935. At 256, a long but valid form got 413. The request buffer is `HEAD_MAX + SETUP_BODY_MAX`, so it grows with the limit (+680 B static RAM, +88 B flash in the normal build). (4) The first draw after a timeout beeps again, since a new setup starts unshown. Native tests: 137. `web_check.py --join` passed every setup and Origin check. Its three heap-floor checks failed with `heap_min` 57,468 B: the Stick booted Online and `MQTT: up` came before the switch to Local, a known flake that fails on the base build too.
- The operator's pet. Before any flash, the NVS was copied (sha1 `4c1b6d2b23bee0110aa64b84e8828535b54ea86d`). Each script restored its own copy and read it back with the same sha1. An early `regress.py` run crashed on a script bug before its restore. Last, with the normal build flashed, the first copy went back and read back with sha1 `4c1b6d2b23bee0110aa64b84e8828535b54ea86d` before any boot. The Stick boots with `Pet: loaded, caught up 55 min`, joins the home Wi-Fi in 2,997 ms, and prints `MQTT: up` in 1,156 ms. Every NVS copy was deleted. Your own saved setup is untouched. A new setup from the page now needs A on the Stick.
### 11c. WPA3, the page's CSP, broker rules

- [x] Depends on: 11b.
- [x] Edits: `net` (WPA2/WPA3 transition, PMF capable), `data/index.html` (CSP, referrer), `.github/workflows/*.yml` (actions pinned to SHAs), `.github/dependabot.yml`, `online_check.py` (the rule checks). As built, the frame-buster lives in `data/app.js`, since the CSP allows no inline script, and `autocapitalize="off"` had landed in 11b. Also `page_check.py` (`page-csp`, `page-framed`, the style hash) and `web_check.py` (`ap-wpa3`).
- [x] You do: set the broker rules in the EMQX console (§ 15, "Setting them, step by step"). Done 2026-12-20: `online_check.py` passed all 26 checks, every `rule-*` line PASS.
- [x] Live: `page_check.py` and `web_check.py` pass under the CSP. `online_check.py` reads each rule as NOT SET until you set them.
- [ ] Review: the operator's phone joins the Stick's network after the change.

**Notes from 11c.**

- Measured how: `page_check.py`, `online_check.py`, `web_check.py --join` on this branch's test build and again on 11b's (`1469d02`), a try at a WPA2-only join, `pio test -e native`, and `pio run` for sizes. Evidence (local): `.claude/verify-evidence/page-check-20261217-152940.log`, `online-check-20261217-151728.log`, `web-check-20261217-153908.log` (11c), `web-check-20261217-155028.log` (11b), `wpa2-try-20261217-154733.log`, `m11c-boot-*.log`.
- **WPA3.** The access point runs `WIFI_AUTH_WPA2_WPA3_PSK` with PMF capable (not required) and SAE's PWE by both hunt-and-peck and hash-to-element. ESP-IDF 6.1 in this framework builds SoftAP SAE in (`CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT=y`). `web_check.py --join` joined the Mac and passed every check but the heap floor, and macOS reported the network as `wpa3_transition` (its own spelling, `pairport_security_mode_wpa3_transition`); on 11b's build it reported `wpa2_personal`. A Mac can't be told to use WPA2 only: `networksetup -addpreferredwirelessnetworkatindex` with `WPA2` writes the System keychain, so macOS asked for an admin password, which the operator denied, and the try timed out after 40 s. So **a WPA2-only join is untested**. The prompt came from that command alone: `web_check.py`'s `networksetup -setairportnetwork` joined at once with no prompt in transition mode and on 11b's WPA2 build alike. WPA2 devices join a transition network through the same WPA2-PSK key exchange as before, with PMF optional, so none should be locked out (inferred).
- **Cost.** Flash grew 12 B for WPA3 (1,331,571 to 1,331,583 B): the SAE code was already linked. With the access point up, free heap was 105,444 B against 113,136 B on 11b's build, about 7.7 KB more in use while Local runs (one run each). The lowest heap during `web_check.py` was 56,384 B against 57,324 B on 11b's build. Both builds fail web_check's three 60 KB heap checks the same way: the Stick boots Online, and the broker's TLS sets `heap_min` near 62 KB before the checks begin, so the floor isn't 11c's. Static RAM is unchanged (59,844 B).
- **The CSP**, in a `<meta>` because GitHub Pages sets no headers and the Stick serves the same file: `default-src 'none'; script-src 'self'; style-src 'sha256-…'; connect-src 'self' wss:; worker-src blob:; base-uri 'none'; form-action 'none'`. `wss:` lets the page reach whatever broker host the login form holds. `worker-src blob:` is there because `mqtt.min.js` runs its timers in a worker made from a blob: without it, Chrome logged two refusals (a planted run). `form-action 'none'` means a page whose script failed can't submit the login into a URL. The page adds `referrer` no-referrer. The page grew 672 B in flash.
- **The frame-buster.** A `<meta>` CSP can't say `frame-ancestors`, so `app.js` checks `window.top !== window.self` first: a framed page empties its body, asks the top window to load it, and stops. Chrome refuses that navigation from a cross-origin frame without a tap, so the frame just stays empty, with no buttons to trick a tap onto.
- `page_check.py` passed all 14 checks, 2 of them new: `page-csp` (an inline script the check adds is refused, referrer `no-referrer`) and `page-framed`. `site` checks the style hash too. Planted: with the CSP and the buster removed, `site`, `page-csp` and `page-framed` failed. The page's two `wait_for_function` calls became Python polls, since the CSP refuses a string evaluated as code.
- **The broker rules** use `tama/+/…` (§15 says why). `online_check.py` has a `rule-*` line per row, read from MQTT 5 reason codes on throwaway topics, so no probe reaches the real Stick. Until the rules are set, 9 lines read NOT SET, which doesn't fail the run. `rule-phone-sub-#` passes already, since EMQX refuses a bare `#` (`0x87`), so the probe reads a denial right. A denied publish (`PUBACK 0x87`) hasn't been seen yet: it waits for your rules. If EMQX instead drops the client, the probe counts that as a denial too.
- **Pinned actions.** Each of the 7 actions is pinned to the commit its major tag pointed to on 2026-12-17 (`gh api`), with the release in a comment. Dependabot bumps them weekly in one grouped PR.
- The operator's pet. Before any flash, the NVS was copied (sha1 `8beecd0178fae1ef3fa928b501d21d69d4c4ada1`). Each script restored its own copy, and that first copy went back with the same sha1 before the Stick was freed for the rebase. After rebasing onto 11b's review fixes (`46a3afe`), it was copied again (sha1 `1670643b0cfcf8718f43def8fef49d3b851bea4d`), the normal build flashed, and the copy written back and read back with the same sha1 before any boot. The Stick booted with `Pet: loaded, caught up 4 min` and `MQTT: up` in 1,147 ms. Every NVS copy was deleted. On the rebased head, native passed 137 of 137, `page_check.py` 14 of 14, and `online_check.py` 16 PASS with 9 NOT SET. `web_check.py --join` ran before the rebase.


### The heap-floor fix

**Notes from the heap-floor fix.** `web_check.py --join` failed its three 60 KB heap checks whenever the Stick booted Online first (56,384 to 57,468 B, on 11b's and 11c's builds alike). Three causes, each measured on the Stick:

- **`heap_min` was a lifetime low.** It still held Online's TLS handshake after the switch to Local. It now counts from the last Wi-Fi mode change (`heap_caps_monitor_local_minimum_free_size_start()`), and each change prints `Heap: <mode> lowest <bytes>` for the mode it leaves, teardown included. `web_check.py`'s `online-heap` holds that Online line to the floor, and `online_check.py`'s `heap_min` covers the whole Online window. `[state]` gained `heap_block=`, the largest free block.
- **TLS is freed at the switch.** Off right after an Online with MQTT up read 157,756 B, and Off after a failed Online 157,888 B in the same run, so nothing of the 37 KB TLS session stays.
- **Local's dips were the Wi-Fi driver's frame buffers.** A 1 ms sampler walked the heap at each new low: at a 44,108 B low, 28 blocks of about 1.67 KB (46,656 B) were frames held by the driver, against 2 at rest. A 4 s UDP flood from the joined Mac reproduces it: the lowest was 43,872 B with ESP-IDF's 32 dynamic buffers each way, 60,056 B with 16, and 75,520 B with 8 (one run each, diagnostic build). `WIFI_FRAME_BUFFERS` is 8.
- **Online's low was the handshake with the speaker allocated.** The first beep after a boot keeps about 13.8 KB for the speaker (93,296 to 79,500 B, still there after Settings closes), and web_check's first press beeps before the connect. With 8 frame buffers the handshake still went to 60,296 to 61,420 B (3 runs). Four static receive buffers in place of 8 (`WIFI_RX_BUFFERS`) give back 9.2 KB in both modes: 70,888 to 71,472 B (3 runs), and the connect took 1.29 to 1.58 s against 1.18 to 1.42 s.
- After the fix, booted Online: Online lowest 69,024 B, Local with the Mac joined 91,336 B (bad requests and the burst), 84,600 B through the flood, GET 200 after it. `web_check.py --join` passed all 19 checks, `web-flood-heap` and `online-heap` new. The floor stays 60 KB.

## Milestone 12

### 12a. Versions and signed manifests

- [x] Depends on: 11c.
- [x] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [x] Edits: new `src/update.cpp` and `include/update.h` (the manifest parser and the signature check, pure, so they build native), new `version.txt`, an `extra_scripts` hook, new `include/update_key.h`, new `.github/workflows/release.yml`. As built, also `src/update_crypto_psa.cpp` (the Stick's check) and `src/update_crypto_native.cpp` (the Mac's and CI's), `tools/fw_version.py` and `tools/version_hook.py` (the hook), `tools/make-manifest.py` (the signer), `tools/update-key-header.py` (writes and checks the key header), `tools/signing-key.sh` (the secret's guard), `test/test_update/`, and in `ci.yml` libssl-dev for the native tests.
- [x] You do: make the signing key and put it in the `FW_SIGNING_KEY` secret (done 2026-12-17; its public half is in `include/update_key.h`, and `ALLOW_TEST_KEY` is gone from `ci.yml`) (§ 19, risk 13). Steps below, under "Your signing key".
- [x] Unit: the manifest tests in the Done-when row, against a test key.
- [x] CI: a dry run of the release workflow signs a build, and the native verifier accepts it.

**Notes from 12a.**

- **The data.** `updateParseManifest()` turns at most 512 bytes into a `Manifest` (`version`, `size`, `sha256[32]`, and the signature as raw `r` and `s`) or `Malformed`. It takes one spelling per field: decimal with no leading zero, lower-case hex, canonical base64, and minimal DER. So a manifest's signed fields and its signed line match one to one. The signature is the one exception: ECDSA accepts both (r, s) and (r, n−s), so anyone can turn a good signature into a second good one. That is harmless, because both sign the same line, so both mean the same release. `updateVerifyManifest()` rebuilds the line, checks the signature, and only then compares the version with the running one and the floor. `updateCheckImage()` compares a download's length and SHA-256. Each refusal is an `UpdateCheck` (`Malformed`, `BadSignature`, `NotNewer`, `SizeMismatch`, `HashMismatch`), ready for 12b's Failed(reason).
- **The crypto.** On the Stick, mbedTLS 4.1.1 through PSA (`psa_import_key`, then `psa_verify_message` with `PSA_ALG_ECDSA(PSA_ALG_SHA_256)`), since ESP-IDF 6.1's mbedTLS has no other ECDSA API. On the Mac and in CI, OpenSSL's libcrypto: Homebrew's on the Mac, `libssl-dev` on Ubuntu. Building mbedTLS 4 natively means building TF-PSA-Crypto from source with CMake. OpenSSL is already on both machines, it is the library the release signs with, and a second implementation means the tests can't share a mistake with the Stick's code. The test build runs the same signed vectors through mbedTLS at boot (`[update] selftest`), so both paths are checked against one set of answers.
- **Tests.** `test_update` has 20 cases under AddressSanitizer: every byte of a good manifest flipped three ways, every truncation, 512 bytes and one over (and 1 MB), 50 malformed manifests (among them a version of 2^64 + 10300, which wraps to 10300 if the overflow check runs after the loop, and the names `1.3`, `1.`, and an empty one against 10300), 13 malformed DER signatures and 2 well formed but out of range, a wrong key both ways, another release's signature, each field changed but still well formed, a version at, below, or under the floor, size and SHA-256 mismatches, trailing garbage, a key off the curve, and 20,000 random edits where whatever still verifies must mean exactly what was signed. The 20th case checks the release workflow's output and is skipped without it. Seventeen planted bugs each failed the suite (PR comment), one of them only through AddressSanitizer. The last two came from the review: the overflow check moved after the digit loop, and the name compared by prefix.
- **Test vectors.** `test/test_update/make_vectors.py` signed them with two throwaway keys through `tools/make-manifest.py`, and the keys were deleted. Only the public halves and the signed manifests are committed. The tests use their own copy of the test key, so swapping `include/update_key.h` doesn't touch them.
- **The release.** A `v*` tag runs `release.yml`, four jobs. `build` checks the tag against `version.txt`, builds, and runs `check-firmware.sh`. `sign` is the only job that sees the key, and it has no cache, no PlatformIO, and a read-only token. The key is written to disk in the step just before Sign, after `signing-key.sh` checks it is set and P-256 and `update-key-header.py` checks it is the key in `include/update_key.h` (a test key there is refused). An `always()` step deletes it right after. `verify` checks the output with the Stick's parser and image check built natively. `publish`, the only job with `contents: write`, attaches `firmware.bin` and `manifest.json` to a GitHub Release. Every step runs in `bash -eo pipefail`, so a failure anywhere in a pipe fails it. A pull request that touches the release path runs a dry run instead, with a throwaway key. It must refuse a missing key, a test key in the header, and a header that holds another key (each made from a second throwaway key, then put back), the output must verify, and a copy with its size changed must fail on `bad signature`.
- **The test-key guard.** `tools/test_key_guard.py` fails `pio run -e m5stick-c`, upload included, while `include/update_key.h` holds the test key, since a Stick built that way can never take a real update. `ALLOW_TEST_KEY=1` lets it through. `ci.yml` sets it on its build step until the real key lands, and a dry run sets it, but a tag's build doesn't. The test build is exempt. The firmware prints `Update key: TEST` or `Update key: real` at boot, and `[state]` ends its common fields with `upkey=test` or `upkey=real`, so a Stick on the test key shows it.
- **For 12b.** The parser lets through keys it doesn't know, and nothing signs them. 12b must never act on one, a `url` for example: everything it acts on is in the signed line. And `fwfloor` is only ever written upward, to the version that just installed. New egg and the setup page must never clear it, or an old signed release could install again.
- **CI.** On PR #29 the dry run passed: the missing-key and test-key checks refused, `make-manifest` signed a 1,358,800-byte build, `test_release_artifacts_verify` passed on it, and failed with `bad signature` on the copy whose size was changed.
- **Hardening (PR #31).** After a review of #29. In its dry run the three refusals passed (no key, a test key, another key), `sign` signed a 1,359,584-byte build in 6 s, and `verify` passed it and failed the changed copy on `bad signature`. On the Stick the normal build printed `Update key: TEST` at boot (`.claude/verify-evidence/m12a-fix-boot-*.log`, local). Then `main`'s normal build (0b3cced) went back on, the NVS copy was written back and read back with the same sha1, and the Stick booted with `Pet: loaded, caught up 3 min` and `MQTT: up`.
- **On the Stick** (test build, `.claude/verify-evidence/m12a-boot-*.log`): `Firmware: 1.2.0 (10200)`, then `[update] selftest good=ok other_key=bad signature old=not newer verify_ms=387`. So mbedTLS gives the same answers as OpenSSL. One verify holds the loop for 387 ms, so 12b runs it on the Updating screen, not during play. Free heap fell 1,096 B across the three checks. The pet loaded and `MQTT: up` came after.
- **Cost.** The normal build grew 64 B (the version line), then 80 B more for the `Update key` line and `upkey` (measured against 12a's head, a8306ec). The update code isn't linked into it until 12b calls it. Static RAM is unchanged (60,524 B). The test build grew 3,536 B with the parser, the PSA check, and the vectors.
- The operator's pet. Before the flash, the NVS was copied. At the end the normal build of `fix/heap-floor` (7f550a8) went back on, the copy was written back and read back with the same sha1 before any boot, and the Stick booted with `Pet: loaded, caught up 6 min` and `MQTT: up`. The copies were deleted.
- **The version.** `version.txt` says 1.2.0, the firmware the Stick runs today. `tools/version_hook.py` turns it into `FW_VERSION` (10200) and `FW_VERSION_NAME`, and the Stick prints `Firmware: 1.2.0 (10200)` at boot. 12c's first release bumps it to 1.3.0.

**Your signing key.** Do this once, before 12b's build goes on the Stick. The Stick trusts only the key it was built with, so a Stick on the test key can never take a real update.

1. Make the key outside the repo: `openssl ecparam -genkey -name prime256v1 -noout -out ~/tama-fw-key.pem`, then `chmod 600 ~/tama-fw-key.pem`.
2. Keep an offline copy (a password manager or a USB stick in a drawer). Losing it means no more updates until a USB flash brings a new key. Leaking it means anyone can sign an update.
3. Set the secret: `gh secret set FW_SIGNING_KEY < ~/tama-fw-key.pem`, or in the repo's Settings > Secrets and variables > Actions > New repository secret, named `FW_SIGNING_KEY`, with the whole file pasted, BEGIN and END lines included.
4. Put the public half in the firmware: `python3 tools/update-key-header.py write ~/tama-fw-key.pem`. It rewrites `include/update_key.h` with the public point and `UPDATE_KEY_IS_TEST = false`, and nothing else. `python3 tools/update-key-header.py check ~/tama-fw-key.pem` should print "the key matches".
5. Commit only `include/update_key.h` in a PR (`git status` shows nothing else). Never commit the `.pem`: `security-check.py` fails on one. In the same PR, delete `ALLOW_TEST_KEY: "1"` from `ci.yml`'s build step, since the guard has nothing left to block.

Optional, and stronger. These two keep the key away from anything but a release you made.

6. Move the secret into an environment. In the repo's Settings > Environments, open `release` (`release.yml` creates it the first time a tag runs, or make it with New environment). Under Deployment branches and tags, pick Selected branches and tags, and add a tag rule for `v*`. Add `FW_SIGNING_KEY` there as an environment secret, then delete the repository secret. The signing job already runs in `release` for a tag, so only a `v*` tag can reach the key, and a pull request or a branch never can.
7. Only you make tags. In Settings > Rules > Rulesets, add a New tag ruleset: enforcement Active, target tags matching `v*`, and turn on Restrict creations, Restrict updates, and Restrict deletions. Add yourself (Repository admin) to the bypass list. Then nobody else with write access can push a `v*` tag and start a release.

### 12b. Download, install, and roll back

- [x] Depends on: 12a.
- [x] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [x] Edits: `update` (the state machine and the download), `main` (the health mark after boot), `net` (drop MQTT for the download), new `screens/update_screen`, `include/pages_ca.h`. Test build only: a test CA and a test public key, and a `u` hook that points the check at the Mac's rig. As built: the Stick's side is new `src/update_ota.cpp` and `include/update_ota.h` (12a's `update.cpp` stays pure), `web_api` parses the broker's `check` and `install` and adds `fw`, `fwnew` and `fwfail` to the state, `storage` keeps `fwfloor`, `fwtry` and `fwfail`, and `version_hook.py` takes `TAMA_FW_VERSION` for the test build. The hooks are `K` (check), `U` (install what K found) and `T` (time a real github.io download), since `u` was taken by M6. The rig's CA and key come from `-DTAMA_OTA_RIG` and a header `ota_check.py` writes for one run, never from the tree.
- [x] Device: new `ota_check.py` serves manifests and images over HTTPS from the Mac and runs each case in the Done-when row. It backs up and restores the pet like `regress.py`. After the fixes it also runs an image that never reaches MQTT, one whose loop hangs, a deep sleep while pending, and the install refusals.
- [x] Perf: the download takes under 60 s on the home Wi-Fi. `heap_min` > 60 KB. Flash under 75 % of the slot. After the fixes the download runs at boot before the canvas: `heap_min` 135.6 KB or more in 10 github.io runs.

**Notes from 12b.**

- **How it runs.** `{"cmd":"check"}` or `{"cmd":"install","version":10300}` arrives on `tama/<id>/action`, the only topic the Stick takes anything from, and each has one exact spelling (`parseUpdateCommand()`). A check waits for the screen to dim, since its signature check holds the loop for about 380 ms, and runs at most once a minute. An install restarts first (Safety fixes, below): the pet saves, MQTT publishes `online` "0", and at boot, before the canvas, the Updating screen shows the pet asleep and a bar. The Stick fetches `manifest.json` again and checks it with 12a's `updateVerifyManifest()` against the running version and `fwfloor`, and goes on only if it names the version asked for. Then it streams `tama-<version>.bin` into the other slot with `esp_ota_write()`, hashing as it goes. Its length, its SHA-256 (`updateCheckImage()`), and ESP-IDF's own image check (`esp_ota_end()`) must all pass before `esp_ota_set_boot_partition()`. Then the Stick restarts into it.
- **What it acts on.** Only the signed line. The host, the directory, and the roots are fixed in the firmware (`SOURCE` in `update_ota.cpp`), and the file name is built from the signed version: `https://joseph5105.github.io/Custom-Tamagotchi/fw/tama-10300.bin`. A `url` in the manifest or the message is never read. **For 12c:** `pages.yml` must publish the image under that name, next to `manifest.json`.
- **Health and rollback.** Arduino's `initArduino()` marks a pending image valid before `setup()` unless `verifyRollbackLater()` returns true. The first device run caught it: 1.3.0 booted already valid, so nothing could have rolled it back. `update_ota.cpp` now returns true, and `updateHealthy()` alone calls `esp_ota_mark_app_valid_cancel_rollback()`, once MQTT is up (the 90 s fallback of PR #33 is gone, see Safety fixes). A crash or a reset before that makes the bootloader (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` in the framework's sdkconfig) go back. The install writes `fwtry` before it points the bootloader at the new slot. A boot that runs another version while the bootloader holds an invalid slot reports `fwfail` (`Update: 10400 didn't start, back on 10300`), which the state carries until the next install.
- **The floor.** `updateHealthy()` raises `fwfloor` to the running version, only upward, on every boot that reaches MQTT, a USB flash included. A test build raises it in RAM only and never writes it. Nothing else writes it: New egg and the setup page write only the pet and the home keys. The test Stick's floor reached 10300 in the run. The run's NVS copy, written back at the end, took it away again, and it must never stay on her Stick, or the first real 1.3.0 would be refused.
- **Where it can't help.** Wrong as first written: it said a deep sleep before the image is healthy rolls back. It doesn't (Safety fixes). An image that hangs or breaks MQTT now rolls back at the deadline. An image that hangs only after MQTT came up stayed, since it marked itself valid: fixed after PR #35 (Second safety fixes). Holding PWR 6 s, then on, boots the same image, and a USB flash is the way back.
- **Freeze and memory.** The download needs the heap MQTT's TLS session held, so MQTT drops first, and its 2 KB buffer comes from the heap after the TLS handshake, the heap's lowest point. Static buffers would have cost 5.7 KB of heap for good, in an Online that sits near the floor already. Static RAM grew 1,052 B (60,540 to 61,592).
- **On the Stick** (`ota_check.py`, `.claude/verify-evidence/ota-20261217-215725.log`, local; test build of b1355e5's firmware): 12 of 12 passed, with the user's pet, Online on the home Wi-Fi. A bad signature, an older version (1.1.0), and the running version are refused at the check. A flipped byte (`sha256 mismatch`), a download cut off halfway (`size mismatch`), and a manifest swapped for another key's between the check and the install (`bad signature`) are refused at the install, and a reset after each boots 1.2.0 from app0. An EN reset 528 KB into the download boots 1.2.0 from app0, not pending. 1.3.0 installs into app1, boots pending verify, marks itself valid after MQTT comes up, raises the floor to 10300, and a reset stays on it. 1.4.0, built to crash at boot, installs into app0, crashes, and the bootloader goes back to 1.3.0, which prints `Update: 10400 didn't start, back on 10300`. The stage and form never changed. The age and mistakes only grew, as the pet lived through the run. In the plain test build, `K` against Pages fails with `http 404` after TLS succeeds, so the roots and the fixed URL work.
- **The download time.** Measured, not inferred. From GitHub's CDN, `T` took 23.4, 24.5, 25.2, 34.8, 35.5 and 43.1 s for 1,371,328 B into the other slot (6 runs). From the Mac's rig on the same Wi-Fi, 1,399,920 B took 21.9 to 24.3 s. The LAN is no faster than the internet, so the internet isn't the limit. The likely limit is the flash (inferred): sequential writes erase each 4 KB sector as they reach it. lwIP's TCP window is 5,760 B in the precompiled framework, which bounds a slow day. All under 60 s.
- **The heap.** Online with MQTT up: `heap_min` 81.7 KB. During the download, with MQTT dropped, the lowest point is the TLS handshake. To GitHub's CDN (an RSA chain): 62.9, 63.4, 63.6, 64.0 and 66.8 KB while connecting, and 72.4 to 72.5 KB while downloading. To the rig (one ECDSA certificate): 80.8 to 84.6 KB connecting, 77.6 to 80.3 KB downloading. The largest block stayed 40,948 B. The first run read 58.9 KB, under the floor, when the 2 KB buffer was allocated before the handshake. Moving it after the handshake is the fix above. The margin over the floor is 3 to 7 KB, about what MQTT's own handshake keeps (Notes from the heap-floor fix). If it shrinks, the next step is risk 11's fallback: download right after a reboot, before the canvas (64.8 KB) exists.
- **Cost.** The normal build grew 34,528 B (1,332,467 to 1,366,995, measured against `main` babef9d), 69.5 % of the slot. Section 16 guessed 25 KB.

**Safety fixes (after PR #33).** An independent verifier failed #33 on two points, and the fixes are in the PR after it.

- **The health mark was too easy.** A new image marked itself valid at 90 s whether or not it ever reached the broker, so an update that broke Wi-Fi or MQTT without crashing would have stuck on her Stick for good, and nothing caught a hang: the loop has no watchdog, and the task watchdog watches only core 0's idle task. Now `updateHealthy()` runs only once MQTT is up. `verifyRollbackLater()`, which Arduino calls before `setup()`, arms a one-shot `esp_timer` when the image is pending verify. After 600 s it calls `esp_ota_mark_app_invalid_rollback_and_reboot()` from the timer task, on core 0, so a hung loop on core 1 can't stop it, and it prints with the ROM's `esp_rom_printf()`, which takes no lock the hung loop might hold. The health mark stops the timer first, and marks valid only if the stop succeeded, so a deadline that already fired wins.
- **Why 600 s.** A good boot reaches MQTT in about 5 s. The joins and connects retry 15 s apart, doubling to 10 minutes, so 600 s holds a router's restart with six tries in it, and the last try comes at about 565 s. The cost of longer: a hung image freezes the screen that long, and the Stick stays awake on battery (installs need 50 % or USB). The honest tradeoff: if her router or the broker is down for more than about 9 minutes right after an install, a good image rolls back, and the page shows it didn't start. That costs one retry, since a later release has a higher version. The rig's hang image alone shortens the deadline (`-DTAMA_OTA_DEADLINE_S=120`), and an `#error` refuses that flag without `TAMA_TEST_HOOK`. The normal build's `verifyRollbackLater` loads 0x23c34600 (600,000,000 µs) for `esp_timer_start_once` (objdump of `firmware.elf`).
- **Deep sleep skips the rollback.** The framework's sdkconfig has `CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP=y`, so a deep sleep's wake boots straight back into the image it left, without the bootloader's rollback step. On the Stick: 1.5.0 pending verify, slept by the test hook's `Z`, woke 60 s later with `rst:0x5 (DEEPSLEEP_RESET)`, `Firmware: 1.5.0`, `Update: slot app0 pending verify`, and a new 600 s deadline, since `millis()` and the timer start over. So the Stick never sleeps while an image is pending: `updatePendingVerify()` keeps it awake (the screen still dims and turns off). On the Stick, pending, unplugged (`u`) and on the fast timers (`f`), it reached `Power: off` and no `Power: sleep` in 20 s, three times the fast sleep time. An EN reset or a power cycle still goes through the bootloader, which rolls back.
- **The heap.** #33's handshake to GitHub's CDN read 61,424, 65,896, 60,952 and 63,872 B in the verifier's four runs, two at or under the 61,440 B floor. Risk 11's fallback is now the design: an install command, once its checks pass, writes `fwget` and restarts. `updateBootInstall()` runs in `setup()` right after `powerBegin()`, before `applySettings()`, the canvas, and any sound. It clears `fwget` first, so a crash or reset in the download boots as usual, joins with the broker held off (`netJoinForUpdate()`), and draws the Updating screen straight onto the panel. A failed install lets the boot go on, and the state shows `upd=fail`. The test hook's `T` takes the same path. Five `T` runs of the 1,371,328 B file on mozilla.github.io: heap_min 138,516, 137,980, 138,524, 136,128 and 138,540 B connecting, 140,420 to 142,444 B downloading, largest block 94,196 B, 24.3 to 26.0 s (`ota-20261218-221841.log`), and five more in the first run, 135,564 to 138,564 B. Rig downloads at boot: 139,444 to 151,896 B. A check still runs in the loop with the canvas: to Pages it read 71,192 to 71,256 B (3 runs, plain test build, `ota-20261218-214744.log`), 10 KB over the floor, since a check holds no flash handle or hash.
- **Who may install.** `updateInstallRefusal()` (pure, `test_update`) refuses a version other than the last check's (`not the version checked`), one that already failed (`already failed`), a second within a minute of a failed one (`one install a minute`), and any while this image is pending verify. The first device run caught the minute counted from the install's start: a 47.6 s download let a second one through at 62 s. It now counts from the failure.
- **Cost.** The normal build grew 896 B (1,366,995 to 1,367,891, against `main` bb8e87f), 69.6 % of the slot. Static RAM grew 16 B (61,592 to 61,608).
- **The floor.** A test build never writes `fwfloor`. It prints `Update: floor 10300, not saved by a test build`. The user's NVS holds `fwfloor=10200` from an earlier test run. That is harmless while `version.txt` says 1.2.0, since every real release is higher.
- **On the Stick** (`ota_check.py`, `.claude/verify-evidence/ota-20261218-221841.log` and `ota-20261218-230433.log` for the power cut, at 528,384 B: 1.2.0 booted from app0, not pending, and no second install, local): every case passed, with the user's pet Online on the home Wi-Fi. 1.3.0 installed at boot, booted pending with the 600 s deadline, printed `marked valid` only after `MQTT: up`, and a reset stayed on it. 1.4.0 crashed and the bootloader went back to 1.3.0 (`10400 didn't start, back on 10300`). 1.5.0, which never connects to the broker, rolled back 599 s after its last wake. 1.6.0, whose loop spins forever before MQTT, rolled back 119 s after `Booted` on its 120 s deadline, with no other reset. A flipped byte, a cut-off download, and a manifest swapped to another key were refused at boot, and the boot went on to MQTT on 1.2.0 in app0. An older version and the same version were refused at the check. `V` before any check and after one, and `U` for the version that crashed, were refused without a restart. Each case kept the pet's stage and form, and age and mistakes only grew. At the end, main's normal build went back on with otadata equal to `boot_app0.bin`, the NVS copy read back with the same sha1, and the Stick booted with `Update key: real`, `Pet: loaded` and `MQTT: up`.

**Second safety fixes (after PR #35).** A second verifier passed #35 and found three gaps. The fixes are in #35.

- **A hang after MQTT came up stayed.** The image marked itself valid the moment MQTT was up, and nothing watched the loop on core 1, so a valid image that hung there hung for good. Now `HealthClock` (pure, `test_update`, five planted bugs each caught) marks it only once MQTT is up and first came up 60 s ago or more, with the loop still running to ask, so the deadline also covers the first minute online. The deadline stays 600 s from boot, which leaves MQTT 540 s. That holds five of the six tries Why 600 s counts. The sixth, at about 565 s, now comes too late, so a router or broker outage right after an install may last about 8 minutes instead of 9 before a good image rolls back. `setup()` also turns on a loop watchdog right after `updateBootInstall()`: `esp_task_wdt_reconfigure()` to 30 s, core 0's idle task still watched, and a panic, then `enableLoopWDT()`. A loop that stops 30 s restarts the Stick. A pending image then goes back to the old slot, and a valid one boots again and catches the pet up. `httpsGet()`, its connect, the broker's connect and `netJoinForUpdate()` feed the watchdog when the calling task is subscribed (`feedLoopWatchdog()`), so a slow network can't trip it (see What blocks the loop) and the boot install, which runs before the watchdog, prints no `task not found`.
- **What blocks the loop.** The 10-minute soak's longest loop gap was 2,117 ms, with a check in it (1,707 ms). A connect blocks in stages, each with its own timeout: DNS (lwIP gives each server 7 s, and this framework allows 3 servers, so 21 s), the TCP connect (5 s for a check, 3 s for the broker), and the TLS handshake (the same, strictly: the socket stays non-blocking and the handshake loop checks its limit every 2 ticks). Then a check waits up to 10 s for the reply's head, and the broker up to 3 s each for the CONNECT write and CONNACK. Their sum can pass 30 s, so `WatchedTls` (`include/watched_tls.h`), the TLS client of both `httpsGet()` and the broker, feeds the loop watchdog before the lookup, after it, and after the handshake, and `linkConnect()` feeds it again after CONNACK. The longest stretch between feeds is then the lookup's 21 s. The Settings Wi-Fi switch starts the driver without a scan (the join's scan runs in the driver's task), and the access point serves one connection at a time, each cut at about 2 s. A deep sleep's wake runs `setup()` again, which turns the watchdog on afresh.
- **The boot join gave up after one try.** `netJoinForUpdate()` looped only while the radio was `Joining`. A failed try sets `Waiting` for the retry 15 s later, so one refused association failed the install in about 2 s. It now waits through `Waiting` too, up to its 25 s. The test hook's `J` makes the first join at boot fail as a refused association does.
- **Cost.** The normal build grew 1,340 B (1,367,891 to 1,369,231), 69.6 % of the slot. Static RAM grew 8 B.
- **On the Stick** (`ota_check.py`, `.claude/verify-evidence/ota-20261219-001005.log`, local). Before the fixes, with only the hooks (`ota-20261219-000337.log`), `J` failed the install with `Update: failed, offline` at the refused join, and `H` on a valid image hung with no reset for 45 s. After them: `J`'s refused join retried 15 s later, joined in 2.4 s, and the download finished. 1.7.0 booted pending, MQTT came up, and `H` hung it before the mark: the watchdog reset it 30 s later and the bootloader went back (`10700 didn't start, back on 10200`). 1.3.0 marked itself valid 60 s after `MQTT: up`. `H` on that valid 1.3.0: the watchdog reset it 30 s later, and it booted 1.3.0 again with `Pet: loaded` and MQTT up, the same pet. Ten minutes online with a check: no reset, `heap_min` 76,340 B. 1.6.0, the image that hangs before MQTT, was reset by the watchdog 30 s after its hang, long before its deadline. Settings' Wi-Fi to Local and back to Online, then a deep sleep and its timer wake: no reset but the wake's, no watchdog line, longest loop gap 1,725 ms (`ota-20261219-004211.log`). Its first run failed only because the home Wi-Fi refused two joins after the switch (`failed`, then `bad password`). Ten alternating Local-to-Online switches settled it: this change's test build reached `MQTT: up` 5 of 5 times in 3.6 to 4.0 s, and main's 4 of 5 in 4.0 to 4.7 s, with its fifth refused the same two ways and up at 55.7 s. The refusals come from the router. At the end, main's normal build went back on with otadata equal to `boot_app0.bin`, the NVS copy read back with the same sha1, and the Stick booted with `Update key: real`, `Pet: loaded` and `MQTT: up`.

### 12c. Install from the page

- [x] Depends on: 12b.
- [x] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [x] Edits: `data/app.js` (the Firmware row), `pages.yml` (copy the newest release into `_site/fw/`). As built, also `data/index.html` (the row, the Install button, and the CSP's new style hash) and `version.txt` (1.3.0).
- [ ] You do: push the first tag (`v1.3.0`). That publishes a release, which is a deploy, so it's yours to start.
- [ ] Live: the Done-when row, with no USB cable.

**Notes from 12c.**

- **The data.** The page reads two sources. `fw/manifest.json` on Pages gives the newest signed `version`. A 404 there means no release yet, and anything else unreadable shows "Can't check for updates." The Stick's state gives `fw`, `fwnew`, and `fwfail`. The page offers the higher of the manifest's version and `fwnew`, so a page whose manifest fetch failed still offers what the Stick found. Names come from the number (10300 is 1.3.0), never from the manifest's unsigned `name`.
- **Install, step by step.** The Stick installs only the version its own last check found (`not the version checked`), and it checks only when asked: § 16's daily check at an Online check-in isn't built. So a tap sends `{"cmd":"check"}` unless the state's `fwnew` already names the version, waits for a state that does, then sends `{"cmd":"install","version":10300}`. Both at once fail while the Stick's screen is awake: the check waits for the screen to dim, and the install runs at once and finds no checked version. The `online` "0" that the Stick says before its restart moves the row to the restart. The next state ends it: `fw` at the new version is success, `fwfail` at it is a rollback, and anything else is a failed install. Each step has a wait: 90 s for the check, which waits for the screen to dim, 30 s for the restart to begin, and 5 minutes for the download and the new firmware to reach the broker. When one runs out, the row says what didn't happen and offers Install again. The steps live in one table, `INSTALL_STEPS`.
- **Only while online.** Install is on only while the Stick's flag says online. The Stick keeps `fwnew` in RAM, so a check that ran before a deep sleep is gone after it, and an install queued for the next check-in would be refused.
- **What the page can't see.** The state carries no `upd` or reason. So a refused install (battery under 50 % with no USB, a second try within a minute of a failure, or any while a new image is pending verify) shows as "The Stick didn't start the install" after 30 s. The battery is the likely reason, so the row names it. A Try again whose download fails at boot comes back with `fwfail` still at that version, so the row says it didn't start again, not that the install failed. Try again is still offered.
- **The trigger.** § 16 planned `pages.yml` to run when a release is published. That never fires: the Release workflow makes the release with its own `GITHUB_TOKEN`, and an event from that token starts no other workflow. A run on the tag couldn't deploy either, since the `github-pages` environment allows only `main` (checked 2026-12-22). So `pages.yml` runs on `workflow_run` when Release completes, and deploys only for a tag's run that succeeded. A pull request's dry run starts it too, and the job is skipped. Every deploy, a push to `main` included, adds the newest release's firmware, since a deploy replaces the whole site. Before the first release it adds nothing and logs "No release yet".
- **The checks before publishing.** `pages.yml` takes the newest release that isn't a draft or a pre-release. It refuses a `version` that isn't 1 to 999999, and an image whose SHA-256 isn't the manifest's, since the Stick would refuse every install of it. It doesn't check the signature: the Release workflow's `verify` job did, and the Stick does.
- **The version.** `version.txt` says 1.3.0, so `main` is ready for the `v1.3.0` tag, which `release.yml` refuses unless the two match. Until the live check, don't USB-flash `main` on the Stick. A Stick on a local 1.3.0 build raises `fwfloor` to 10300, and the real 1.3.0 then reads as up to date and can't install. If that happens, the live check needs a 1.3.1 tag.
- **Checked.** In headless Chrome under the page's CSP, with a fake manifest and a stub MQTT client (`fw_row_check.py`, in a [PR comment](https://github.com/Joseph5105/Custom-Tamagotchi/pull/41#issuecomment-7962352504)): 36 of 36 checks, covering every row state and both exact commands. Three planted bugs each failed it. `pages.yml`'s two steps ran locally with a fake `gh` ([PR comment](https://github.com/Joseph5105/Custom-Tamagotchi/pull/41#issuecomment-7962353098)): no release, a release whose image landed byte for byte as `fw/tama-10300.bin`, and refusals of a wrong SHA-256 and bad versions. The real `gh release list` on this repo returns no release, the "No release yet" path. The normal build grew 5,360 B (1,402,560 to 1,407,920, against `main` 4cf106f), about the 5,373 B the page grew, since the firmware serves the page in Local. It is 71 % of the slot.
- **For the live check.** After the tag, look for the Release run, then a Pages run from `workflow_run` whose log says `Firmware from v1.3.0: fw/tama-10300.bin`. Pages caches for 10 minutes (`max-age=600`), so the page may say "Up to date." for that long. Then, with the Stick Online on USB or at 50 % battery, the page should go from "Update 1.3.0 available." through Install, "Asking the Stick to fetch 1.3.0…" and "Installing 1.3.0…" to "Firmware 1.3.0. Up to date.", with the same pet.

## Milestone 13

### 13a. Spike: can the buzzer speak? ✅

- [x] Builds: a throwaway build (`spike/m13a-buzzer-voice`, 656edd7) that plays one phrase in 8 versions. A plays, B moves on.
- [x] Device: each version plays its full 2.86 s (2,842 to 2,857 ms), and the loop never pauses more than 3 ms (`m13a-timing.log`).
- [x] Review: the operator heard every version as too quiet, the jingles as loud, and chose the SPK2 Hat (§ 17). The pet was back on the normal build, online, right after.

### 13b. The message trip and its storage

- [x] Depends on: 11a.
- [x] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [x] Edits: new `src/messages.cpp` and `include/messages.h` (the chunk header parser and reassembly, pure so they build native, plus the slots in the partition), `net` (the `msg` topic, the bigger buffer, the longer check-in), `web_api` (`notes` and `read` in the state). As built, also new `src/note_store.cpp` (the partition on the Stick), `main` (the check-in waits for a note, `notes=` and `read=` in `[state]`), `input` (the hook's `r`), new `test/test_messages/`, and verify-tamagotchi's `features/messages.md` and `scripts/msg_check.py`.
- [x] Unit: the reassembly cases in the Done-when row.
- [x] Device: new `msg_check.py` sends a note as the page would, with the `phone` login, to the real Stick.

**Notes from 13b.**

- **The chunk.** A 12-byte header, little-endian: `kind` u8, `count` u8, `index` u16, `id` u32, `crc32` u32 (zlib's CRC of the whole note, the same in every chunk). The plan's fields added up to 13 B, and a note needs only 13 chunks, so `count` is a u8. Every chunk but the last carries 1,024 B, the last 416 B. `parseChunk()` refuses a short or long chunk, another kind, a count other than 13, an index past it, the wrong size for the index, and id 0, each with its own `Took` and its own `Msg:` line.
- **The id is never 0.** The state's `read` uses 0 for none, so a chunk with id 0 is refused (`bad id`). 13c's page starts its ids at 1.
- **The slot.** A 32-byte header (`magic`, `seq`, `id`, `crc`, `length`, `at`, `kind`, `read`), then the note. `at` is the Stick's clock when the note came in, not the time it was sent. Chunks go straight into the slot, with no 12.7 KB buffer in RAM, which the heap floor can't spare. Once all 13 are in, the CRC is read back from flash, and only then is the header written, `magic` last on its own. A slot cut off anywhere reads as free. `read` is 0xFF until read, then 0x00, a write that only clears bits. `at` is the Stick's clock, not UTC: M14 moves the state's `at` to UTC and can move this with it.
- **A note starts at chunk 0.** The broker delivers a topic's QoS 1 messages in order, so a later chunk with no note going is one sent again after a reset, of a note whose start is gone. It is an `orphan` and touches no flash. Before, it started a note that could never complete, and with every slot full that erased the oldest kept note. A note's other chunks come in any order.
- **A note with no chunk for 120 s is dropped** (`NOTE_IDLE_MS`). The page sends its 13 chunks back to back, so a whole note takes a second or two. A lost link reconnects 15 s later, then 30 s after that, each try taking up to 9 s, so 120 s covers both tries. A dropped note costs only its own slot, already erased, which the next note takes.
- **Two notes at once.** Two senders interleaved in one persistent session both come in while two slots hold no note. A note that finds no such slot drops the one heard from least recently, never a kept note.
- **3 kept, the oldest goes at completion** (`KEPT`). The verifier found that a note starting with every slot full erased the oldest kept note at chunk 0, so a burst of chunk 0s, or one note cut off, lost a note and replaced it with nothing. A note needs 4 of the 64 KB's 16 sectors, so there is no room for 4 kept notes and a place to assemble the next. So at most 3 are kept, a note comes in only where no kept note is, and once it completes the oldest's `magic` is cleared, a write with no erase. A power cut between the two leaves 4, and `load()` drops the oldest.
- **The start limit** (`START_BURST`, `START_EVERY_MS`). Each chunk 0 with a fresh id cost a 4 KB erase, and the Stick took 18.1 a second, so on USB two sectors reached 100,000 erases in about 3 hours. Now 4 notes start at once, then 1 every 5 minutes, at most 16 in any hour, and a start over that is `throttled` with no flash touched. Free slots are taken in turn. An hour of chunk 0s at 18.1 a second erased one sector 32,581 times on 879ab96 and 15 times now (`test_a_flood_of_note_starts_...`), which puts a sector's life under a flood on USB at about a year, not 3 hours. The limit lives in RAM, so a reset or a deep sleep gives 4 again. On battery the timer wake comes once an hour, so that adds at most 4 starts an hour.
- **`read` names only the newest read note.** After reading note 3 then note 2, it stays note 3's id. 13c's page marks every note sent up to it as read, not each note by itself.
- **Tests.** `test_messages` has 43 cases under AddressSanitizer, on a fake NOR flash that fails the test on a write into a sector not erased: every truncation, every wrong field, every order after chunk 0, duplicates, a conflict, a bad CRC and a write that lands wrong, the ring, a power cut at every flash operation of a fifth note in two orders and two kinds of torn write, a failure at every operation, orphans after a reset, the idle drop at its exact millisecond and across `millis()` wrapping, and id 0. Eight planted bugs in the fixes each failed the suite (PR comment). The verifier's fixes added 11: a flood of starts for an hour, a cut-off note with every place full, starts in turn, kept and unread holding until a note completes, a 4th kept note after a power cut, and the start limit at its exact millisecond, across `millis()` wrapping, at 12 an hour, after a reset, and not spent by redeliveries. Nine more planted bugs each failed it.
- **On the Stick** (test build, `.claude/verify-evidence/msg-check-*.log`, local). Every sub-feature passed across the runs: 13 chunks to `Msg: complete` in 0.74 to 1.54 s. A chunk that only writes takes 2 to 3 ms, one that erases a 4 KB sector 23 to 34 ms, and the last, with the CRC read back and the header, 8 ms. `loop_ms` 45 to 59 after a note, 1.2 to 1.9 s only in the MQTT connect (§ 14). `heap_min` 84,280 to 86,072 B with a note coming in Online. `Notes: 4 kept` loads in 26 ms. A reset after chunk 5: the 7 chunks the broker sent again were each an `orphan`, the notes kept before stayed. With every slot full, 8 orphans left all 4 notes. A note that stopped after chunk 3 was dropped: chunk 4, 122 s later, was an orphan. A note sent while the Stick slept came in at the timer wake, awake 10.1 s.
- **On the Stick after the verifier's fixes** (1ddb060, `msg-check-20261218-235354.log`, local). All 11 sub-features passed. `flood`: 6,286 chunk 0s with fresh ids published in 60 s, of which the Stick took 1,912 (31.9 a second; the broker's queue dropped the rest, a guess). The first 4 were `stored` with 1 sector erased each, and all 1,908 after were `throttled` with 0 erased, in at most 1 ms each. After a reset, `Notes: 3 kept, 3 unread`, `notes=3` and `read=` as before. `loop_ms` 70, `heap_min` 73,604 B. `ring` left `Notes: 3 kept` with the read note gone, and `note-cost` showed `heap_min` 81,132 B and `loop_ms` 59.
- **`heap_block` is 42,996 B with MQTT up**, on `main`'s test build too, and a note doesn't move it. It is the largest free block, under the 60 KB floor that `heap_min` meets. The TLS session is the likely cause (a guess); nothing in 13b allocates.
- **Cost.** Against `main` (bb8e87f): the normal build grew 3,520 B and its static RAM 160 B, the test build 3,500 B and 160 B. The MQTT buffer grew from 512 B to 1,100 B on the heap.
- **The operator's pet.** NVS (0x9000, 20 KB) and the notes' 64 KB of the spiffs partition were copied first. At the end the spiffs copy was written back and read back with the same sha1, the normal build of `main` went back on, the NVS copy was written back and read back with the same sha1 before any boot, and the Stick booted with `Pet: loaded` and `MQTT: up`. The copies were deleted.
- **Still open: risk 10.** The check-in run held a note for a sleeping Stick for about a minute. An hour away is untested.

### 13c. The composer, the bubble, read receipts

- [ ] Depends on: 13b.
- [ ] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [ ] Edits: `data/app.js` and `data/index.html` (the composer, the sticker tray, custom stickers, the sent list with receipts), new `web/stickers/` (also copied to Pages by `pages.yml`), `anim` (the Talk beat), `pet_screen` (💌 and the Read action), new `screens/note_screen`.
- [ ] Unit: the page's renderer turns a known note into a known picture (a golden file), in `page_check.py`.
- [ ] Live: the Done-when row. The test hook gets a key for a built-in note (not `m`, which is minute warp). `[state]` already has `notes=` and `read=` (13b).
- [ ] Perf: drawing a note on the Stick takes under 100 ms.
- [ ] Review: the operator sends a note with stickers and reads it on the Stick.

## Milestone 14

### 14a. Quiet hours and `at` in UTC

- [ ] Depends on: 11c.
- [ ] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [ ] Edits: `settings` (quiet start and end, saved), `screens/settings_screen` (the item), `main` (no care beep or jingle in quiet hours), `sound` (a `soundPlay()` that says whether it may play by itself), `web_api` (`at` in UTC, plus `tz`), `data/app.js` ("last seen" in UTC, her local time beside it).
- [ ] Unit: `quietNow(hour, start, end)`, including 22 to 8 across midnight, and start equal to end meaning off. `stateJson()` with a UTC `at`.
- [ ] Device: the `t` hook warps into and out of quiet hours. `[state]` gains `quiet=0|1`.
- [ ] Live: `page_check.py` runs the page with a time zone 8 h from the fake Stick's and checks "last seen".

### 14b. Setup with only her Wi-Fi

- [ ] Depends on: 14a.
- [ ] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [ ] Edits: `web_api` (empty broker fields keep the saved ones), `net`, `data/index.html` and `data/app.js` (the setup form's wording, the first-run card), `screens/settings_screen` (New egg: built, behind the yes/no question, through `petNewEgg()`), `README.md` (the handoff checklist).
- [ ] You do: add the user `her` and its rules in the EMQX console.
- [ ] Device: `web_check.py` sends a setup with only `ssid`, `pass`, and `tz`, and the Stick reaches the broker with the saved login. New egg is held, and the `[state]` after it shows `stage=Egg` with the same `wifi=`.
- [ ] Live: `online_check.py` logs in as `her`.
- [x] From the 2026-12-22 scan, built in [#44](https://github.com/Joseph5105/Custom-Tamagotchi/pull/44) with native tests. The device runs are the operator's: `regress.py --only held-egg,unreadable-save,power-sleep` and `ota_check.py --only rollback,already-failed,retry`.
  - ✅ **The egg ages in the box.** After New egg, the clock runs, and each hourly wake catches the pet up. A week in transit hatches it and leaves it up to 7 days uncared for, so she unwraps a sick pet heading for Scruffy. *Built: every new egg is held until the first press or phone action ([§ 10](#10--time-saving-and-catch-up)). `petHold()` in `pet`, the `held` key and its release in `main`. New egg here needs only to call `petNew()` through main's `newEgg()`.*
  - ✅ **An unreadable save becomes a new egg.** If `loadPet()` can't decode the `pet` key (a rollback after a `PET_VERSION` bump, or an NVS format change from a newer platform), boot writes a new egg over it. Keep `espressif32` pinned across releases sent over the air. *Built: the bytes go to `petold` first, and a firmware that reads them restores them ([§ 10](#10--time-saving-and-catch-up)). `chooseSave()` in `save_format`, the keys in `storage`. An NVS format change doesn't reach `petold`: the core erases all of NVS before `setup()`. The save mirror covers that case ([§ 10](#10--time-saving-and-catch-up)).*
  - ✅ **A rolled-back version is refused for good.** `fwfail` clears only when that version runs healthy, so a release that rolled back for a passing reason (her router down for 10 minutes) can never install again without a new release. *Built: the install command may say `"retry":true`, and the page's Firmware row offers Try again ([§ 16](#16--updates-over-the-internet-milestone-12)). `parseUpdateCommand()` in `web_api`, `updateInstallRefusal()` in `update`, the row in `data/app.js`. No retry after some hours: the page asks, and she decides.*

### 14c. The dress rehearsal

- [ ] Depends on: 12c, 13c, 14b.
- [ ] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [ ] You do: the handoff checklist, played by the giver on a phone hotspot that stands in for her home. One night on battery with quiet hours on.
- [ ] Live: every step works with no USB cable. A note sent from the giver's login shows, and the page shows "Read ✓". A new release installs. Nothing sounds during quiet hours, and the battery level the next morning is recorded.
- [ ] Review: the giver signs off. Then it's ready to wrap.


## Milestone 15

### 15a. Sound through the SPK2 Hat

- [x] Depends on: the Hat arriving (installed 2026-12-26). 14b turned out not to be needed first.
- [ ] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [x] Edits: `main` turns the Hat on for good, new `adpcm` and `voice`, `tools/voice_encode.py`. The Hat can't be detected (Notes from 15a), so the gift always has it on, and without it the Stick is silent (the operator's call, in 15b).
- [x] Device: the Done-when row. On the Stick the three spike clips each played their full 4.9 s with `dry 0`, `loop_max` 28 to 29 ms, and `heap_min` 65,468 B.
- [x] Review: the operator heard the clips through the Hat and chose 12 kHz (2026-12-26).

**Notes from 15a (spike).** Built on `feat/m15-voice` (#45). Checked on the Stick on 2026-12-26, see the checklist above.

- **The Hat is always on.** `cfg.external_speaker.hat_spk2 = true` in `setup()` makes `M5.Speaker` an I²S output on G25 (data), G26 (bit clock), and G0 (word select), at 48 kHz. The Hat has no I²C, so the firmware can't tell whether it is there. Every sound goes to the Hat, and the buzzer on G2 is never used. `src/sound.cpp` is unchanged, since it only calls `M5.Speaker`. So the Done-when row's old "with it off they play on the buzzer" couldn't hold: without the Hat the Stick is silent. The operator's call, in 15b: the gift always has the Hat, and the row says so now.
- **The clip.** IMA ADPCM, mono, 4 bits a sample, in `include/adpcm.h`. A 12-byte header, little-endian: `magic` "IMA1", `rate` u32 (8,000 to 16,000 Hz), `samples` u32. Then blocks of Microsoft's IMA ADPCM layout (WAV format 0x11): sample 0 as i16, the step index as u8 (0 to 88), a zero byte, then a nibble for each later sample, two to a byte, the earlier in the low 4 bits. A whole block is 256 B and 505 samples. The last block holds the rest, 4 + m / 2 bytes for m samples. Each block starts from its own header, so a damaged block can't spread, and blocks decode in any order.
- **One decoding.** The decoder uses the IMA reference's adds and shifts, not a multiply, and clamps. `tools/voice_encode.py` keeps its state with that same arithmetic, so the clip it writes plays exactly as it predicts. 15b's page encoder must use it too. Any encoder may choose its nibbles its own way. `voice_encode.py --check` decodes the clip with ffmpeg's `adpcm_ima_wav`, an IMA decoder written by others, and every sample of the three spike clips matched. `test_adpcm` checks the Stick's decoder against hand-worked samples and against a clip from `voice_encode.py` (`test/test_adpcm/make_vectors.py`).
- **The encoder.** `tools/voice_encode.py in.aiff out.ima --rate 12000` reads 16-bit WAV or AIFF, mixes to mono, resamples with a windowed-sinc low-pass at 0.45 of the lower rate, and scales the peak to -1 dBFS. `--preview out.wav` writes what the Stick will play, to hear on the Mac first.
- **Playback** (`src/voice.cpp`). The loop decodes 3 blocks at a time into one of two buffers of 1,515 samples and queues it with `M5.Speaker.playRaw()` on channel 0. A buffer is refilled only once `isPlaying(0)` says the speaker has let it go, so the loop never waits for the speaker. The next buffer gives the loop 95 ms at 16 kHz, plus the speaker's 43 ms of I²S buffers, before the voice runs dry. The buffers take 6,060 B of heap while a clip plays and are freed when it ends. The volume setting applies, as it does to the jingles. A jingle's rest calls `M5.Speaker.stop()`, which cuts the voice for a moment. `test_voice` plays clips through a model of the speaker's two-slot queue.
- **The spike.** `say` read "Hi, it's me. I miss you so much, and I hope your day is going great. Talk soon!" (4,964 ms), encoded at three rates into `assets/voice/`. The test build embeds them, and the hook's `1`, `2`, and `3` play them. Each prints `Voice: play <rate> Hz, <samples> samples, <ms> ms, <bytes> B, vol <0-255>`, then at the end `Voice: done <rate> Hz, <ms> ms after play, loop_max <ms> ms, dry <n>`. `loop_max` is the longest gap between two loops while it played, and `dry` counts the times the speaker ran out mid-clip, each a gap you can hear.

| Key | Rate | Samples | Clip | Per second | Fits in 64 KB | SNR |
|---|---|---|---|---|---|---|
| `1` | 8 kHz | 39,716 | 20,147 B | 4,055 B | 16.1 s | 16.8 dB |
| `2` | 12 kHz | 59,574 | 30,212 B | 6,083 B | 10.8 s | 19.0 dB |
| `3` | 16 kHz | 79,432 | 40,281 B | 8,111 B | 8.1 s | 22.1 dB |

"Fits in 64 KB" leaves room for a 32-byte slot header like a note's and the clip's 12-byte header. SNR is the decoded clip against the resampled input, from `--check`. 64 KB is one clip with no room beside it to assemble the next. If 15b keeps two clips of 32 KB, each holds 4.0 s at 16 kHz, 5.4 s at 12 kHz, or 8.1 s at 8 kHz. A 64 KB clip is 64 chunks on the `msg` topic, against a note's 13 (risk 10).

- **Cost.** Against `main` (9d92d4e), the normal build grew 1,056 B (71 % of the slot) and its static RAM 40 B. The test build grew 92,384 B (76 %), of which the three clips are 90,640 B.
- **Still open, for the Stick.** The operator listens to `1`, `2`, and `3` and a jingle through the Hat at each volume, and picks a rate. Each `Voice: done` line should show `dry 0`, and an end within about 50 ms of the clip's length: the speaker reads the last buffer 43 ms before it sounds, and the loop sees that up to one loop later. Not yet measured: `heap_min` while a clip plays, and the Hat's draw while the Stick sleeps.

### 15b. Voice messages

- [x] Depends on: 15a. 13c's bubble and Read aren't built yet, so the voice's speech bubble and Listen stand on their own.
- [x] Security: `tools/security-check.py --secrets` passes, and the seven questions in verify-tamagotchi's `features/security.md` are answered with evidence in the PR.
- [x] Edits: `messages` (`kind` 2 and the voice slot), new `src/voice_store.cpp`, `net` and `web_api` (the state's `voice` and `heard`), `data/app.js` and `data/index.html` (record, resample, preview, send, receipts), `anim` (Talk with the clip's loudness), `pet_screen` (the bubble and Listen), `main` (the chime, the check-in, the hook).
- [x] Device: `v` and `l` on the test build (2026-12-26). 29 chunks stored and 1 complete, `Voice: new`, then Listen played 4,964 ms with `dry 0` and `loop_max` 29 ms, and `heard=` matched. A reset kept the voice as heard. A second voice replaced it. A shot during play showed `scene=talk mouth=open`.
- [x] Live: `voice_check.py` through EMQX as `phone`: delivered 5.5 s after the first chunk, heard, and a redelivery stored nothing (30 duplicates, 0 erased). Sent while the Stick slept (fast power), it arrived at the next timer check-in, all 30 chunks within 2 s, and the check-in ended at 5.8 s.
- [x] Review: the operator recorded a 2.7 s message on the Pages URL from a phone. It arrived as 17 chunks, and Listen played it three times through the Hat with `dry 0` (2026-12-26). The voice came in while the screen was off, so it didn't chime, as designed.

**Notes from 15b.** Built on `feat/m15-voice` (#45). Checked on the Stick, through EMQX, and from a phone on 2026-12-26, see the checklist above. The design is in § 17 under "Voice".

- **Where it lives** (`include/messages.h`, `src/messages.cpp`). `Voices` is plain C++ like `Notes`, on the same `NoteFlash`, so `test_voices` runs it on a fake flash that can cut the power at any write or erase. `src/voice_store.cpp` gives it the partition's second 64 KB, and maps that 64 KB into memory once at boot, so a clip plays straight from flash with no 64 KB buffer. Writes and erases through `esp_partition_*` keep the mapping's cache in step, and Listen checks the CRC through the mapping before it plays.
- **The slot at either end.** One region can't hold a 10.7 s voice and keep the old one whole while the new one comes in. Putting the new voice at the end the kept one isn't at keeps the old one for every voice up to 5.3 s, and for longer ones until the new voice's erases reach it. `test_voices` checks both, a power cut at every step, and that two whole voices after a cut keep the newer.
- **The state** gains `"voice"` and `"heard"` after `"read"`, as numbers. `[state]` gains `voice=<id hex>` and `heard=<id hex>` after `held=`. The state goes out again when either changes.
- **The Talk beat.** `voice.cpp` keeps the mean loudness of the last 8 blocks it decoded, and `voiceLevel()` picks the block the speaker is at by the clock. `talkFace()` opens the mouth at 1,500 or more: in the spike's clip, speech runs 1,500 to 8,600 and the pauses stay under 800, which opens it on 64 of 118 blocks.
- **A clip stopped at once.** `voiceStop()` stops the speaker's channel and queues nothing more, and its buffers are freed 100 ms later, after the speaker has let them go. An erase under the playing clip calls it.
- **The page's encoder.** It ports `voice_encode.py`'s resample, peak, and encoder to JavaScript, and Python's compensated `sum()` with them (Python 3.12 and later). For the same samples the clips are byte for byte the same. From a recording, the floats differ in the last bits only through the browser's `Math.sin` and `Math.cos`, and the 16-bit samples come out the same at 48 and 44.1 kHz. The longest recording takes about 40 ms to encode in Chrome on the Mac. `voice_page_check.py` checks it all in headless Chrome with a fake microphone.
- **The hook.** `v` sends the 12 kHz spike clip as a voice message, one chunk a loop, through the same code as MQTT. `l` is Listen. Serial prints `Msg: <took>, voice chunk <i> of <id>, <n> B, <ms> ms, <k> erased, voice=<id>` for each chunk, `Voice: new <id>, chime` when one completes, and `Voice: listen <id>, heard=<id>` when she listens.
- **Cost.** Against 15a (ae9ffce), both builds grew 21,616 B: the page the Stick serves is 15,544 B of it (`app.js` 20,132 to 35,242 B), and the firmware 6,072 B. The normal build is 72 % of the slot, the test build 77 %. Static RAM grew 144 B in the normal build. A clip plays from the mapping, so the heap while one plays is 15a's 6,060 B of buffers.
- **msg_check.py's** `refused` case sent kind 2 as a bad kind. Kind 2 is a voice now, so it sends kind 3.
- **Still open.** On the Stick: the mapping's cache after an erase, the chunks' flash time, `heap_min` while a clip plays, the Talk beat by eye, the chime, and a check-in taking 64 chunks. On phones: Safari's recording through `decodeAudioData`, a 12 kHz `AudioBuffer`, and the silent switch. On EMQX: 64 queued chunks for a sleeping Stick (risk 10).

---

# Part D: Reference

The project's files, the roadmap, and the commands you run.

## 20. 📁 Project Files: Current and Planned

Every folder and file in the repo, grouped by job. Green and blue boxes exist. Purple is planned, with the milestone that adds it. README.md's Project Structure has a one-line note for each file.

```mermaid
flowchart TD
    ROOT["📁 Custom-Tamagotchi/"]
    ROOT --> INI["⚙️ platformio.ini · version.txt<br/>envs: m5stick-c, m5stick-c-test, native"]
    ROOT --> SRC["📁 src/"]
    SRC --> CORE["main.cpp · input.cpp · display.cpp<br/>settings.cpp · storage.cpp · save_format.cpp<br/>clock.cpp · power.cpp · sound.cpp"]
    SRC --> RULES["pet.cpp · anim.cpp · web_api.cpp<br/>plain C++, tested on the Mac"]
    SRC --> NETF["net.cpp<br/>Local, Online, MQTT"]
    SRC --> UPD["update.cpp · update_ota.cpp<br/>update_crypto_psa.cpp · update_crypto_native.cpp"]
    SRC --> MSG["messages.cpp · note_store.cpp · voice_store.cpp<br/>adpcm.cpp · voice.cpp"]
    SRC --> SCR["📁 screens/<br/>pet_screen · stats_screen · settings_screen<br/>setup_prompt · update_screen"]
    SRC -.-> NOTE["screens/note_screen<br/>13c"]
    ROOT --> INC["📁 include/<br/>a header for each module, plus sprites.h,<br/>broker_ca.h · pages_ca.h · update_key.h · watched_tls.h"]
    ROOT --> LIB["📁 lib/PubSubClient/<br/>the vendored MQTT client"]
    ROOT --> TEST["📁 test/<br/>test_pet · test_save · test_calendar · test_idle · test_web<br/>test_http · test_mqtt_frame · test_anim · test_update · test_messages<br/>test_adpcm · test_voice · test_voices"]
    ROOT --> DATA["📁 data/<br/>index.html · app.js<br/>in firmware.bin and on Pages"]
    ROOT --> WEB["📁 web/<br/>mqtt.min.js, Pages only"]
    WEB -.-> STK["web/stickers/<br/>13c"]
    ROOT --> TOOLS["📁 tools/<br/>shot.py · check-firmware.sh · security-check.py<br/>version and key scripts · doc checks"]
    ROOT --> GHA["📁 .github/workflows/<br/>ci.yml · pages.yml · release.yml"]
    ROOT --> SKILL["📁 .claude/skills/verify-tamagotchi/<br/>drives the real Stick"]
    ROOT --> DOC["📄 ARCHITECTURE.md · README.md"]

    classDef done fill:#166534,stroke:#4ade80,color:#fff
    classDef cfg fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef future fill:#6b21a8,stroke:#c084fc,color:#fff
    class CORE,RULES,NETF,UPD,MSG,SCR,LIB,TEST,DATA,WEB,TOOLS,GHA,SKILL done
    class INI,ROOT,SRC,INC,DOC cfg
    class NOTE,STK future
```

<details>
<summary>The same map as drawn after milestone 10</summary>

```mermaid
flowchart TD
    ROOT["📁 Custom-Tamagotchi/"]
    ROOT --> INI["⚙️ platformio.ini ✅<br/>envs: m5stick-c, m5stick-c-test, native"]
    ROOT --> SRC["📁 src/"]
    SRC --> MAIN["main.cpp ✅<br/>conductor: screen table, save timing"]
    SRC --> INP["input.cpp ✅ · display.cpp ✅"]
    SRC --> SET["settings.cpp ✅<br/>values + NVS save"]
    SRC --> PETD["pet.cpp ✅<br/>decay, growth, catch-up, action rules"]
    SRC --> SAVE["clock.cpp ✅ · storage.cpp ✅<br/>save_format.cpp ✅"]
    SRC --> PWRC["power.cpp ✅<br/>idle timers, backlight, deep sleep"]
    SRC --> SND["sound.cpp ✅<br/>melody player, jingles"]
    SRC --> PETC["net.cpp ✅ · web_api.cpp ✅<br/>Wi-Fi, web server, action queue"]
    SRC --> SCR["📁 screens/ ✅<br/>pet_screen · stats_screen · settings_screen · setup_prompt"]
    ROOT --> INC["📁 include/<br/>sprites.h ✅ · settings.h ✅ · input.h ✅<br/>screen.h ✅ · display.h ✅ · pet.h ✅<br/>clock.h ✅ · storage.h ✅ · save_format.h ✅ · calendar.h ✅<br/>power.h ✅ · idle.h ✅ · sound.h ✅<br/>net.h ✅ · web_api.h ✅"]
    ROOT --> TEST["📁 test/ ✅<br/>test_pet · test_save · test_calendar · test_idle · test_web<br/>test_http · test_mqtt_frame · test_anim<br/>native unit tests"]
    ROOT --> DATA["📁 data/ ✅<br/>the web page, built into firmware.bin"]
    ROOT --> DOC["📄 ARCHITECTURE.md · README.md"]
    SRC --> ANIM["anim.cpp (M9)<br/>scenes, sceneAt()"]
    ROOT --> TOOLS["📁 tools/ ✅<br/>shot.py · check-firmware.sh"]
    ROOT --> WEB["📁 web/<br/>mqtt.min.js (M10, Pages only)"]
    ROOT --> GHA["📁 .github/workflows/<br/>pages.yml (M10)"]

    classDef done fill:#166534,stroke:#4ade80,color:#fff
    classDef cfg fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef future fill:#6b21a8,stroke:#c084fc,color:#fff
    class MAIN,INP,SET,PETD,SAVE,PWRC,SND,SCR,TEST,PETC,DATA,TOOLS done
    class INI,ROOT,SRC,INC,DOC cfg
    class ANIM,WEB,GHA future
```

✅ = exists today. Purple = planned in milestones 9 and 10.

This older map is kept for the record. Its purple boxes, `anim.cpp`, `web/`, and `.github/workflows/`, all exist now.

</details>

---

## 21. 🚀 Where This Is Going

The roadmap from the first upload to the gift. Green is done, orange is partly built, and blue is planned. The [milestone status](#milestone-status) table is the source of truth, part by part.

```mermaid
flowchart LR
    M0["✅ 0. Hello, pet!"]
    M1["✅ 1. Sprite"]
    M2["✅ 2. Idle animation<br/>+ 2b Settings"]
    M3["✅ 3. Screens +<br/>action bar"]
    M4["✅ 4. Pet model +<br/>stats + native tests"]
    M5["✅ 5. Save +<br/>RTC catch-up"]
    M6["✅ 6. Dim, screen off,<br/>deep sleep"]
    M7["✅ 7. Evolution<br/>+ sound"]
    M8["✅ 8. 📡 Wi-Fi app"]
    M9["✅ 9. 🎬 Action scenes<br/>fish, ball, bubbles"]
    M10["✅ 10. 🌍 Online play<br/>GitHub Pages + EMQX"]
    M11["✅ 11. 🛡️ Security<br/>hardening"]
    M12["🟡 12. 📦 Updates over<br/>the internet<br/>12a, 12b, 12c built,<br/>first install waits for v1.3.0"]
    M13["🟡 13. 💌 Notes with<br/>emoji + stickers<br/>13b built, 13c planned"]
    M14["⬜ 14. 🎁 Ready<br/>to give"]
    M15["⬜ 15. 🎙️ Voice<br/>SPK2 Hat"]
    M0 --> M1 --> M2 --> M3 --> M4 --> M5 --> M6 --> M7 --> M8
    M8 --> M9
    M8 --> M10
    M9 --> M11
    M10 --> M11 --> M12
    M11 --> M13
    M12 --> M14
    M13 --> M14
    M14 --> M15

    classDef done fill:#166534,stroke:#4ade80,color:#fff
    classDef next fill:#c2410c,stroke:#fdba74,color:#fff
    classDef later fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class M0,M1,M2,M3,M4,M5,M6,M7,M8,M9,M10,M11 done
    class M12,M13 next
    class M14,M15 later
```

<details>
<summary>The same roadmap as drawn after milestone 10</summary>

```mermaid
flowchart LR
    M0["✅ 0. Hello, pet!"]
    M1["✅ 1. Sprite"]
    M2["✅ 2. Idle animation<br/>+ 2b Settings"]
    M3["✅ 3. Screens +<br/>action bar"]
    M4["✅ 4. Pet model +<br/>stats + native tests"]
    M5["✅ 5. Save +<br/>RTC catch-up"]
    M6["✅ 6. Dim, screen off,<br/>deep sleep"]
    M7["✅ 7. Evolution<br/>+ sound"]
    M8["✅ 8. 📡 Wi-Fi app"]
    M9["9. 🎬 Action scenes<br/>fish, ball, bubbles"]
    M10["10. 🌍 Online play<br/>GitHub Pages + EMQX"]
    M11["11. 🛡️ Security<br/>hardening"]
    M12["12. 📦 Updates over<br/>the internet"]
    M13["13. 💌 Notes with<br/>emoji + stickers"]
    M14["14. 🎁 Ready<br/>to give"]
    M15["15. 🎙️ Voice<br/>(SPK2 Hat)"]
    M0 --> M1 --> M2 --> M3 --> M4 --> M5 --> M6 --> M7 --> M8
    M8 --> M9
    M8 --> M10
    M9 --> M11
    M10 --> M11 --> M12
    M11 --> M13
    M12 --> M14
    M13 --> M14
    M14 --> M15

    classDef done fill:#166534,stroke:#4ade80,color:#fff
    classDef next fill:#c2410c,stroke:#fdba74,color:#fff
    classDef later fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class M0,M1,M2,M3,M4,M5,M6,M7,M8,M9,M10 done
    class M11,M12,M13,M14,M15 next
```

In this older drawing, orange marked milestones 11 to 15 as next.

</details>

---

## 22. 🧰 Command Cheat Sheet

| Do this | Command (in VS Code terminal) |
|---|---|
| 🔨 Build only | `~/.platformio/penv/bin/pio run` |
| ⬆️ Build + upload | `~/.platformio/penv/bin/pio run -t upload` |
| 🧪 Upload the test build | `~/.platformio/penv/bin/pio run -e m5stick-c-test -t upload` |
| 🧪 Run native unit tests (M4+) | `~/.platformio/penv/bin/pio test -e native` |
| 💾 Copy the settings and pet save off the Stick | `~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> read-flash 0x9000 0x5000 nvs.bin` (`write-flash 0x9000 nvs.bin` puts it back) |
| 👀 Watch Serial output | `~/.platformio/penv/bin/pio device monitor` (Ctrl+C to quit) |
| 🔍 Read chip info | `~/.platformio/penv/bin/pio pkg exec -p tool-esptoolpy -- esptool.py flash_id` |
| 🧹 Clean build | `~/.platformio/penv/bin/pio run -t clean` |
