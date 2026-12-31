#include <M5Unified.h>
#include <algorithm>
#include <esp_task_wdt.h>
#include "anim.h"
#include "calendar.h"
#include "clock.h"
#include "display.h"
#include "input.h"
#include "messages.h"
#include "net.h"
#include "pet.h"
#include "power.h"
#include "screen.h"
#include "settings.h"
#include "sound.h"
#include "storage.h"
#include "update_key.h"
#include "update_ota.h"
#include "voice.h"
#ifdef TAMA_TEST_HOOK
#include "i18n.h"
#include "update.h"
#include "watched_tls.h"
#include "../test/test_update/vectors.h"
#endif

constexpr uint32_t SAVE_EVERY_MS = 5 * 60000;
// A timer wake in Online checks in with the broker (ARCHITECTURE.md section 14), and sleeps again
// by this time since boot at the latest, so Wake: timer to Power: sleep stays under 8 s. While a
// note's or a voice's chunks come in (ARCHITECTURE.md section 17) it waits up to the longer time, and
// while a voice's keep coming, each within VOICE_FLOW_MS of the last, up to the hard cap.
constexpr uint32_t CHECK_IN_MAX_MS = 7000;
constexpr uint32_t CHECK_IN_NOTE_MAX_MS = 20000;
constexpr uint32_t CHECK_IN_VOICE_MAX_MS = 60000;

// A voice message came (15b): two rising notes and a high one. No rest, so it never stops a clip.
static const Note VOICE_CHIME[] = {{1568, 90}, {2093, 90}, {2637, 160}, {0, 0}};
static uint32_t voiceSeen = 0;  // the kept voice main last told her about

PetState pet;
static uint32_t lastSaveMs = 0;  // when main last asked storage to save the pet
static uint32_t lastLoopMs = 0;  // when the last loop() began
static uint32_t loopGapMs = 0;   // the longest time between two loops since the last [state]
static bool checkingIn = false;  // a timer wake in Online, until its check-in ends
static bool asked = false;       // the setup question showed in the last loop
static bool held = false;        // a new egg still in its box: it lives no time (HELD_KEY)
static bool litSession = false;  // the screen has been lit since this boot: not a dark timer wake
#ifdef TAMA_TEST_HOOK
static bool zhDemo = false;      // the hook's c: the sample Chinese screen shows until the next c
#else
static constexpr bool zhDemo = false;
#endif

// What reaching each stage plays. Only a new pet is an Egg, and it is quiet.
static const Note* const STAGE_JINGLES[] = {  // in Stage order
  nullptr, jingle::Hatch, jingle::Evolve, jingle::Evolve, jingle::Evolve, jingle::Evolve};
static_assert(sizeof(STAGE_JINGLES) / sizeof(STAGE_JINGLES[0]) == static_cast<int>(Stage::Elder) + 1,
              "one jingle per Stage");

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
// bob_ms and loop_ms are the longest gaps since the last [state], which this line resets.
static void printState() {
#ifdef TAMA_TEST_HOOK
  const Scene* scene = petScene(millis());
#endif
  Serial.printf("[state] mode=%s bright=%d%% vol=%s sel=%s bar=%s stage=%s full=%u happy=%u"
                " hyg=%u energy=%u poops=%u asleep=%d sick=%d age=%lu mistakes=%u"
                " epoch=%lu clock=%s last=%lu board=%d power=%s usb=%d usb_ma=%d bat_ma=%ld"
                " form=%s sound=%d bob_ms=%lu loop_ms=%lu wifi=%s ip=%s sta=%d heap=%lu heap_min=%lu mqtt=%s heap_block=%lu"
                " upkey=%s fw=%u upd=%s notes=%u read=%08lx held=%d voice=%08lx heard=%08lx"
#ifdef TAMA_TEST_HOOK
                " scene=%s fps=%u"
#endif
                "\n",
                entry(current).mode,
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                settingsSelName(), petBarName(), stageName(pet.stage), pet.fullness,
                pet.happiness, pet.hygiene, pet.energy, pet.poops, pet.asleep, pet.sick,
                (unsigned long)pet.ageMinutes, pet.careMistakes, (unsigned long)clockNow(),
                CLOCK_NAMES[static_cast<uint8_t>(clockSource())], (unsigned long)pet.lastTickEpoch,
                (int)M5.getBoard(), POWER_NAMES[static_cast<uint8_t>(powerState())], powerOnUsb(),
                (int)M5.Power.Axp192.getVBUSCurrent(), (long)M5.Power.getBatteryCurrent(),
                formName(pet.form), soundPlaying(), (unsigned long)petBobGapMs(),
                (unsigned long)loopGapMs, WIFI_MODE_NAMES[static_cast<uint8_t>(netMode())], netIp(), netStations(),
                (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(), netLink(),
                (unsigned long)ESP.getMaxAllocHeap(), UPDATE_KEY_IS_TEST ? "test" : "real",
                FW_VERSION, UPDATE_PHASE_NAMES[static_cast<uint8_t>(updatePhase())], notesUnread(),
                (unsigned long)notesReadId(), held, (unsigned long)voicesKept(), (unsigned long)voicesHeard()
#ifdef TAMA_TEST_HOOK
                , scene ? scene->name : "none", displayFps()
#endif
                );
  loopGapMs = 0;
}

static void save(const char* why) {
  lastSaveMs = millis();
  switch (savePet(pet)) {
    case SaveResult::Unchanged: break;
    case SaveResult::Written:   Serial.printf("Saved: %s\n", why); break;
    case SaveResult::Failed:    Serial.printf("Save failed: %s\n", why); break;
  }
}

// The stage a lit screen last showed. RTC memory outlives deep sleep, so a stage the pet reached
// during a dark timer wake is still news at the next lit boot. A power-off or reset forgets it.
RTC_DATA_ATTR static uint8_t shownStage = 0xFF;

// Time passes for the pet up to now: a minute at a time, or none of it while it is held.
static void passTime() { held ? petHold(pet, clockNow()) : petCatchUp(pet, clockNow()); }

// Every new pet is an egg held in its box until someone first touches it, so a week of shipping
// doesn't hatch it and leave it uncared for. HELD_KEY is written before the egg, so a reset between
// the two writes leaves a held egg, never one that ages.
static void newEgg() {
  held = true;
  saveNumber(HELD_KEY, 1);
  pet = petNew(clockNow());
  Serial.println("Pet: new, held");
}

// The first press or phone action takes the egg out of its box. The pet is saved first, with its
// last tick at now, so a reset between the two writes leaves it held, not living the held time.
static void release(const char* by) {
  save("release");
  held = false;
  saveNumber(HELD_KEY, 0);
  Serial.printf("Pet: released by %s\n", by);
}

// The pet hatched or grew: say so, play its jingle, and save at once.
static void grew(Stage was) {
  shownStage = static_cast<uint8_t>(pet.stage);
  Serial.printf("Stage: %s -> %s, form %s\n", stageName(was), stageName(pet.stage), formName(pet.form));
  // Evolve's rest would stop a voice clip for a moment, so a clip playing keeps the jingle quiet.
  const Note* tune = STAGE_JINGLES[static_cast<uint8_t>(pet.stage)];
  if (tune && !voicePlaying()) soundPlay(tune);
  save("stage");
}

void setClock(uint32_t epoch, ClockSetBy by) {
  petClockMoved(pet, clockNow(), epoch);
  clockSet(epoch, by);
}

#ifdef TAMA_TEST_HOOK
// Test build: runs the native tests' signed vectors through the Stick's mbedTLS check (milestone 12a).
static void updateSelfTest() {
  Manifest m;
  const uint32_t heapBefore = ESP.getFreeHeap();
  const uint32_t t0 = millis();
  const UpdateCheck good = updateVerifyManifest(GOOD, strlen(GOOD), TEST_PUBLIC_KEY, 0, 0, m);
  const uint32_t ms = millis() - t0;
  const UpdateCheck other = updateVerifyManifest(OTHER_KEY, strlen(OTHER_KEY), TEST_PUBLIC_KEY, 0, 0, m);
  const UpdateCheck old = updateVerifyManifest(OLD, strlen(OLD), TEST_PUBLIC_KEY, 10200, 10200, m);
  Serial.printf("[update] selftest good=%s other_key=%s old=%s verify_ms=%lu heap=%lu->%lu\n", updateCheckName(good),
                updateCheckName(other), updateCheckName(old), (unsigned long)ms, (unsigned long)heapBefore,
                (unsigned long)ESP.getFreeHeap());
}

// 15a's spike: one phrase at 8, 12 and 16 kHz (assets/voice/), in the test build only (platformio.ini).
extern const uint8_t SPIKE_8K[] asm("_binary_assets_voice_spike_8k_ima_start");
extern const uint8_t SPIKE_8K_END[] asm("_binary_assets_voice_spike_8k_ima_end");
extern const uint8_t SPIKE_12K[] asm("_binary_assets_voice_spike_12k_ima_start");
extern const uint8_t SPIKE_12K_END[] asm("_binary_assets_voice_spike_12k_ima_end");
extern const uint8_t SPIKE_16K[] asm("_binary_assets_voice_spike_16k_ima_start");
extern const uint8_t SPIKE_16K_END[] asm("_binary_assets_voice_spike_16k_ima_end");
static const uint8_t* const SPIKE[][2] = {
  {SPIKE_8K, SPIKE_8K_END}, {SPIKE_12K, SPIKE_12K_END}, {SPIKE_16K, SPIKE_16K_END}};

// The hook's v: the 12 kHz spike clip as a voice message, a chunk a loop, as the broker hands them over.
static uint32_t hookVoiceId = 0;  // 0 when none is being sent
static uint16_t hookVoiceNext = 0;

static void hookVoiceSend() {
  const size_t n = SPIKE_12K_END - SPIKE_12K;
  uint8_t chunk[CHUNK_MAX];
  netMsg(chunk, msgChunk(MsgKind::Voice, SPIKE_12K, n, hookVoiceId, hookVoiceNext, chunk));
  if (size_t(++hookVoiceNext) * CHUNK_DATA_MAX >= n) hookVoiceId = 0;
}
#endif

void setup() {
  const Wake wake = powerBoot();                // before M5.begin(): a timer wake stays dark
  auto cfg = M5.config();
  // The SPK2 Hat: M5.Speaker plays through its I2S amplifier (G25 data, G26 clock, G0 word select)
  // and not the buzzer. The Hat can't be detected, so it is always chosen (Notes from 15a).
  cfg.external_speaker.hat_spk2 = true;
  M5.begin(cfg);
  Serial.begin(115200);
  Serial.printf("Firmware: %s (%u)\n", FW_VERSION_NAME, FW_VERSION);
  Serial.printf("Update key: %s\n", UPDATE_KEY_IS_TEST ? "TEST" : "real");
  Serial.printf("Wake: %s\n", WAKE_NAMES[static_cast<uint8_t>(wake)]);

  loadSettings();                               // saved brightness + volume
  M5.BtnA.setHoldThresh(1000);                  // "hold A" = 1 second

  // Load the pet and catch up on the time it was away (ARCHITECTURE.md section 10).
  // Without an RTC time the clock counts on from the save, so no time passed.
  std::optional<PetState> saved = loadPet();
  clockBegin(saved ? saved->lastTickEpoch : 0);
  DateTime t = fromEpoch(clockNow());
  Serial.printf("Clock: %s %04u-%02u-%02u %02u:%02u:%02u\n", CLOCK_NAMES[static_cast<uint8_t>(clockSource())],
                t.year, t.month, t.day, t.hour, t.minute, t.second);
  if (saved) {
    pet = *saved;
    held = loadNumber(HELD_KEY) != 0;
    passTime();
    Serial.printf("Pet: loaded%s, caught up %lu min\n", held ? ", held" : "",
                  (unsigned long)(pet.ageMinutes - saved->ageMinutes));
  } else {
    newEgg();
  }
  save("boot");
  if (held && wake == Wake::Button) release("the wake");
  updateBoot();

  // The hourly timer wake lights the screen and beeps only when the pet needs care (section 11).
  // Otherwise the screen stays dark, and the first loop puts the Stick back to sleep.
  const bool care = wake == Wake::Timer && petNeedsCare(pet);
  if (wake == Wake::Timer) Serial.printf("Care: %s\n", care ? "needed" : "none");
  const bool lit = wake != Wake::Timer || care;
  checkingIn = wake == Wake::Timer && settings.wifi == WifiMode::Online;
  notesBegin();
  voicesBegin();
  voiceSeen = voicesKept();
  powerBegin(wake, lit);
  updateBootInstall();  // before the canvas and the speaker take their heap
  // A loop that stops for 30 s panics, and the Stick restarts: a valid image boots again and
  // catches the pet up, and one pending verify goes back to the old slot. Nothing the loop does
  // blocks for long (ARCHITECTURE.md section 16). Core 0's idle task stays watched, now at 30 s.
  const esp_task_wdt_config_t wdt = {.timeout_ms = 30000, .idle_core_mask = 1, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&wdt) == ESP_OK) enableLoopWDT();
  else Serial.println("Watchdog: not set");
  applySettings();
  if (care) soundPlay(jingle::Care);
  // It hatched or grew while the Stick was off. A dark timer wake keeps that for the next lit boot.
  if (lit && saved) {
    const Stage shown = shownStage <= static_cast<uint8_t>(Stage::Elder) ? Stage(shownStage) : saved->stage;
    if (pet.stage != shown) grew(shown);
  }
  if (lit) shownStage = static_cast<uint8_t>(pet.stage);

  displayBegin();
  screen(current).enter();
#ifdef TAMA_TEST_HOOK
  updateSelfTest();
#endif
#ifdef TAMA_OTA_CRASH
  // ota_check.py's broken image: it crashes before it can call itself healthy, every boot.
  Serial.println("Crash: test image");
  Serial.flush();
  abort();
#endif
  Serial.println("Booted: kitty!");
}

void loop() {
#ifdef TAMA_OTA_HANG
  // ota_check.py's image whose loop hangs, busy on its core, before MQTT can come up.
  Serial.println("Hang: test image");
  for (;;) __asm__ __volatile__("nop");
#endif
  const uint32_t loopMs = millis();
  if (lastLoopMs) loopGapMs = std::max(loopGapMs, loopMs - lastLoopMs);
  lastLoopMs = loopMs;

  M5.update();
  soundUpdate();
  voiceUpdate();
  netUpdate();
  InputEvents in = readInput();
  uint32_t now = millis();

  if (in.fastPower) powerFast();
  if (in.unplugged) powerUnplugged();

  // Time passes a minute at a time, through the same catch-up as at boot.
  // The test hook's t adds an hour, and m a minute, held or not, so recipes still hatch a new egg.
  const Stage was = pet.stage;
  passTime();
  if (in.timeWarp) petTick(pet, 60);
  if (in.minuteWarp) petTick(pet, 1);
  // Before power drops a press that only woke the screen: that press releases a held egg too.
  if (held && (in.aClick || in.aHold || in.bPress || in.pwrClick)) release("a press");

  // Dim, screen off, and deep sleep when idle (section 11). A press that wakes the screen is
  // cleared from `in`, so it does nothing else. Sleeping leaves the screen, as a screen change
  // does, and saves the pet: the wake runs setup() again, which loads and catches it up.
  // A phone joined to the Stick's Wi-Fi keeps it awake. With none, it sleeps as usual, and the
  // wake turns Wi-Fi back on, since the setting stays on. A timer wake's check-in holds the sleep
  // until it ends.
  bool checkInHolds = false;
  if (checkingIn) {
    checkInHolds = netCheckingIn() &&
                   (now < CHECK_IN_MAX_MS ||
                    ((notesAssembling() || voicesAssembling()) && now < CHECK_IN_NOTE_MAX_MS) ||
                    (voicesFlowing() && now < CHECK_IN_VOICE_MAX_MS));
    if (!checkInHolds) {
      checkingIn = false;
      Serial.printf("Check-in: ended at %lu ms, wifi %s, mqtt=%s\n", (unsigned long)now, netStatus(), netLink());
    }
  }
  // A setup from the page waits for A (ARCHITECTURE.md section 15). Its question keeps the screen lit.
  // A new firmware pending verify never sleeps: its deadline counts from this boot. A voice clip
  // plays to its end with the screen lit, for the Talk beat.
  // A note or a voice coming in holds the sleep on a lit session, or its chunks after the wake would
  // be orphans. NOTE_IDLE_MS bounds it. A dark timer wake's check-in has its own caps above.
  const bool asking = netSetupWaiting();
  const bool arriving = notesAssembling() || voicesAssembling();
  if (powerState() == PowerState::Awake) litSession = true;
  if (asking || updateInstallWanted() || voicePlaying() || zhDemo) powerKeepAwake(now);
  const PowerState power = powerUpdate(in, now, netStations() > 0 || checkInHolds || updatePendingVerify() ||
                                                    (litSession && arriving));
#ifdef TAMA_TEST_HOOK
  if (in.sleepNow) Serial.println("Power: sleep now (test hook Z)");
  if (power == PowerState::Sleep || in.sleepNow) {
#else
  if (power == PowerState::Sleep) {
#endif
    screen(current).exit();
    save("sleep");
    netSet(WifiMode::Off);
    powerSleep();
    return;
  }

  if (in.query) printState();

  // A new firmware is healthy once MQTT has been up a minute, with this loop still running. Then a
  // firmware command from the broker. An install restarts unless it is refused. A check
  // waits until the screen dims, so its signature check never holds play.
  updateWatch(strcmp(netLink(), "up") == 0);
  if (std::optional<UpdateCommand> c = netNextCommand()) updateCommand(*c);
  // An install waits while a message is coming in (updateInstallHolds()), so the restart drops none.
  if (updateInstallWanted()) {
    if (updateInstallReady(arriving)) {
      screen(current).exit();
      save("update");
      updateInstall();
      screen(current).enter();
    }
  } else if (updateCheckWanted() && power != PowerState::Awake) {
    updateCheck();
  }

  // The question shows over the screen and takes every button, and the screen under it doesn't
  // run. The hook's n is its B, so it starts no new pet. Once it goes, the screen draws itself
  // again. Network events (the hook's w, h and q) still arrive.
  if (asking) {
    setupPromptUpdate(in);
    in.aClick = in.aHold = in.bPress = in.pwrClick = in.newPet = false;
  } else if (asked) {
    screen(current).enter();
  }
  asked = asking;

  // A change that isn't time passing (an action, Set clock, a new pet) is saved at once.
  const PetState before = pet;
  if (in.newPet) {
    newEgg();
    shownStage = static_cast<uint8_t>(pet.stage);
  }
  if (in.webFeed) {
    static const char FEED[] = "{\"action\":\"feed\"}";
    netPost(FEED, sizeof(FEED) - 1);
  }
  if (in.webSetup) {
    static const char SETUP[] = "ssid=tama-test-nonexistent&pass=&host=broker.invalid&user=stick&key=x&tz=UTC0";
    netPostSetup(SETUP, sizeof(SETUP) - 1);
  }
  if (in.updateCheck) {
    static const char CHECK[] = "{\"cmd\":\"check\"}";
    netMqttMessage(CHECK, sizeof(CHECK) - 1);
  }
#ifdef TAMA_TEST_HOOK
  if (in.updateInstallJoinFails) netFailNextJoin();
  if (in.slowLookup) slowLookupMs = 21000;
  if (in.hang) {
    Serial.println("Hang: test hook H");
    for (;;) __asm__ __volatile__("nop");
  }
#endif
  if (in.updateInstall || in.updateInstallOther || in.updateInstallJoinFails || in.updateInstallRetry) {
    char install[64];
    const int n = snprintf(install, sizeof(install), "{\"cmd\":\"install\",\"version\":%lu%s}",
                           (unsigned long)updateFirmware().available + (in.updateInstallOther ? 100 : 0),
                           in.updateInstallRetry ? ",\"retry\":true" : "");
    netMqttMessage(install, n);
  }
#ifdef TAMA_TEST_HOOK
  if (in.updateTiming) updateTimingAtBoot();
  if (in.saveFromNewer) {
    save("hook");
    const bool ok = testSaveVersion("pet", PET_VERSION + 1);
    Serial.printf("Test: pet %s v%u\n", ok ? "saved as" : "not saved as", PET_VERSION + 1);
  }
  if (in.oldReadable) {
    const bool ok = testSaveVersion("petold", PET_VERSION);
    Serial.printf("Test: petold %s v%u\n", ok ? "saved as" : "missing, not saved as", PET_VERSION);
  }
  if (in.voiceClip) {
    const uint8_t* const* clip = SPIKE[in.voiceClip - 1];
    voicePlay(clip[0], clip[1] - clip[0]);
  }
  if (in.voiceMsg) {
    hookVoiceId = esp_random() | 1;
    hookVoiceNext = 0;
  }
  if (hookVoiceId) hookVoiceSend();
  if (in.zhDemo) {
    zhDemo = !zhDemo;
    zhDemo ? i18nDemoShow() : screen(current).enter();
  }
#endif
  if (in.readNote) notesReadNewest();
  if (in.listen) petListen(now);
  // A voice message came: the bubble shows (pet_screen), and a chime plays if the screen is on to
  // see it. On a dark timer wake or with the screen off, the bubble waits quietly for her.
  if (voicesKept() != voiceSeen) {
    voiceSeen = voicesKept();
    if (voicesWaiting()) {
      const bool lit = powerState() != PowerState::Off;
      if (lit) soundPlay(VOICE_CHIME);
      Serial.printf("Voice: new %08lx, %s\n", (unsigned long)voiceSeen, lit ? "chime" : "no chime, the screen is off");
    }
  }
  if (in.mqttFeed) {
    static const char FEED[] = "{\"action\":\"feed\"}";
    netMqttMessage(FEED, sizeof(FEED) - 1);
  }
  if (std::optional<uint32_t> ntp = netNtpTime()) {
    const int64_t step = int64_t(*ntp) - clockNow();
    setClock(*ntp, ClockSetBy::Ntp);
    const DateTime t = fromEpoch(*ntp);
    Serial.printf("Clock: ntp %04u-%02u-%02u %02u:%02u:%02u, step %+lld s\n", t.year, t.month, t.day,
                  t.hour, t.minute, t.second, (long long)step);
  }
  // A web action is a button press: the same petApply(), jingle, and save as A on the bar.
  // It waits in the queue while a scene plays.
  if (!petScene(now)) {
    if (std::optional<Action> action = netNextAction()) {
      if (held) release("the phone");
      petAct(*action, now);
    }
  }

  // The only place the screen changes. Nothing draws while the screen is off.
  ScreenId next = power == PowerState::Off || asking || zhDemo ? current : screen(current).update(in, now);
  if (pet != before) save("change");
  if (pet.stage != was) grew(was);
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
