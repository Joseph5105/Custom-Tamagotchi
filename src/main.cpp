#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "screen.h"
#include "settings.h"

static const Screen* const SCREENS[] = {&petScreen, &settingsScreen};  // in ScreenId order
static ScreenId current = ScreenId::Pet;

static const Screen& screen(ScreenId id) { return *SCREENS[static_cast<uint8_t>(id)]; }

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);

  loadSettings();                               // saved brightness + volume
  applySettings();
  M5.BtnA.setHoldThresh(1000);                  // "hold A" = 1 second

  displayBegin();
  screen(current).enter();
  Serial.println("Booted: kitty!");
}

void loop() {
  M5.update();
  InputEvents in = readInput();

  if (in.query) printState(current == ScreenId::Pet ? "pet" : "settings");

  // The only place the screen changes
  ScreenId next = screen(current).update(in, millis());
  if (next != current) {
    M5.Speaker.tone(1500, 60);
    screen(current).exit();
    current = next;
    screen(current).enter();
  }

  delay(10);
}
