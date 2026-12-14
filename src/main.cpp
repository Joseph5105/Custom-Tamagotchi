#include <M5Unified.h>
#include "calendar.h"
#include "clock.h"
#include "display.h"
#include "input.h"
#include "pet.h"
#include "power.h"
#include "screen.h"
#include "settings.h"
#include "sound.h"
#include "storage.h"

constexpr uint32_t SAVE_EVERY_MS = 5 * 60000;

PetState pet;
static uint32_t lastSaveMs = 0;  // when main last asked storage to save the pet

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
                " hyg=%u energy=%u poops=%u asleep=%d sick=%d age=%lu mistakes=%u"
                " epoch=%lu clock=%s last=%lu board=%d power=%s usb=%d usb_ma=%d bat_ma=%ld\n",
                entry(current).mode,
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                settingsSelName(), petBarName(), stageName(pet.stage), pet.fullness,
                pet.happiness, pet.hygiene, pet.energy, pet.poops, pet.asleep, pet.sick,
                (unsigned long)pet.ageMinutes, pet.careMistakes, (unsigned long)clockNow(),
                clockFromRtc() ? "rtc" : "millis", (unsigned long)pet.lastTickEpoch,
                (int)M5.getBoard(), POWER_NAMES[static_cast<uint8_t>(powerState())], powerOnUsb(),
                (int)M5.Power.Axp192.getVBUSCurrent(), (long)M5.Power.getBatteryCurrent());
}

static void save(const char* why) {
  lastSaveMs = millis();
  switch (savePet(pet)) {
    case SaveResult::Unchanged: break;
    case SaveResult::Written:   Serial.printf("Saved: %s\n", why); break;
    case SaveResult::Failed:    Serial.printf("Save failed: %s\n", why); break;
  }
}

void setClock(uint32_t epoch) {
  pet.lastTickEpoch += epoch - clockNow();
  clockSet(epoch);
}

void setup() {
  const Wake wake = powerBoot();                // before M5.begin(): a timer wake stays dark
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);
  Serial.printf("Wake: %s\n", WAKE_NAMES[static_cast<uint8_t>(wake)]);

  loadSettings();                               // saved brightness + volume
  M5.BtnA.setHoldThresh(1000);                  // "hold A" = 1 second

  // Load the pet and catch up on the time it was away (ARCHITECTURE.md section 10).
  // Without an RTC time the clock counts on from the save, so no time passed.
  std::optional<PetState> saved = loadPet();
  clockBegin(saved ? saved->lastTickEpoch : 0);
  DateTime t = fromEpoch(clockNow());
  Serial.printf("Clock: %s %04u-%02u-%02u %02u:%02u:%02u\n", clockFromRtc() ? "rtc" : "millis",
                t.year, t.month, t.day, t.hour, t.minute, t.second);
  if (saved) {
    pet = *saved;
    petCatchUp(pet, clockNow());
    Serial.printf("Pet: loaded, caught up %lu min\n", (unsigned long)(pet.ageMinutes - saved->ageMinutes));
  } else {
    pet = petNew(clockNow());
    Serial.println("Pet: new");
  }
  save("boot");

  // The hourly timer wake lights the screen and beeps only when the pet needs care (section 11).
  // Otherwise the screen stays dark, and the first loop puts the Stick back to sleep.
  const bool care = wake == Wake::Timer && petNeedsCare(pet);
  if (wake == Wake::Timer) Serial.printf("Care: %s\n", care ? "needed" : "none");
  powerBegin(wake, wake != Wake::Timer || care);
  applySettings();
  if (care) soundPlay(jingle::Care);

  displayBegin();
  screen(current).enter();
  Serial.println("Booted: kitty!");
}

void loop() {
  M5.update();
  soundUpdate();
  InputEvents in = readInput();
  uint32_t now = millis();

  if (in.fastPower) powerFast();
  if (in.unplugged) powerUnplugged();

  // Time passes a minute at a time, through the same catch-up as at boot.
  // The test hook's t adds an hour.
  petCatchUp(pet, clockNow());
  if (in.timeWarp) petTick(pet, 60);

  // Dim, screen off, and deep sleep when idle (section 11). A press that wakes the screen is
  // cleared from `in`, so it does nothing else. Sleeping leaves the screen, as a screen change
  // does, and saves the pet: the wake runs setup() again, which loads and catches it up.
  const PowerState power = powerUpdate(in, now);
  if (power == PowerState::Sleep) {
    screen(current).exit();
    save("sleep");
    powerSleep();
    return;
  }

  if (in.query) printState();

  // A change that isn't time passing (an action, Set clock, a new pet) is saved at once.
  const PetState before = pet;
  if (in.newPet) {
    pet = petNew(clockNow());
    Serial.println("Pet: new");
  }

  // The only place the screen changes. Nothing draws while the screen is off.
  ScreenId next = power == PowerState::Off ? current : screen(current).update(in, now);
  if (pet != before) save("change");
  if (next != current) {
    soundTone(1500, 60);
    screen(current).exit();
    current = next;
    screen(current).enter();
    save("screen");
  }
  if (millis() - lastSaveMs >= SAVE_EVERY_MS) save("timer");

  delay(10);
}
