#include <M5Unified.h>
#include <Preferences.h>
#include "settings.h"
#include "input.h"

// ---- Adjustable values -------------------------------------------------
static const uint8_t BRIGHTNESS_PCT[] = {20, 40, 60, 80, 100};
static const uint8_t VOLUME_VALUES[]  = {0, 64, 128, 255};
static const char*   VOLUME_NAMES[]   = {"Off", "Low", "Med", "High"};
static constexpr int NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PCT) / sizeof(BRIGHTNESS_PCT[0]);
static constexpr int NUM_VOLUME     = sizeof(VOLUME_VALUES) / sizeof(VOLUME_VALUES[0]);

static constexpr Settings DEFAULTS = {3, 2};  // 80% brightness, Med volume
Settings settings = DEFAULTS;

static Preferences prefs;

void loadSettings() {
  prefs.begin("tama", true);  // read-only
  settings.brightnessLevel = prefs.getUChar("bright", settings.brightnessLevel);
  settings.volumeLevel     = prefs.getUChar("volume", settings.volumeLevel);
  prefs.end();
  // Guard against bad saved values
  if (settings.brightnessLevel >= NUM_BRIGHTNESS) settings.brightnessLevel = DEFAULTS.brightnessLevel;
  if (settings.volumeLevel >= NUM_VOLUME) settings.volumeLevel = DEFAULTS.volumeLevel;
}

void saveSettings() {
  prefs.begin("tama", false);
  prefs.putUChar("bright", settings.brightnessLevel);
  prefs.putUChar("volume", settings.volumeLevel);
  prefs.end();
}

void applySettings() {
  M5.Display.setBrightness(BRIGHTNESS_PCT[settings.brightnessLevel] * 255 / 100);
  M5.Speaker.setVolume(VOLUME_VALUES[settings.volumeLevel]);
}

// True only when the clock chip answered. M5Unified's convenience getter
// returns -1 in every field on a failed read, which looks like a time.
static bool readRtc(m5::rtc_datetime_t& dt) {
  return M5.Rtc.isEnabled() && M5.Rtc.getDateTime(&dt);
}

// ---- Screen --------------------------------------------------------------
enum Item { ITEM_BRIGHTNESS, ITEM_VOLUME, NUM_ITEMS };

static M5Canvas* canvas = nullptr;
static int selected = ITEM_BRIGHTNESS;
static uint32_t lastRefresh = 0;
static uint16_t accent, dim, bg;

static void row(int y, const char* label, const char* value, uint16_t valueColor) {
  canvas->setTextColor(dim);
  canvas->drawString(label, 6, y);
  canvas->setTextColor(valueColor);
  canvas->drawRightString(value, canvas->width() - 6, y);
}

static void drawSettings() {
  char buf[32];
  canvas->fillScreen(bg);

  // Title bar
  canvas->fillRect(0, 0, canvas->width(), 22, accent);
  canvas->setTextColor(TFT_BLACK);
  canvas->setTextSize(2);
  canvas->drawString("SETTINGS", 6, 4);

  // Editable items
  int y = 32;
  for (int i = 0; i < NUM_ITEMS; i++) {
    bool sel = (i == selected);
    if (sel) canvas->fillRoundRect(2, y - 3, canvas->width() - 4, 20, 4, M5.Display.color565(70, 55, 30));
    canvas->setTextColor(sel ? accent : TFT_WHITE);
    canvas->drawString(sel ? ">" : " ", 4, y);
    canvas->setTextColor(TFT_WHITE);
    if (i == ITEM_BRIGHTNESS) {
      canvas->drawString("Bright", 18, y);
      snprintf(buf, sizeof(buf), "%d%%", BRIGHTNESS_PCT[settings.brightnessLevel]);
    } else {
      canvas->drawString("Volume", 18, y);
      snprintf(buf, sizeof(buf), "%s", VOLUME_NAMES[settings.volumeLevel]);
    }
    canvas->setTextColor(sel ? accent : TFT_WHITE);
    canvas->drawRightString(buf, canvas->width() - 6, y);
    y += 22;
  }

  canvas->drawFastHLine(6, y, canvas->width() - 12, dim);
  y += 8;

  // Live info (smaller text)
  canvas->setTextSize(1);
  const int step = 16;

  int level = M5.Power.getBatteryLevel();
  int mv = M5.Power.getBatteryVoltage();
  snprintf(buf, sizeof(buf), "%d%%  %.2fV", level, mv / 1000.0f);
  row(y, "Battery", buf, level < 20 ? TFT_RED : TFT_GREEN); y += step;

  bool chg = M5.Power.isCharging();
  row(y, "Charging", chg ? "Yes" : "No", chg ? TFT_YELLOW : TFT_WHITE); y += step;

  m5::rtc_datetime_t dt;
  if (readRtc(dt)) {
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", dt.time.hours, dt.time.minutes, dt.time.seconds);
    row(y, "Time", buf, TFT_WHITE); y += step;
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", dt.date.year, dt.date.month, dt.date.date);
    row(y, "Date", buf, TFT_WHITE); y += step;
  } else {
    row(y, "Time", "no RTC", TFT_WHITE); y += step;
  }

  uint32_t s = millis() / 1000;
  snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  row(y, "Uptime", buf, TFT_WHITE); y += step;

  snprintf(buf, sizeof(buf), "%lu KB", (unsigned long)(ESP.getFreeHeap() / 1024));
  row(y, "Free RAM", buf, TFT_WHITE); y += step;

  row(y, "Chip", ESP.getChipModel(), TFT_WHITE); y += step;

  // Help text at the bottom
  canvas->setTextColor(dim);
  canvas->drawCenterString("B: next   A: change", canvas->width() / 2, canvas->height() - 26);
  canvas->drawCenterString("hold A / PWR: back", canvas->width() / 2, canvas->height() - 14);

  canvas->pushSprite(0, 0);
}

static void printInfo() {
  char rtc[12] = "none";
  m5::rtc_datetime_t dt;
  if (readRtc(dt)) {
    snprintf(rtc, sizeof(rtc), "%02d:%02d:%02d", dt.time.hours, dt.time.minutes, dt.time.seconds);
  }
  Serial.printf("[settings] bright=%d%% vol=%s | battery=%ld%% %dmV charging=%s | rtc=%s | heap=%luKB\n",
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                (long)M5.Power.getBatteryLevel(), M5.Power.getBatteryVoltage(),
                M5.Power.isCharging() ? "yes" : "no", rtc,
                (unsigned long)(ESP.getFreeHeap() / 1024));
}

void printState(const char* mode) {
  Serial.printf("[state] mode=%s bright=%d%% vol=%s sel=%s\n", mode,
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                selected == ITEM_BRIGHTNESS ? "bright" : "volume");
}

void settingsEnter() {
  accent = M5.Display.color565(255, 140, 0);
  dim    = M5.Display.color565(150, 150, 170);
  bg     = M5.Display.color565(20, 22, 35);
  canvas = new M5Canvas(&M5.Display);
  canvas->createSprite(M5.Display.width(), M5.Display.height());
  selected = ITEM_BRIGHTNESS;
  lastRefresh = millis();
  drawSettings();
  printInfo();
}

void settingsExit() {
  saveSettings();
  if (canvas) {
    canvas->deleteSprite();
    delete canvas;
    canvas = nullptr;
  }
}

void settingsLoop(const InputEvents& in) {
  bool dirty = false;

  if (in.bPress) {  // next item
    selected = (selected + 1) % NUM_ITEMS;
    M5.Speaker.tone(1200, 30);
    dirty = true;
  }

  if (in.aClick) {  // change value
    if (selected == ITEM_BRIGHTNESS) {
      settings.brightnessLevel = (settings.brightnessLevel + 1) % NUM_BRIGHTNESS;
    } else {
      settings.volumeLevel = (settings.volumeLevel + 1) % NUM_VOLUME;
    }
    applySettings();
    M5.Speaker.tone(2000, 60);  // plays at the new volume, so you can hear it
    dirty = true;
  }

  if (millis() - lastRefresh >= 1000) {  // refresh live info
    lastRefresh = millis();
    printInfo();
    dirty = true;
  }

  if (dirty) drawSettings();
}
