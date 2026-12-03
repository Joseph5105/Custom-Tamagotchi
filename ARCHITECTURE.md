# 🐣 Custom Tamagotchi: How Everything Works

> **Viewing in color:** open this file and press **Cmd+Shift+V** (Markdown Preview).
> VS Code's built-in preview does not draw the diagrams. Install the extension
> **"Markdown Preview Mermaid Support"** (by Matt Bierner) and they render in full color.
> GitHub also renders them automatically.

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

## 1. 🗺️ The Big Picture

```mermaid
flowchart LR
    subgraph MAC["💻 YOUR MAC"]
        VS["VS Code<br/>+ PlatformIO"]
        SRC["src/main.cpp<br/>(your pet code)"]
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

**In one sentence:** you write C++ in `main.cpp`, PlatformIO compiles it into `firmware.bin`, esptool sends it over USB into the Stick's flash memory, and the ESP32 runs it every time it powers on.

---

## 2. 🔄 What Happens When You Hit "Upload"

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
    VS->>C: Compile main.cpp + libraries
    C-->>VS: firmware.elf → firmware.bin (~515 KB)
    VS->>E: Send firmware.bin
    E->>S: Wiggle DTR/RTS lines → reboot into bootloader mode
    E->>S: Write data @ 1,500,000 baud
    E->>S: Verify hash ✅
    E->>S: Hard reset (RTS pin)
    S->>S: Boot → run setup() → loop() forever
    S-->>You: 📺 "Hello, pet!"
```

---

## 3. 🧠 What the Code Is Doing (`src/main.cpp`)

```mermaid
flowchart TD
    PWR(["🔋 Power on / reset"]) --> BOOT["ESP32 bootloader<br/>loads program from flash"]
    BOOT --> SETUP

    subgraph SETUP["setup() · runs ONCE"]
        direction TB
        S1["M5.begin(cfg)<br/>detects board, starts screen,<br/>power chip, speaker, buttons"]
        S2["Serial.begin(115200)<br/>opens the USB debug channel"]
        S3["Rotate screen sideways<br/>clear black · white text · size 2"]
        S4["Print 'Hello, pet!'"]
        S1 --> S2 --> S3 --> S4
    end

    SETUP --> LOOP

    subgraph LOOP["loop() · runs FOREVER (~100× per second)"]
        direction TB
        L1["M5.update()<br/>read button states"]
        L2{"Front button A<br/>pressed?"}
        L3["🔊 2000 Hz beep 100 ms<br/>print 'Beep!'"]
        L4{"Side button B<br/>pressed?"}
        L5["🔊 1000 Hz beep 100 ms<br/>print 'Boop!'"]
        L6{"Text near<br/>bottom?"}
        L7["Clear screen,<br/>cursor to top"]
        L8["delay(10 ms)"]
        L1 --> L2
        L2 -- yes --> L3 --> L4
        L2 -- no --> L4
        L4 -- yes --> L5 --> L6
        L4 -- no --> L6
        L6 -- yes --> L7 --> L8
        L6 -- no --> L8
        L8 --> L1
    end

    classDef power fill:#991b1b,stroke:#f87171,color:#fff
    classDef brain fill:#c2410c,stroke:#fdba74,color:#fff
    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef input fill:#a16207,stroke:#fde047,color:#fff
    classDef out fill:#6b21a8,stroke:#c084fc,color:#fff
    class PWR power
    class BOOT brain
    class S1,S2,S3,S4,L8 code
    class L1,L2,L4,L6 input
    class L3,L5,L7 out
```

> 💡 **Key idea:** every microcontroller program has this shape. `setup()` prepares
> everything once, then `loop()` repeats forever. Your Tamagotchi will be the same:
> the loop checks buttons, updates hunger and happiness timers, and redraws the pet.

---

## 4. 🔧 Hardware: What's Inside the Stick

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
| 🟧 | **Flash** | 4 MB ✅ (your app partition: 1.25 MB) | Program, sprites, sound clips, save data |
| 🟧 | **RAM** | 520 KB (327 KB usable, 29 KB used now) ✅ | Room for game state and frame buffers |
| 🟧 | **Crystal** | 40 MHz ✅ | Internal timing |
| 🟧 | **Wireless** | Wi-Fi 2.4 GHz + Bluetooth ✅ | Future companion web app |
| 🟪 | **Screen** | 1.14″ TFT, 135×240, ST7789V2 | Draw 32×32 sprites scaled ×3 for a retro look |
| 🟪 | **Buzzer** | Passive piezo | Beeps, jingles, rough sound clips |
| 🟪 | **IR LED** | Transmitter | Fun extra: "talk" to TVs or other pets |
| 🟨 | **Buttons** | A (front), B (side), Power | Select / confirm / cancel |
| 🟨 | **Clock** | BM8563 RTC | Pet ages and gets hungry while asleep |
| 🟨 | **Mic** | SPM1423 PDM | Could record sounds or react to noise |
| 🟥 | **Power** | AXP192 PMIC + 120 mAh LiPo | Charge with USB-C, use deep sleep to save battery |
| ⬛ | **Not on SE** | No motion sensor (IMU) | No "shake to play" |

✅ = read directly from **your** device with `esptool flash_id` or from the build output.
Everything else comes from M5Stack's M5StickC Plus documentation. Pin numbers are the standard Plus pinout.

---

## 5. 💾 How the 4 MB of Flash Is Used

```mermaid
flowchart LR
    A["🟧 Bootloader<br/>+ partition table"] --> D["🟨 NVS · 20 KB<br/>Preferences storage<br/>(pet save data)"]
    D --> B["🟩 YOUR APP<br/>1.25 MB slot<br/>(515 KB used = 39%)"]
    B --> C["🟦 2nd app slot<br/>1.25 MB<br/>(for over-the-air updates)"]
    C --> E["🟪 SPIFFS / LittleFS<br/>~1.4 MB files<br/>(sprites, sound clips)"]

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

---

## 6. 📁 Project Files: Who Does What

```mermaid
flowchart TD
    ROOT["📁 Custom-Tamagotchi/"]
    ROOT --> INI["⚙️ platformio.ini<br/>board, libraries, upload speed"]
    ROOT --> SRC["📁 src/"]
    SRC --> MAIN["🟩 main.cpp<br/>YOUR PET CODE"]
    ROOT --> INC["📁 include/<br/>future: sprites.h, pet.h"]
    ROOT --> LIB["📁 lib/<br/>future: your own modules"]
    ROOT --> PIO["📁 .pio/ (auto · don't edit)"]
    PIO --> BUILD["build/m5stick-c/firmware.bin"]
    PIO --> DEPS["libdeps/ M5Unified, M5GFX"]
    ROOT --> DOC["📄 ARCHITECTURE.md<br/>(this file)"]

    classDef code fill:#166534,stroke:#4ade80,color:#fff
    classDef cfg fill:#1e3a8a,stroke:#60a5fa,color:#fff
    classDef auto fill:#374151,stroke:#9ca3af,color:#fff
    classDef future fill:#6b21a8,stroke:#c084fc,color:#fff
    class MAIN code
    class INI,ROOT,SRC,DOC cfg
    class PIO,BUILD,DEPS auto
    class INC,LIB future
```

---

## 7. 🚀 Where This Is Going

```mermaid
flowchart LR
    M0["✅ 0. Hello, pet!<br/>buttons + beeps"]
    M1["1. Sprite<br/>on screen"]
    M2["2. Idle<br/>animation"]
    M3["3. Menu<br/>Feed/Play/Clean/Sleep"]
    M4["4. Stats +<br/>timers"]
    M5["5. Save +<br/>RTC catch-up"]
    M6["6. Deep sleep<br/>battery life"]
    M7["7. Evolution<br/>+ sounds"]
    M8["8. 📡 Wi-Fi<br/>companion app"]
    M0 --> M1 --> M2 --> M3 --> M4 --> M5 --> M6 --> M7 --> M8

    classDef done fill:#166534,stroke:#4ade80,color:#fff
    classDef next fill:#c2410c,stroke:#fdba74,color:#fff
    classDef later fill:#1e3a8a,stroke:#60a5fa,color:#fff
    class M0 done
    class M1 next
    class M2,M3,M4,M5,M6,M7,M8 later
```

---

## 8. 🧰 Command Cheat Sheet

| Do this | Command (in VS Code terminal) |
|---|---|
| 🔨 Build only | `~/.platformio/penv/bin/pio run` |
| ⬆️ Build + upload | `~/.platformio/penv/bin/pio run -t upload` |
| 👀 Watch Serial output | `~/.platformio/penv/bin/pio device monitor` (Ctrl+C to quit) |
| 🔍 Read chip info | `~/.platformio/penv/bin/pio pkg exec -p tool-esptoolpy -- esptool.py flash_id` |
| 🧹 Clean build | `~/.platformio/penv/bin/pio run -t clean` |
