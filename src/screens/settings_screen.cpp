#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "screen.h"
#include "settings.h"

// True only when the clock chip answered. M5Unified's convenience getter
// returns -1 in every field on a failed read, which looks like a time.
static bool readRtc(m5::rtc_datetime_t& dt) {
  return M5.Rtc.isEnabled() && M5.Rtc.getDateTime(&dt);
}

enum Item { ITEM_BRIGHTNESS, ITEM_VOLUME, NUM_ITEMS };

static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(150, 150, 170);
static constexpr uint16_t BG     = lgfx::color565(20, 22, 35);

static int selected = ITEM_BRIGHTNESS;
static uint32_t lastRefresh = 0;

static void row(int y, const char* label, const char* value, uint16_t valueColor) {
  canvas.setTextColor(DIM);
  canvas.drawString(label, 6, y);
  canvas.setTextColor(valueColor);
  canvas.drawRightString(value, canvas.width() - 6, y);
}

static void drawSettings() {
  char buf[32];
  canvas.fillScreen(BG);

  // Title bar
  canvas.fillRect(0, 0, canvas.width(), 22, ACCENT);
  canvas.setTextColor(TFT_BLACK);
  canvas.setTextSize(2);
  canvas.drawString("SETTINGS", 6, 4);

  // Editable items
  int y = 32;
  for (int i = 0; i < NUM_ITEMS; i++) {
    bool sel = (i == selected);
    if (sel) canvas.fillRoundRect(2, y - 3, canvas.width() - 4, 20, 4, M5.Display.color565(70, 55, 30));
    canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
    canvas.drawString(sel ? ">" : " ", 4, y);
    canvas.setTextColor(TFT_WHITE);
    if (i == ITEM_BRIGHTNESS) {
      canvas.drawString("Bright", 18, y);
      snprintf(buf, sizeof(buf), "%d%%", BRIGHTNESS_PCT[settings.brightnessLevel]);
    } else {
      canvas.drawString("Volume", 18, y);
      snprintf(buf, sizeof(buf), "%s", VOLUME_NAMES[settings.volumeLevel]);
    }
    canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
    canvas.drawRightString(buf, canvas.width() - 6, y);
    y += 22;
  }

  canvas.drawFastHLine(6, y, canvas.width() - 12, DIM);
  y += 8;

  // Live info (smaller text)
  canvas.setTextSize(1);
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
  canvas.setTextColor(DIM);
  canvas.drawCenterString("B: next   A: change", canvas.width() / 2, canvas.height() - 26);
  canvas.drawCenterString("hold A / PWR: back", canvas.width() / 2, canvas.height() - 14);

  canvas.pushSprite(0, 0);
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

static void settingsEnter() {
  selected = ITEM_BRIGHTNESS;
  lastRefresh = millis();
  drawSettings();
  printInfo();
  Serial.println("Open settings");
}

static ScreenId settingsUpdate(const InputEvents& in, uint32_t now) {
  if (in.aHold || in.pwrClick) return ScreenId::Pet;  // settingsExit() saves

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

  if (now - lastRefresh >= 1000) {  // refresh live info
    lastRefresh = now;
    printInfo();
    dirty = true;
  }

  if (dirty) drawSettings();
  return ScreenId::Settings;
}

static void settingsExit() {
  saveSettings();
  Serial.println("Close settings");
}

const Screen settingsScreen = {settingsEnter, settingsUpdate, settingsExit};
