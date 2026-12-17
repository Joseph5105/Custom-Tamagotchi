#include <M5Unified.h>
#include <string.h>
#include "display.h"
#include "input.h"
#include "pet.h"
#include "screen.h"

static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(150, 150, 170);
static constexpr uint16_t BG     = lgfx::color565(20, 22, 35);
static constexpr uint16_t TRACK  = lgfx::color565(45, 48, 70);

static uint32_t lastDraw = 0;

static void row(int y, const char* label, const char* value) {
  canvas.setTextColor(DIM);
  canvas.drawString(label, 6, y);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawRightString(value, canvas.width() - 6, y);
}

// A stat's name and number, over a bar that is green, then yellow under 50, then red under 25
static void statBar(int y, const char* label, uint8_t value) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", value);
  row(y, label, buf);
  const int w = canvas.width() - 12;
  const uint16_t color = value >= 50 ? TFT_GREEN : value >= 25 ? TFT_YELLOW : TFT_RED;
  canvas.fillRect(6, y + 11, w, 6, TRACK);
  canvas.fillRect(6, y + 11, w * value / STAT_MAX, 6, color);
}

static void drawStats() {
  char buf[24];
  canvas.fillScreen(BG);

  canvas.fillRect(0, 0, canvas.width(), 22, ACCENT);
  canvas.setTextColor(TFT_BLACK);
  canvas.setTextSize(2);
  canvas.drawString("STATS", 6, 4);
  canvas.setTextSize(1);

  int y = 30;
  statBar(y, "Fullness", pet.fullness);   y += 24;
  statBar(y, "Happiness", pet.happiness); y += 24;
  statBar(y, "Hygiene", pet.hygiene);     y += 24;
  statBar(y, "Energy", pet.energy);       y += 24;

  canvas.drawFastHLine(6, y, canvas.width() - 12, DIM);
  y += 8;
  const int step = 14;
  const char* stage = stageName(pet.stage);
  const char* form = formName(pet.form);
  if (strcmp(stage, form)) {
    snprintf(buf, sizeof(buf), "%s (%s)", stage, form);  // Adult (Tabby)
  } else {
    snprintf(buf, sizeof(buf), "%s", stage);
  }
  row(y, "Stage", buf); y += step;
  uint32_t m = pet.ageMinutes;
  if (m < 24 * 60) {
    snprintf(buf, sizeof(buf), "%luh %02lum", (unsigned long)(m / 60), (unsigned long)(m % 60));
  } else {
    snprintf(buf, sizeof(buf), "%lud %02luh", (unsigned long)(m / (24 * 60)), (unsigned long)(m / 60 % 24));
  }
  row(y, "Age", buf); y += step;
  snprintf(buf, sizeof(buf), "%u", pet.poops);
  row(y, "Poops", buf); y += step;
  row(y, "Sleep", pet.asleep ? "Asleep" : "Awake"); y += step;
  row(y, "Health", pet.sick ? "Sick" : "Well"); y += step;
  snprintf(buf, sizeof(buf), "%u", pet.careMistakes);
  row(y, "Care mistakes", buf);

  canvas.setTextColor(DIM);
  canvas.drawCenterString("A / PWR: back", canvas.width() / 2, canvas.height() - 14);
  canvas.pushSprite(0, 0);
}

static void statsEnter() {
  lastDraw = millis();
  drawStats();
  Serial.println("Open stats");
}

static ScreenId statsUpdate(const InputEvents& in, uint32_t now) {
  if (in.aClick || in.aHold || in.pwrClick) return ScreenId::Pet;
  if (now - lastDraw >= 1000) {  // the pet lives on while you read, so keep the numbers fresh
    lastDraw = now;
    drawStats();
  }
  return ScreenId::Stats;
}

static void statsExit() {
  Serial.println("Close stats");
}

const Screen statsScreen = {statsEnter, statsUpdate, statsExit};
