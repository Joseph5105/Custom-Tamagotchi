#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "pet.h"
#include "screen.h"
#include "settings.h"

constexpr uint32_t MINUTE_MS = 60000;

PetState pet;
static uint32_t lastMinuteMs = 0;  // when the pet last lived a minute

struct ScreenEntry {
  const char* mode;  // the screen's name in the [state] line
  const Screen* screen;
};
static const ScreenEntry SCREENS[] = {  // in ScreenId order
  {"pet", &petScreen}, {"stats", &statsScreen}, {"settings", &settingsScreen}};
static ScreenId current = ScreenId::Pet;

static const ScreenEntry& entry(ScreenId id) { return SCREENS[static_cast<uint8_t>(id)]; }
static const Screen& screen(ScreenId id) { return *entry(id).screen; }

// Test hook: one [state] line. Add new fields at the end so older recipes still match.
static void printState() {
  Serial.printf("[state] mode=%s bright=%d%% vol=%s sel=%s bar=%s stage=%s full=%u happy=%u"
                " hyg=%u energy=%u poops=%u asleep=%d sick=%d age=%lu mistakes=%u\n",
                entry(current).mode,
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                settingsSelName(), petBarName(), stageName(pet.stage), pet.fullness,
                pet.happiness, pet.hygiene, pet.energy, pet.poops, pet.asleep, pet.sick,
                (unsigned long)pet.ageMinutes, pet.careMistakes);
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);

  loadSettings();                               // saved brightness + volume
  applySettings();
  M5.BtnA.setHoldThresh(1000);                  // "hold A" = 1 second
  pet = petNew(0);                              // no clock or save until M5: a new pet each boot

  displayBegin();
  screen(current).enter();
  Serial.println("Booted: kitty!");
  lastMinuteMs = millis();
}

void loop() {
  M5.update();
  InputEvents in = readInput();
  uint32_t now = millis();

  // The pet lives one minute per real minute. The test hook's t adds an hour.
  if (now - lastMinuteMs >= MINUTE_MS) {
    lastMinuteMs += MINUTE_MS;
    petTick(pet, 1);
  }
  if (in.timeWarp) petTick(pet, 60);

  if (in.query) printState();

  // The only place the screen changes
  ScreenId next = screen(current).update(in, now);
  if (next != current) {
    M5.Speaker.tone(1500, 60);
    screen(current).exit();
    current = next;
    screen(current).enter();
  }

  delay(10);
}
