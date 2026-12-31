#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "pet.h"
#include "screen.h"
#include "settings.h"

static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(150, 150, 170);
static constexpr uint16_t BG     = lgfx::color565(20, 22, 35);
static constexpr uint16_t TRACK  = lgfx::color565(45, 48, 70);

// What the screen calls each Stage and Form. A form named as its stage shows once: "Egg", not "Egg (Egg)".
constexpr Str STAGE_LABELS[] = {Str::StageEgg, Str::StageBaby, Str::StageChild, Str::StageTeen, Str::StageAdult,
                                Str::StageElder};
constexpr Str FORM_LABELS[] = {Str::StageEgg,   Str::StageBaby, Str::StageChild,  Str::StageTeen,
                               Str::FormGolden, Str::FormTabby, Str::FormScruffy, Str::StageElder};
static_assert(sizeof(STAGE_LABELS) / sizeof(STAGE_LABELS[0]) == static_cast<int>(Stage::Elder) + 1, "one per Stage");
static_assert(sizeof(FORM_LABELS) / sizeof(FORM_LABELS[0]) == static_cast<int>(Form::Elder) + 1, "one per Form");

static uint32_t lastDraw = 0;

static void row(int y, Str label, const char* value) {
  canvas.setTextColor(DIM);
  canvas.drawString(tr(label), 6, y);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawRightString(value, canvas.width() - 6, y);
}

// A stat's name and number, over a bar that is green, then yellow under 50, then red under 25
static void statBar(int y, Str label, uint8_t value) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", value);
  row(y, label, buf);
  const int w = canvas.width() - 12;
  const uint16_t color = value >= 50 ? TFT_GREEN : value >= 25 ? TFT_YELLOW : TFT_RED;
  const int barY = y + smallH() + 3;  // under the label in either language
  canvas.fillRect(6, barY, w, 6, TRACK);
  canvas.fillRect(6, barY, w * value / STAT_MAX, 6, color);
}

static void drawStats() {
  char buf[24];
  canvas.fillScreen(BG);

  canvas.fillRect(0, 0, canvas.width(), 22, ACCENT);
  canvas.setTextColor(TFT_BLACK);
  useFont(Text::Large);
  canvas.drawString(tr(Str::StatsTitle), 6, 4);
  useFont(Text::Small);

  int y = 30;
  statBar(y, Str::StatFullness, pet.fullness);   y += 24;
  statBar(y, Str::StatHappiness, pet.happiness); y += 24;
  statBar(y, Str::StatHygiene, pet.hygiene);     y += 24;
  statBar(y, Str::StatEnergy, pet.energy);       y += 24;

  canvas.drawFastHLine(6, y, canvas.width() - 12, DIM);
  y += 8;
  const int step = 14;
  const Str stage = STAGE_LABELS[static_cast<uint8_t>(pet.stage)];
  const Str form = FORM_LABELS[static_cast<uint8_t>(pet.form)];
  if (stage != form) {
    snprintf(buf, sizeof(buf), tr(Str::StatStageForm), tr(stage), tr(form));  // Adult (Tabby)
  } else {
    snprintf(buf, sizeof(buf), "%s", tr(stage));
  }
  row(y, Str::StatStage, buf); y += step;
  uint32_t m = pet.ageMinutes;
  if (m < 24 * 60) {
    snprintf(buf, sizeof(buf), tr(Str::StatAgeHours), (unsigned long)(m / 60), (unsigned long)(m % 60));
  } else {
    snprintf(buf, sizeof(buf), tr(Str::StatAgeDays), (unsigned long)(m / (24 * 60)), (unsigned long)(m / 60 % 24));
  }
  row(y, Str::StatAge, buf); y += step;
  snprintf(buf, sizeof(buf), "%u", pet.poops);
  row(y, Str::StatPoops, buf); y += step;
  row(y, Str::StatSleep, tr(pet.asleep ? Str::StatAsleep : Str::StatAwake)); y += step;
  row(y, Str::StatHealth, tr(pet.sick ? Str::StatSick : Str::StatWell)); y += step;
  snprintf(buf, sizeof(buf), "%u", pet.careMistakes);
  row(y, Str::StatMistakes, buf);

  canvas.setTextColor(DIM);
  canvas.drawCenterString(tr(Str::HelpBack), canvas.width() / 2, canvas.height() - 14);
  displayPush();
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
