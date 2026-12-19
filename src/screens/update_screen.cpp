#include <M5Unified.h>
#include "display.h"
#include "screen.h"

static constexpr uint16_t BG     = lgfx::color565(12, 14, 26);  // the pet screen's lights off
static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t TRACK  = lgfx::color565(40, 44, 70);

void updateScreenDraw(const char* title, int percent) {
  const int mid = canvas.width() / 2;
  canvas.fillScreen(BG);
  petDrawAsleep(170);
  canvas.setTextSize(2);
  canvas.setTextColor(TFT_WHITE);
  canvas.drawCenterString(title, mid, 182);
  if (percent >= 0) {
    char text[16];
    snprintf(text, sizeof(text), "%d %%", percent);
    canvas.setTextColor(ACCENT);
    canvas.drawCenterString(text, mid, 204);
    canvas.fillRoundRect(8, 226, canvas.width() - 16, 8, 3, TRACK);
    canvas.fillRoundRect(8, 226, (canvas.width() - 16) * percent / 100, 8, 3, ACCENT);
  }
  displayPush();
}
