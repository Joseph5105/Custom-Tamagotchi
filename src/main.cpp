#include <M5Unified.h>
#include "calendar.h"
#include "clock.h"
#include "display.h"
#include "input.h"
#include "pet.h"
#include "screen.h"
#include "settings.h"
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
                " epoch=%lu clock=%s last=%lu board=%d\n",
                entry(current).mode,
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                settingsSelName(), petBarName(), stageName(pet.stage), pet.fullness,
                pet.happiness, pet.hygiene, pet.energy, pet.poops, pet.asleep, pet.sick,
                (unsigned long)pet.ageMinutes, pet.careMistakes, (unsigned long)clockNow(),
                clockFromRtc() ? "rtc" : "millis", (unsigned long)pet.lastTickEpoch,
                (int)M5.getBoard());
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
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);

  loadSettings();                               // saved brightness + volume
  applySettings();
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

  displayBegin();
  screen(current).enter();
  Serial.println("Booted: kitty!");
}

void loop() {
  M5.update();
  InputEvents in = readInput();
  uint32_t now = millis();

  // Time passes a minute at a time, through the same catch-up as at boot.
  // The test hook's t adds an hour.
  petCatchUp(pet, clockNow());
  if (in.timeWarp) petTick(pet, 60);

  if (in.query) printState();

  // A change that isn't time passing (an action, Set clock, a new pet) is saved at once.
  const PetState before = pet;
  if (in.newPet) {
    pet = petNew(clockNow());
    Serial.println("Pet: new");
  }

  // The only place the screen changes
  ScreenId next = screen(current).update(in, now);
  if (pet != before) save("change");
  if (next != current) {
    M5.Speaker.tone(1500, 60);
    screen(current).exit();
    current = next;
    screen(current).enter();
    save("screen");
  }
  if (millis() - lastSaveMs >= SAVE_EVERY_MS) save("timer");

  delay(10);
}
