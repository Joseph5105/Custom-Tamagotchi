#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "net.h"
#include "screen.h"
#include "settings.h"
#include "sound.h"

static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t DIM    = lgfx::color565(150, 150, 170);
static constexpr uint16_t BOX    = lgfx::color565(20, 22, 35);

static uint32_t shownLeftS = 0;  // the seconds the box last showed

static void draw(uint32_t leftS) {
  const int mid = canvas.width() / 2;
  canvas.fillRoundRect(4, 56, canvas.width() - 8, 128, 8, BOX);
  canvas.drawRoundRect(4, 56, canvas.width() - 8, 128, 8, ACCENT);
  useFont(Text::Large);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawCenterString(tr(Str::AskSave1), mid, 66);
  canvas.drawCenterString(tr(Str::AskSave2), mid, 86);
  canvas.setTextColor(ACCENT);
  canvas.drawCenterString(tr(Str::AskYes), mid, 116);
  canvas.drawCenterString(tr(Str::AskNo), mid, 136);
  char left[16];
  snprintf(left, sizeof(left), tr(Str::AskLeft), (unsigned long)leftS);
  useFont(Text::Small);
  canvas.setTextColor(DIM);
  canvas.drawCenterString(left, mid, 166);
  displayPush();
}

void setupPromptUpdate(const InputEvents& in) {
  // A press counts only for a question drawn in an earlier loop. netUpdate() runs before the
  // buttons are read, so a press in the loop a setup arrives came before anyone saw it.
  const bool shown = netSetupShown();
  if (shown && (in.aClick || in.yes || in.bPress || in.no)) {
    const bool save = in.aClick || in.yes;
    soundTone(save ? 2000 : 800, 60);
    netSetupAnswer(save);
    return;
  }
  const uint32_t leftS = (netSetupLeftMs() + 999) / 1000;
  if (!shown || leftS != shownLeftS) {
    if (!shown) soundTone(2000, 120);
    shownLeftS = leftS;
    draw(leftS);
    netSetupShow();
  }
}
