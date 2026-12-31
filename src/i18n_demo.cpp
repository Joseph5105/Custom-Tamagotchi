#ifdef TAMA_TEST_HOOK
// Test build: the hook's c shows a sample screen in Traditional Chinese, from include/strings.def
// and the subset fonts, until the next c. Phase 1 of the Language setting: it shows how the text
// looks on the Stick, and prints how long it took to draw.
#include <M5Unified.h>
#include "display.h"
#include "font_zh.h"
#include "i18n.h"

static const lgfx::U8g2font ZH_12(FONT_ZH_12_DATA);
static const lgfx::U8g2font ZH_16(FONT_ZH_16_DATA);
static constexpr uint16_t BG     = lgfx::color565(12, 14, 26);
static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(120, 120, 140);

static const char* zh(Str s) { return tr(s, Lang::ZhHant); }

static void row(int y, Str label, const char* value) {
  canvas.setTextColor(TFT_WHITE);
  canvas.drawString(zh(label), 6, y);
  canvas.setTextColor(TFT_GREEN);
  canvas.drawRightString(value, canvas.width() - 6, y);
}

static void draw() {
  char buf[32];
  canvas.fillScreen(BG);
  canvas.setTextSize(1);
  canvas.fillRect(0, 0, canvas.width(), 22, ACCENT);
  canvas.setFont(&ZH_16);
  canvas.setTextColor(TFT_BLACK);
  canvas.drawString(zh(Str::SetTitle), 6, 3);

  canvas.setFont(&ZH_12);
  int y = 28;
  const int step = 15;
  row(y, Str::SetBright, "80%"); y += step;
  row(y, Str::SetVolume, zh(Str::VolumeLow)); y += step;
  row(y, Str::SetNet, zh(Str::WifiLocal)); y += step;
  row(y, Str::SetBattery, "87%  4.05V"); y += step;
  snprintf(buf, sizeof(buf), zh(Str::NetRetry), 12UL);
  row(y, Str::SetStatus, buf); y += step;
  snprintf(buf, sizeof(buf), zh(Str::StatAgeDays), 3UL, 5UL);
  row(y, Str::StatAge, buf); y += step;
  snprintf(buf, sizeof(buf), zh(Str::StatStageForm), zh(Str::StageAdult), zh(Str::FormTabby));
  row(y, Str::StatStage, buf); y += step;
  row(y, Str::SetLanguage, zh(Str::LangName)); y += step;

  const int mid = canvas.width() / 2;
  canvas.setFont(&ZH_16);  // the size the setup question and the Updating screen draw at
  canvas.setTextColor(ACCENT);
  snprintf(buf, sizeof(buf), "%s 50 %%", zh(Str::UpdUpdating));
  canvas.drawCenterString(buf, mid, y + 4);

  canvas.setFont(&ZH_12);
  canvas.setTextColor(TFT_RED);
  canvas.drawCenterString("找不到: 龘", mid, y + 26);  // 龘 isn't in the font: it draws as a box
  canvas.setTextColor(DIM);
  canvas.drawCenterString(zh(Str::SetHelp2), mid, canvas.height() - 14);
}

void i18nDemoShow() {
  const uint32_t t0 = micros();
  draw();
  const uint32_t drawUs = micros() - t0;
  char buf[32];
  snprintf(buf, sizeof(buf), "draw %lu us", (unsigned long)drawUs);
  canvas.setFont(&fonts::Font0);  // every other screen draws with the default font
  canvas.setTextColor(DIM);
  canvas.drawCenterString(buf, canvas.width() / 2, canvas.height() - 30);
  displayNoteScene("zh-demo", "");
  const uint32_t t1 = micros();
  displayPush();
  Serial.printf("[zh] draw_us=%lu push_us=%lu heap=%lu\n", (unsigned long)drawUs,
                (unsigned long)(micros() - t1), (unsigned long)ESP.getFreeHeap());
}
#endif
