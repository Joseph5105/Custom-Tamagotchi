# 🐣 Custom Tamagotchi

A virtual pet built from scratch for the **M5StickC Plus SE** (ESP32), written in C++ with PlatformIO and VS Code.

For diagrams of how the system works and the full hardware specs, see **[ARCHITECTURE.md](ARCHITECTURE.md)**.

---

## Status

| Milestone | State |
|---|---|
| 0. Toolchain + "Hello, pet!" (text, both buttons, buzzer) | ✅ Done |
| 1. Sprite on screen (orange kitten, `include/sprites.h`) | ✅ Done |
| 2. Idle animation (bob, hop on A, blink on B) | ✅ Done |
| 2b. Settings screen (brightness, volume, battery, clock, device info) | ✅ Done |
| 3. Menu (Feed / Play / Clean / Sleep / Stats) | ⏭️ Next |
| 4. Stats + decay timers | ⬜ |
| 5. Save data (Preferences) + RTC catch-up | ⬜ |
| 6. Deep sleep / battery life | ⬜ |
| 7. Evolution, jingles, sound clips | ⬜ |
| 8. Wi-Fi companion web app | ⬜ |

---

## Controls

| Screen | Button | Does |
|---|---|---|
| 🐱 Pet | **A** (front), short press | Kitten hops |
| 🐱 Pet | **B** (right side) | Kitten blinks |
| 🐱 Pet | **PWR** (left side), click | Squeak |
| 🐱 Pet | **Hold A** for 1 s | Open ⚙️ Settings |
| ⚙️ Settings | **B** | Move to the next item |
| ⚙️ Settings | **A** | Change the selected item (brightness 20–100%, volume Off/Low/Med/High) |
| ⚙️ Settings | **Hold A** or click **PWR** | Save and return to the kitten |
| Any | **Hold PWR** ~6 s | Turn off |

The Settings screen also shows live **battery %/voltage, charging state, clock time/date, uptime, free RAM and chip model**.
The same info prints once a second to `pio device monitor` while Settings is open.
Brightness and volume are saved to flash and come back after a power-off.

---

## Requirements

**Hardware**
- M5StickC Plus SE (ESP32-PICO-D4, 4 MB flash)
- USB-C cable that carries **data**, not a charge-only one

**Software**
- [VS Code](https://code.visualstudio.com/)
- **PlatformIO IDE** extension. It installs the compiler, esptool, and libraries by itself.
- Optional: the **Markdown Preview Mermaid Support** extension, to view the diagrams in `ARCHITECTURE.md`
- USB driver: macOS includes it. If the Stick doesn't show up as a port, get the driver from M5Stack's docs.

---

## Getting Started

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

Expected result: the screen shows **"Hello, pet!"**. Button A (front) beeps and prints "Beep!". Button B (side) beeps lower and prints "Boop!".

> **Tip:** to type `pio` instead of the full path, add this line to `~/.zshrc` and open a new terminal:
> ```bash
> export PATH="$HOME/.platformio/penv/bin:$PATH"
> ```
> The commands below assume you did this.

---

## Everyday Commands

| Task | Command | VS Code UI |
|---|---|---|
| Build only (check for errors) | `pio run` | ✓ icon, top-right of the editor or the bottom bar |
| Build + upload | `pio run -t upload` | → icon |
| Serial monitor (see `Serial.println`) | `pio device monitor` (Ctrl+C to quit) | 🔌 plug icon |
| Upload, then watch the monitor | `pio run -t upload && pio device monitor` | |
| Clean build files | `pio run -t clean` | 🗑️ in Project Tasks |
| Chip / flash info | `pio pkg exec -p tool-esptoolpy -- esptool.py flash_id` | |

If you can't find the toolbar icons, open the **PlatformIO sidebar** (the ant-head icon) and go to **Project Tasks → m5stick-c → General**.

**Typical loop:** edit `src/main.cpp` → save (Cmd+S) → `pio run -t upload` → look at the Stick, or watch `pio device monitor`.

> ⚠️ Close the serial monitor before uploading. Only one program can use the USB port at a time.

---

## Project Structure

```
Custom-Tamagotchi/
├── platformio.ini     # Board, framework, libraries, upload/monitor speed
├── src/
│   ├── main.cpp       # Entry point: setup() runs once, loop() runs forever (pet screen)
│   └── settings.cpp   # Settings screen + saved preferences
├── include/
│   ├── sprites.h      # Kitten pixel art + color palette
│   └── settings.h     # Settings API
├── assets/            # Preview images
├── lib/               # Your own modules/libraries (optional)
├── .pio/              # Build output + downloaded libraries (auto-made, git-ignored)
├── ARCHITECTURE.md    # Diagrams + hardware specs
└── README.md          # This file
```

### Configuration (`platformio.ini`)

```ini
[env:m5stick-c]
platform = espressif32
board = m5stick-c          # Covers the Plus / Plus SE
framework = arduino
upload_speed = 1500000     # Lower this to 115200 if uploads fail
monitor_speed = 115200     # Must match Serial.begin() in code
lib_deps = m5stack/M5Unified   # Pulls in M5GFX as well
```

To add a library, append it to `lib_deps`. PlatformIO downloads it on the next build.

---

## Hardware Quick Reference

| Thing | How to use it in code (M5Unified) |
|---|---|
| Screen, 240×135 when rotated | `M5.Display.setRotation(1)`, `fillScreen()`, `drawBitmap()`, `println()` |
| Button A (front) | `M5.BtnA.wasPressed()`, `.isPressed()`, `.wasHold()` |
| Button B (side) | `M5.BtnB.wasPressed()` |
| Power button | `M5.BtnPWR.wasClicked()` |
| Buzzer | `M5.Speaker.tone(freqHz, ms)`, `M5.Speaker.playRaw(...)` for clips |
| Real-time clock | `M5.Rtc.getDateTime()` / `setDateTime()` |
| Battery | `M5.Power.getBatteryLevel()`, `M5.Power.isCharging()` |
| Save data | `#include <Preferences.h>`, `prefs.putInt("hunger", h)` |
| Sleep | `M5.Power.deepSleep(us)` or `esp_deep_sleep_start()` |

⚠️ Always call `M5.update()` once per `loop()`, or button presses won't register.

Full specs and pinout are in [ARCHITECTURE.md § Hardware](ARCHITECTURE.md#4--hardware-whats-inside-the-stick).

---

## Development Guidelines

- **Never block the loop.** Use `millis()` timers instead of long `delay()` calls, so buttons and animations stay responsive.
  ```cpp
  static uint32_t last = 0;
  if (millis() - last > 1000) { last = millis(); /* tick stats */ }
  ```
- **Keep `main.cpp` thin** as the project grows. Planned split:
  - `include/sprites.h`: bitmap arrays (made with Piskel → image2cpp)
  - `src/pet.cpp` / `include/pet.h`: stats, state machine, evolution rules
  - `src/ui.cpp`: drawing and menus
  - `src/sound.cpp`: tunes and clips
  - `src/net.cpp`: Wi-Fi web app (later)
- **Sprites:** draw at 16×16 or 32×32 and scale ×3 when drawing to the screen. Store them as `const` arrays so they live in flash, not RAM.
- **Save sparingly.** Flash wears out with heavy writing, so save pet state every few minutes or on sleep, not every loop.
- **Watch the budget.** `pio run` prints RAM and flash use. Current usage is 9% RAM and 39% of the program slot.
- **Commit after each milestone** (`git init` if the repo doesn't exist yet).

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

---

## Resources

- [M5Unified API](https://github.com/m5stack/M5Unified)
- [M5Stack StickC Plus docs](https://docs.m5stack.com/)
- [PlatformIO docs](https://docs.platformio.org/)
- [Piskel](https://www.piskelapp.com/): pixel art editor
- [image2cpp](https://javl.github.io/image2cpp/): converts images into C arrays
