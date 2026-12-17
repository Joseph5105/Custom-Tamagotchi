#include <M5Unified.h>
#include <algorithm>
#include "calendar.h"
#include "clock.h"
#include "display.h"
#include "input.h"
#include "net.h"
#include "screen.h"
#include "settings.h"
#include "sound.h"
#include "storage.h"

enum Item { ITEM_BRIGHTNESS, ITEM_VOLUME, ITEM_TIME, ITEM_WIFI, ITEM_NEW_PASSWORD, NUM_ITEMS };
static constexpr const char* ITEM_NAMES[] = {"bright", "volume", "time", "wifi", "newpass"};  // for [state] sel=

// Set clock edits these fields, in this order: B moves to the next one, A adds 1.
enum Field { HOUR, MINUTE, YEAR, MONTH, DAY, NUM_FIELDS };
static constexpr const char* FIELD_NAMES[] = {"hour", "minute", "year", "month", "day"};
static constexpr uint16_t MIN_YEAR = 2025, MAX_YEAR = 2099;  // the RTC stores up to 2099

static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(150, 150, 170);
static constexpr uint16_t BG     = lgfx::color565(20, 22, 35);

static int selected = ITEM_BRIGHTNESS;
static uint32_t lastRefresh = 0;

// The Set clock editor, open over the Settings list while `editing`
static bool editing = false;
static DateTime opened;  // the time when the editor opened
static DateTime draft;   // that time, as the player has changed it
static Field field = HOUR;

// New Wi-Fi password, open over the Settings list: it asks first (a hold of A makes the new
// password), then shows the new one.
enum Password { PASSWORD_CLOSED, PASSWORD_ASKING, PASSWORD_SHOWN };
static Password password = PASSWORD_CLOSED;

static void row(int y, const char* label, const char* value, uint16_t valueColor) {
  canvas.setTextColor(DIM);
  canvas.drawString(label, 6, y);
  canvas.setTextColor(valueColor);
  canvas.drawRightString(value, canvas.width() - 6, y);
}

static void titleBar(const char* title) {
  canvas.fillScreen(BG);
  canvas.fillRect(0, 0, canvas.width(), 22, ACCENT);
  canvas.setTextColor(TFT_BLACK);
  canvas.setTextSize(2);
  canvas.drawString(title, 6, 4);
}

static void help(const char* line1, const char* line2) {
  canvas.setTextSize(1);
  canvas.setTextColor(DIM);
  canvas.drawCenterString(line1, canvas.width() / 2, canvas.height() - 26);
  canvas.drawCenterString(line2, canvas.width() / 2, canvas.height() - 14);
}

static void date(int y, const DateTime& now) {
  if (clockSource() == ClockSource::Millis) {
    row(y, "Date", "no RTC", TFT_YELLOW);
    return;
  }
  char buf[16];
  snprintf(buf, sizeof(buf), "%04u-%02u-%02u", now.year, now.month, now.day);
  row(y, "Date", buf, TFT_WHITE);
}

static void drawList() {
  char buf[32];
  titleBar("SETTINGS");
  DateTime now = fromEpoch(clockNow());

  // Editable items
  int y = 32;
  for (int i = 0; i < NUM_ITEMS; i++) {  // 20 px apart, so five items and six rows fit over the help
    bool sel = (i == selected);
    if (sel) canvas.fillRoundRect(2, y - 3, canvas.width() - 4, 20, 4, M5.Display.color565(70, 55, 30));
    canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
    canvas.drawString(sel ? ">" : " ", 4, y);
    canvas.setTextColor(TFT_WHITE);
    if (i == ITEM_BRIGHTNESS) {
      canvas.drawString("Bright", 18, y);
      snprintf(buf, sizeof(buf), "%d%%", BRIGHTNESS_PCT[settings.brightnessLevel]);
    } else if (i == ITEM_VOLUME) {
      canvas.drawString("Volume", 18, y);
      snprintf(buf, sizeof(buf), "%s", VOLUME_NAMES[settings.volumeLevel]);
    } else if (i == ITEM_WIFI) {
      canvas.drawString("Net", 18, y);
      snprintf(buf, sizeof(buf), "%s", WIFI_MODE_LABELS[static_cast<uint8_t>(netMode())]);
    } else if (i == ITEM_NEW_PASSWORD) {
      canvas.drawString("New pass", 18, y);
      buf[0] = '\0';
    } else {
      canvas.drawString("Time", 18, y);
      snprintf(buf, sizeof(buf), "%02u:%02u", now.hour, now.minute);
    }
    canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
    canvas.drawRightString(buf, canvas.width() - 6, y);
    y += 20;
  }

  canvas.drawFastHLine(6, y, canvas.width() - 12, DIM);
  y += 6;

  canvas.setTextSize(1);
  const int step = 12;

  int level = M5.Power.getBatteryLevel();
  int mv = M5.Power.getBatteryVoltage();
  snprintf(buf, sizeof(buf), "%d%%  %.2fV", level, mv / 1000.0f);
  row(y, "Battery", buf, level < 20 ? TFT_RED : TFT_GREEN); y += step;

  if (netMode() == WifiMode::Local) {
    row(y, "Wi-Fi", netName(), TFT_GREEN); y += step;
    row(y, "Password", netPassword(), TFT_YELLOW); y += step;
    row(y, "Open", netIp(), TFT_WHITE); y += step;
    snprintf(buf, sizeof(buf), "%d", netStations());
    row(y, "Joined", buf, TFT_WHITE); y += step;
  } else if (netMode() == WifiMode::Online) {
    const bool joined = strcmp(netIp(), "none") != 0;
    row(y, "Network", netHome()[0] ? netHome() : "none", TFT_WHITE); y += step;
    row(y, "Status", netStatus(), joined ? TFT_GREEN : TFT_YELLOW); y += step;
    if (joined || !netProblem()[0]) {
      row(y, "Address", netIp(), TFT_WHITE); y += step;
    } else {
      row(y, "Problem", netProblem(), TFT_RED); y += step;
    }
    date(y, now); y += step;
  } else {
    bool chg = M5.Power.isCharging();
    row(y, "Charging", chg ? "Yes" : "No", chg ? TFT_YELLOW : TFT_WHITE); y += step;

    date(y, now); y += step;

    uint32_t s = millis() / 1000;
    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    row(y, "Uptime", buf, TFT_WHITE); y += step;

    row(y, "Chip", ESP.getChipModel(), TFT_WHITE); y += step;
  }

  snprintf(buf, sizeof(buf), "%lu KB", (unsigned long)(ESP.getFreeHeap() / 1024));
  row(y, "Free RAM", buf, TFT_WHITE); y += step;

  help("B: next   A: change", "hold A / PWR: back");
}

// One field of the editor: orange and underlined when it is the one A changes
static void piece(int x, int y, const char* text, bool sel) {
  canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
  canvas.drawString(text, x, y);
  if (sel) canvas.fillRect(x, y + canvas.fontHeight() + 2, canvas.textWidth(text), 2, ACCENT);
}

static void drawEditor() {
  char buf[8];
  titleBar("SET CLOCK");

  canvas.setTextSize(3);  // HH:MM, 90 px wide. The font is fixed-width
  int unit = canvas.textWidth("0");
  int x = (canvas.width() - 5 * unit) / 2;
  snprintf(buf, sizeof(buf), "%02u", draft.hour);
  piece(x, 50, buf, field == HOUR);
  piece(x + 2 * unit, 50, ":", false);
  snprintf(buf, sizeof(buf), "%02u", draft.minute);
  piece(x + 3 * unit, 50, buf, field == MINUTE);

  canvas.setTextSize(2);  // YYYY-MM-DD, 120 px wide
  unit = canvas.textWidth("0");
  x = (canvas.width() - 10 * unit) / 2;
  snprintf(buf, sizeof(buf), "%04u", draft.year);
  piece(x, 100, buf, field == YEAR);
  piece(x + 4 * unit, 100, "-", false);
  snprintf(buf, sizeof(buf), "%02u", draft.month);
  piece(x + 5 * unit, 100, buf, field == MONTH);
  piece(x + 7 * unit, 100, "-", false);
  snprintf(buf, sizeof(buf), "%02u", draft.day);
  piece(x + 8 * unit, 100, buf, field == DAY);

  canvas.setTextSize(1);
  if (clockSource() == ClockSource::Millis) {
    canvas.setTextColor(TFT_YELLOW);
    canvas.drawCenterString("no RTC: kept until power-off", canvas.width() / 2, 140);
  }
  help("B: next   A: +1", "hold A / PWR: done");
}

static void drawPassword() {
  titleBar("NEW PASS");
  canvas.setTextSize(1);
  const int mid = canvas.width() / 2;
  if (password == PASSWORD_SHOWN) {
    canvas.setTextColor(DIM);
    canvas.drawCenterString("Join", mid, 44);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawCenterString(netName(), mid, 58);
    canvas.setTextColor(DIM);
    canvas.drawCenterString("with the password", mid, 80);
    canvas.setTextSize(2);
    canvas.setTextColor(TFT_YELLOW);
    canvas.drawCenterString(netPassword(), mid, 96);
    help("", "A / PWR: done");
    return;
  }
  canvas.setTextColor(TFT_WHITE);
  canvas.drawCenterString("Make a new Wi-Fi", mid, 44);
  canvas.drawCenterString("password for the", mid, 58);
  canvas.drawCenterString("Stick's network?", mid, 72);
  canvas.setTextColor(DIM);
  canvas.drawCenterString("Every phone must", mid, 96);
  canvas.drawCenterString("join it again.", mid, 110);
  if (netMode() != WifiMode::Local) {
    canvas.setTextColor(TFT_YELLOW);
    canvas.drawCenterString("Set Net to Local.", mid, 134);
    help("", "B / PWR: back");
  } else {
    help("hold A: make it", "B / PWR: back");
  }
}

static void drawSettings() {
  if (editing) {
    drawEditor();
  } else if (password != PASSWORD_CLOSED) {
    drawPassword();
  } else {
    drawList();
  }
  displayPush();
}

static void printInfo() {
  char rtc[16] = "none";
  if (clockSource() != ClockSource::Millis) {
    DateTime t = fromEpoch(clockNow());
    snprintf(rtc, sizeof(rtc), "%02u:%02u:%02u", t.hour, t.minute, t.second);
  }
  Serial.printf("[settings] bright=%d%% vol=%s | battery=%ld%% %dmV charging=%s | rtc=%s | heap=%luKB | wifi=%s\n",
                BRIGHTNESS_PCT[settings.brightnessLevel], VOLUME_NAMES[settings.volumeLevel],
                (long)M5.Power.getBatteryLevel(), M5.Power.getBatteryVoltage(),
                M5.Power.isCharging() ? "yes" : "no", rtc,
                (unsigned long)(ESP.getFreeHeap() / 1024), WIFI_MODE_NAMES[static_cast<uint8_t>(netMode())]);
}

const char* settingsSelName() {
  return ITEM_NAMES[selected];
}

static void printDraft(const char* what) {
  Serial.printf("Clock: %s%04u-%02u-%02u %02u:%02u\n", what, draft.year, draft.month, draft.day,
                draft.hour, draft.minute);
}

static void addOne(Field f) {
  switch (f) {
    case HOUR:   draft.hour = (draft.hour + 1) % 24; break;
    case MINUTE: draft.minute = (draft.minute + 1) % 60; break;
    case YEAR:   draft.year = draft.year < MIN_YEAR || draft.year >= MAX_YEAR ? MIN_YEAR : draft.year + 1; break;
    case MONTH:  draft.month = draft.month % 12 + 1; break;
    case DAY:    draft.day = draft.day % daysInMonth(draft.year, draft.month) + 1; break;
    case NUM_FIELDS: break;
  }
  draft.day = std::min(draft.day, daysInMonth(draft.year, draft.month));  // Jan 31, then Feb: 28
}

static void openEditor() {
  editing = true;
  opened = draft = fromEpoch(clockNow());
  field = HOUR;
  printDraft("edit ");
}

// Applies what the player changed as a step from the clock's time now, so the seconds and
// the time spent editing are kept.
static void closeEditor() {
  editing = false;
  int64_t delta = int64_t(toEpoch(draft)) - toEpoch(opened);
  if (delta == 0) {
    Serial.println("Clock: unchanged");
    return;
  }
  setClock(clockNow() + delta, ClockSetBy::Hand);
  Serial.printf("Clock: set %+lld s\n", (long long)delta);
}

static void settingsEnter() {
  selected = ITEM_BRIGHTNESS;
  editing = false;
  password = PASSWORD_CLOSED;
  lastRefresh = millis();
  drawSettings();
  printInfo();
  Serial.println("Open settings");
}

// The editor's buttons. Returns true when the screen needs a redraw.
static bool editorUpdate(const InputEvents& in) {
  if (in.aHold || in.pwrClick) {
    closeEditor();
    soundTone(2000, 60);
  } else if (in.bPress) {
    field = Field((field + 1) % NUM_FIELDS);
    soundTone(1200, 30);
    Serial.printf("Clock: field %s\n", FIELD_NAMES[field]);
  } else if (in.aClick) {
    addOne(field);
    soundTone(2000, 30);
    printDraft("");
  } else {
    return false;
  }
  return true;
}

// New Wi-Fi password's buttons. Returns true when the screen needs a redraw.
static bool passwordUpdate(const InputEvents& in) {
  if (password == PASSWORD_SHOWN) {
    if (!in.aClick && !in.aHold && !in.pwrClick) return false;
    password = PASSWORD_CLOSED;
  } else if (in.bPress || in.pwrClick) {
    password = PASSWORD_CLOSED;
    soundTone(800, 40);
  } else if (in.aHold && netNewPassword()) {
    password = PASSWORD_SHOWN;
    soundTone(2000, 60);
  } else {
    return false;
  }
  return true;
}

static ScreenId settingsUpdate(const InputEvents& in, uint32_t now) {
  bool dirty = false;

  if (editing) {
    dirty = editorUpdate(in);
  } else if (password != PASSWORD_CLOSED) {
    dirty = passwordUpdate(in);
  } else if (in.aHold || in.pwrClick) {
    return ScreenId::Pet;  // settingsExit() saves
  } else if (in.bPress) {  // next item
    selected = (selected + 1) % NUM_ITEMS;
    soundTone(1200, 30);
    dirty = true;
  } else if (in.aClick) {  // change value
    if (selected == ITEM_BRIGHTNESS) {
      settings.brightnessLevel = (settings.brightnessLevel + 1) % NUM_BRIGHTNESS;
    } else if (selected == ITEM_VOLUME) {
      settings.volumeLevel = (settings.volumeLevel + 1) % NUM_VOLUME;
    } else if (selected == ITEM_WIFI) {
      settings.wifi = nextWifiMode(netMode());
    } else if (selected == ITEM_NEW_PASSWORD) {
      password = PASSWORD_ASKING;
    } else {
      openEditor();
    }
    applySettings();
    soundTone(2000, 60);  // plays at the new volume, so you can hear it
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
