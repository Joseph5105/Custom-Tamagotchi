#include <M5Unified.h>
#include <algorithm>
#include "calendar.h"
#include "clock.h"
#include "display.h"
#include "input.h"
#include "net.h"
#include "screen.h"
#include "settings.h"
#include "settings_menu.h"
#include "sound.h"
#include "storage.h"

// Every phrase this screen draws, apart from the menu's (settings_menu.h). Each is a row of
// include/strings.def, so a translation changes the table only. Help lines list the bottom one last.
namespace text {
constexpr Str HELP_LIST[] = {Str::HelpList1, Str::HelpHoldBack};
constexpr Str HELP_INFO[] = {Str::HelpHoldBack};
constexpr Str HELP_EDITOR[] = {Str::HelpEditor1, Str::HelpHoldDone};
constexpr Str HELP_CONFIRM[] = {Str::HelpConfirm1, Str::HelpHoldBack};
constexpr Str HELP_DONE[] = {Str::HelpDone};
constexpr Str HELP_ANY[] = {Str::HelpAny};
constexpr Str HELP_CONTROLS[] = {Str::HelpCards, Str::HelpHoldBack};
constexpr const char* OPENS = ">";

// A question before a step that can't be undone: `ask` in white, `warn` in grey under it
struct Question {
  Str title;
  Str ask[3];
  uint8_t asks;
  Str warn[2];
};
constexpr Question NEW_PASS = {Str::AskPassTitle, {Str::AskPass1, Str::AskPass2, Str::AskPass3}, 3,
                               {Str::AskPassWarn1, Str::AskPassWarn2}};
constexpr Str NEW_PASS_LOCAL_ONLY[] = {Str::LocalOnly1, Str::LocalOnly2};
constexpr Question NEW_EGG = {Str::AskEggTitle, {Str::AskEgg1, Str::AskEgg2}, 2, {Str::AskEggWarn1, Str::AskEggWarn2}};

// The Network page's Online rows (net.h)
constexpr Str NET_STATUS[] = {Str::NetNone, Str::NetNotSetUp, Str::NetJoining, Str::NetJoinedNow, Str::NetRetry};
constexpr Str NET_PROBLEM[] = {Str::NetNone, Str::NetNotFound, Str::NetBadPass, Str::NetNoAnswer, Str::NetFailed};
static_assert(sizeof(NET_STATUS) / sizeof(NET_STATUS[0]) == static_cast<int>(NetStatus::Retry) + 1,
              "one label per NetStatus");
static_assert(sizeof(NET_PROBLEM) / sizeof(NET_PROBLEM[0]) == sizeof(NET_PROBLEM_NAMES) / sizeof(NET_PROBLEM_NAMES[0]),
              "one label per NetProblem");
}  // namespace text

// Set clock edits these fields, in this order: B moves to the next one, A adds 1.
enum Field { HOUR, MINUTE, YEAR, MONTH, DAY, NUM_FIELDS };
static constexpr const char* FIELD_NAMES[] = {"hour", "minute", "year", "month", "day"};
static constexpr uint16_t MIN_YEAR = 2025, MAX_YEAR = 2099;  // the RTC stores up to 2099

static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(150, 150, 170);
static constexpr uint16_t BG     = lgfx::color565(20, 22, 35);
static constexpr uint16_t SEL_BG = lgfx::color565(70, 55, 30);

static MenuCursor cursor = menuStart();
static uint8_t card = 0;  // the Controls card that shows
static uint32_t lastRefresh = 0;

// The Set clock editor is the Clock page. It edits a draft of the time it opened at.
static DateTime opened;
static DateTime draft;
static Field field = HOUR;

// What shows over the page: nothing, the question for the entry `asked`, New pass's notice that
// it needs Local, or the new password.
enum class Over : uint8_t { None, Asking, LocalOnly, PassShown };
static Over over = Over::None;
static Item asked = Item::NewPass;
static Confirm confirm = confirmStart();

static void row(int y, Str label, const char* value, uint16_t valueColor) {
  canvas.setTextColor(DIM);
  canvas.drawString(tr(label), 6, y);
  canvas.setTextColor(valueColor);
  canvas.drawRightString(value, canvas.width() - 6, y);
}

static void titleBar(Str title) {
  canvas.fillScreen(BG);
  canvas.fillRect(0, 0, canvas.width(), 22, ACCENT);
  canvas.setTextColor(TFT_BLACK);
  useFont(Text::Large);
  canvas.drawString(tr(title), 6, 4);
}

// The help lines, the last 14 px from the bottom and each above it a Small line and 4 px higher
template <size_t N>
static void help(const Str (&lines)[N]) {
  useFont(Text::Small);
  canvas.setTextColor(DIM);
  for (size_t i = 0; i < N; i++) {
    const int y = canvas.height() - 14 - int(N - 1 - i) * (smallH() + 4);
    canvas.drawCenterString(tr(lines[i]), canvas.width() / 2, y);
  }
}

// Small lines centred, 14 px apart. Returns the y under the last.
static int centred(int y, const Str* each, int n, uint16_t color) {
  useFont(Text::Small);
  canvas.setTextColor(color);
  for (int i = 0; i < n; i++, y += 14) canvas.drawCenterString(tr(each[i]), canvas.width() / 2, y);
  return y;
}

// What an entry shows on the right of its row
static const char* valueText(const Entry& e, char (&buf)[8]) {
  switch (e.item) {
    case Item::Bright:
      snprintf(buf, sizeof(buf), "%d%%", BRIGHTNESS_PCT[settings.brightnessLevel]);
      return buf;
    case Item::Volume: return tr(VOLUME_LABELS[settings.volumeLevel]);
    case Item::Net:    return tr(WIFI_MODE_LABELS[static_cast<uint8_t>(netMode())]);
    default:           return e.kind == Kind::Open ? text::OPENS : "";
  }
}

// Language's row: the language in use, named in its own script, and on the right, Small and grey,
// the word for "language" in the other one. Someone who can read only one of them finds the row.
static void languageRow(int y, bool sel) {
  canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
  canvas.drawString(tr(Str::LangName), 6, y);
  const Lang other = nextLang(settings.lang);
  useFont(Text::Small, other);
  canvas.setTextColor(sel ? ACCENT : DIM);
  canvas.drawRightString(tr(Str::LangWord, other), canvas.width() - 6, y + (16 - smallH(other)) / 2);
  useFont(Text::Large);
}

// The page's entries, Large, the cursor's on a highlight. Returns the y under the last.
static int entryRows(Page page) {
  char buf[8];
  int y = 32;
  useFont(Text::Large);
  for (uint8_t at = 0; at < entryCount(page); at++, y += 22) {
    const Entry& e = *selectedEntry({page, at});
    const bool sel = cursor == MenuCursor{page, at};
    if (sel) canvas.fillRoundRect(2, y - 3, canvas.width() - 4, 20, 4, SEL_BG);
    if (e.item == Item::Language) {
      languageRow(y, sel);
      continue;
    }
    canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
    canvas.drawString(tr(e.label), 6, y);
    canvas.setTextColor(sel ? ACCENT : e.kind == Kind::Open ? DIM : TFT_WHITE);
    canvas.drawRightString(valueText(e, buf), canvas.width() - 6, y);
  }
  return y;
}

// The network that runs now, under Network's entries
static void networkRows(int y) {
  char buf[24];
  canvas.drawFastHLine(6, y, canvas.width() - 12, DIM);
  y += 8;
  useFont(Text::Small);
  const int step = smallH() + 4;
  if (netMode() == WifiMode::Local) {
    row(y, Str::NetWifiName, netName(), TFT_GREEN); y += step;
    row(y, Str::NetPassword, netPassword(), TFT_YELLOW); y += step;
    row(y, Str::NetOpen, netIp(), TFT_WHITE); y += step;
    snprintf(buf, sizeof(buf), "%d", netStations());
    row(y, Str::NetJoined, buf, TFT_WHITE);
  } else if (netMode() == WifiMode::Online) {
    const bool joined = strcmp(netIp(), "none") != 0;
    row(y, Str::NetHome, netHome()[0] ? netHome() : tr(Str::NetNone), TFT_WHITE); y += step;
    const NetStatus status = netStatus();
    snprintf(buf, sizeof(buf), tr(text::NET_STATUS[static_cast<uint8_t>(status)]), (unsigned long)netRetryS());
    row(y, Str::NetStatusRow, status == NetStatus::None ? "" : buf, joined ? TFT_GREEN : TFT_YELLOW); y += step;
    if (joined || netProblem() == NetProblem::None) {
      row(y, Str::NetAddress, netIp(), TFT_WHITE);
    } else {
      row(y, Str::NetProblemRow, tr(text::NET_PROBLEM[static_cast<uint8_t>(netProblem())]), TFT_RED);
    }
  } else {
    canvas.setTextColor(DIM);
    canvas.drawCenterString(tr(Str::NetIsOff), canvas.width() / 2, y);
  }
}

static void drawAbout() {
  char buf[24];
  useFont(Text::Small);
  int y = 34;
  const int step = 16;

  const int level = M5.Power.getBatteryLevel();
  snprintf(buf, sizeof(buf), "%d%%  %.2fV", level, M5.Power.getBatteryVoltage() / 1000.0f);
  row(y, Str::AboutBattery, buf, level < 20 ? TFT_RED : TFT_GREEN); y += step;

  const bool chg = M5.Power.isCharging();
  row(y, Str::AboutCharging, tr(chg ? Str::Yes : Str::No), chg ? TFT_YELLOW : TFT_WHITE); y += step;

  row(y, Str::AboutFirmware, FW_VERSION_NAME, TFT_WHITE); y += step;

  const uint32_t s = millis() / 1000;
  snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60),
           (unsigned long)(s % 60));
  row(y, Str::AboutUptime, buf, TFT_WHITE); y += step;

  row(y, Str::AboutChip, ESP.getChipModel(), TFT_WHITE); y += step;

  snprintf(buf, sizeof(buf), "%lu KB", (unsigned long)(ESP.getFreeHeap() / 1024));
  row(y, Str::AboutFreeRam, buf, TFT_WHITE);
}

static void drawControls() {
  const ControlCard& c = CONTROL_CARDS[card];
  char buf[8];
  snprintf(buf, sizeof(buf), "%d/%d", card + 1, NUM_CONTROL_CARDS);
  useFont(Text::Small);
  canvas.setTextColor(TFT_BLACK);
  canvas.drawRightString(buf, canvas.width() - 6, 12 - smallH() / 2);  // centred in the title bar
  useFont(Text::Large);
  canvas.setTextColor(ACCENT);
  canvas.drawString(tr(c.title), 6, 32);
  useFont(Text::Small);
  int y = 58;
  for (const Control& r : c.rows) {
    canvas.setTextColor(ACCENT);
    canvas.drawString(tr(r.keys), 6, y);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString(tr(r.does), 12, y + smallH() + 3);
    y += 30;
  }
}

// One field of the editor: orange and underlined when it is the one A changes
static void piece(int x, int y, const char* digits, bool sel) {
  canvas.setTextColor(sel ? ACCENT : TFT_WHITE);
  canvas.drawString(digits, x, y);
  if (sel) canvas.fillRect(x, y + canvas.fontHeight() + 2, canvas.textWidth(digits), 2, ACCENT);
}

static void drawEditor() {
  char buf[8];
  canvas.setFont(&fonts::Font0);  // digits in either language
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

  useFont(Text::Small);
  if (clockSource() == ClockSource::Millis) {
    canvas.setTextColor(TFT_YELLOW);
    canvas.drawCenterString(tr(Str::ClockNoRtc), canvas.width() / 2, 140);
  }
}

// A No and a Yes box side by side, the cursor's filled
static void answerBoxes(int y) {
  const int w = 52, h = 24, gap = 11;
  const int x0 = (canvas.width() - 2 * w - gap) / 2;
  useFont(Text::Large);
  for (int i = 0; i < 2; i++) {
    const bool sel = (i == 1) == confirm.onYes;
    const int x = x0 + i * (w + gap);
    if (sel) {
      canvas.fillRoundRect(x, y, w, h, 4, ACCENT);
    } else {
      canvas.drawRoundRect(x, y, w, h, 4, DIM);
    }
    canvas.setTextColor(sel ? TFT_BLACK : TFT_WHITE);
    canvas.drawCenterString(tr(i ? Str::Yes : Str::No), x + w / 2, y + 5);
  }
}

static const text::Question& question(Item item) {
  return item == Item::NewEgg ? text::NEW_EGG : text::NEW_PASS;
}

static void drawOver() {
  const int mid = canvas.width() / 2;
  if (over == Over::Asking) {
    const text::Question& q = question(asked);
    titleBar(q.title);
    const int y = centred(40, q.ask, q.asks, TFT_WHITE);
    centred(y + 8, q.warn, 2, DIM);
    answerBoxes(150);
    help(text::HELP_CONFIRM);
  } else if (over == Over::LocalOnly) {
    titleBar(text::NEW_PASS.title);
    centred(60, text::NEW_PASS_LOCAL_ONLY, 2, TFT_YELLOW);
    help(text::HELP_ANY);
  } else {
    titleBar(text::NEW_PASS.title);
    useFont(Text::Small);
    canvas.setTextColor(DIM);
    canvas.drawCenterString(tr(Str::PassJoin), mid, 44);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawCenterString(netName(), mid, 58);
    canvas.setTextColor(DIM);
    canvas.drawCenterString(tr(Str::PassWith), mid, 80);
    useFont(Text::Large);
    canvas.setTextColor(TFT_YELLOW);
    canvas.drawCenterString(netPassword(), mid, 96);
    help(text::HELP_DONE);
  }
}

static void drawSettings() {
  if (over != Over::None) {
    drawOver();
  } else {
    titleBar(PAGE_TITLES[static_cast<uint8_t>(cursor.page)]);
    switch (cursor.page) {
      case Page::Menu:    entryRows(Page::Menu); help(text::HELP_LIST); break;
      case Page::Network: networkRows(entryRows(Page::Network)); help(text::HELP_LIST); break;
      case Page::Pet:     entryRows(Page::Pet); help(text::HELP_LIST); break;
      case Page::Controls: drawControls(); help(text::HELP_CONTROLS); break;
      case Page::Clock:   drawEditor(); help(text::HELP_EDITOR); break;
      case Page::About:   drawAbout(); help(text::HELP_INFO); break;
    }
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

const char* settingsSelName() { return menuSelName(cursor); }
const char* settingsPageName() { return PAGE_NAMES[static_cast<uint8_t>(cursor.page)]; }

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
  opened = draft = fromEpoch(clockNow());
  field = HOUR;
  printDraft("edit ");
}

// Applies what the player changed as a step from the clock's time now, so the seconds and
// the time spent editing are kept.
static void closeEditor() {
  int64_t delta = int64_t(toEpoch(draft)) - toEpoch(opened);
  if (delta == 0) {
    Serial.println("Clock: unchanged");
    return;
  }
  setClock(clockNow() + delta, ClockSetBy::Hand);
  Serial.printf("Clock: set %+lld s\n", (long long)delta);
}

static void settingsEnter() {
  cursor = menuStart();
  over = Over::None;
  lastRefresh = millis();
  drawSettings();
  printInfo();
  Serial.println("Open settings");
}

// Hold A or PWR on a page: back to the menu
static void backToMenu() {
  cursor = *menuBack(cursor);
  Serial.println("Settings: menu");
}

// The editor's buttons. Returns true when the screen needs a redraw.
static bool editorUpdate(const InputEvents& in) {
  if (in.aHold || in.pwrClick) {
    closeEditor();
    backToMenu();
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

// The question's buttons. Sets `dirty` when the screen needs a redraw. A new egg goes to the pet
// screen, to show it.
static ScreenId askedUpdate(const InputEvents& in, bool& dirty) {
  const Answer answer = confirmStep(confirm, in);
  const char* name = menuSelName(cursor);
  if (answer == Answer::Waiting) {
    if (!in.bPress) return ScreenId::Settings;
    soundTone(1200, 30);
    Serial.printf("Settings: %s on %s\n", name, confirm.onYes ? "yes" : "no");
    dirty = true;
    return ScreenId::Settings;
  }
  over = Over::None;
  dirty = true;
  Serial.printf("Settings: %s, %s\n", name, answer == Answer::Yes ? "yes" : "no");
  if (answer == Answer::Yes && asked == Item::NewEgg) {
    petNewEgg();
    return ScreenId::Pet;  // main saves the egg, then settingsExit() the settings
  }
  if (answer == Answer::Yes && asked == Item::NewPass && netNewPassword()) {
    over = Over::PassShown;
    soundTone(2000, 60);
  } else {
    soundTone(800, 40);
  }
  return ScreenId::Settings;
}

// The notice and the new password: any of A, B or PWR closes them.
static bool noticeUpdate(const InputEvents& in) {
  if (!in.aClick && !in.aHold && !in.bPress && !in.pwrClick) return false;
  over = Over::None;
  soundTone(800, 40);
  return true;
}

// A on the entry under the cursor
static void pick(const Entry& e) {
  switch (e.kind) {
    case Kind::Value:
      if (e.item == Item::Bright) {
        settings.brightnessLevel = (settings.brightnessLevel + 1) % NUM_BRIGHTNESS;
      } else if (e.item == Item::Volume) {
        settings.volumeLevel = (settings.volumeLevel + 1) % NUM_VOLUME;
      } else if (e.item == Item::Net) {
        settings.wifi = nextWifiMode(netMode());
      } else if (e.item == Item::Language) {
        settings.lang = nextLang(settings.lang);
        Serial.printf("Settings: lang=%s\n", LANG_NAMES[static_cast<uint8_t>(settings.lang)]);
      }
      applySettings();
      break;
    case Kind::Open:
      cursor = menuOpen(e.opens);
      Serial.printf("Settings: page %s\n", PAGE_NAMES[static_cast<uint8_t>(cursor.page)]);
      if (cursor.page == Page::Clock) openEditor();
      card = 0;
      break;
    case Kind::Confirm:
      asked = e.item;
      if (e.item == Item::NewPass && netMode() != WifiMode::Local) {
        over = Over::LocalOnly;
        Serial.printf("Settings: %s needs local\n", e.name);
      } else {
        over = Over::Asking;
        confirm = confirmStart();
        Serial.printf("Settings: %s asks\n", e.name);
      }
      break;
  }
  soundTone(2000, 60);  // after applySettings(), so a volume change plays at the new volume
}

static ScreenId settingsUpdate(const InputEvents& in, uint32_t now) {
  bool dirty = false;

  if (over == Over::Asking) {
    const ScreenId next = askedUpdate(in, dirty);
    if (next != ScreenId::Settings) return next;
  } else if (over != Over::None) {
    dirty = noticeUpdate(in);
  } else if (cursor.page == Page::Clock) {
    dirty = editorUpdate(in);
  } else if (in.aHold || in.pwrClick) {
    if (cursor.page == Page::Menu) return ScreenId::Pet;  // settingsExit() saves
    backToMenu();
    soundTone(800, 40);
    dirty = true;
  } else if (in.bPress && cursor.page == Page::Controls) {
    card = (card + 1) % NUM_CONTROL_CARDS;
    Serial.printf("Controls: card %d\n", card + 1);
    soundTone(1200, 30);
    dirty = true;
  } else if (in.bPress && entryCount(cursor.page)) {
    cursor = menuNext(cursor);
    soundTone(1200, 30);
    dirty = true;
  } else if (in.aClick && selectedEntry(cursor)) {
    pick(*selectedEntry(cursor));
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
