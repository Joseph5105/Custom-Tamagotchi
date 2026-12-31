#include <M5Unified.h>
#include <optional>
#include "display.h"
#include "screen.h"
#include "settings.h"

static constexpr uint16_t BG     = lgfx::color565(12, 14, 26);  // the pet screen's lights off
static constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static constexpr uint16_t TRACK  = lgfx::color565(40, 44, 70);

// Straight onto the panel, since an install runs before the canvas exists. A new title draws the
// whole screen, and a new percent only the bar, so it doesn't flicker.
void updateScreenDraw(Str title, int percent) {
  static std::optional<Str> shown;
  M5GFX& d = M5.Display;
  const int mid = d.width() / 2;
  if (title != shown) {
    shown = title;
    d.setRotation(0);  // portrait, as displayBegin() sets it
    d.fillScreen(BG);
    petDrawAsleep(d, 170);
    useFont(Text::Large, d);
    d.setTextColor(TFT_WHITE);
    d.drawCenterString(tr(title), mid, 182);
  }
  d.fillRect(0, 204, d.width(), 36, BG);
  if (percent >= 0) {
    char text[16];
    snprintf(text, sizeof(text), "%d %%", percent);
    useFont(Text::Large, Lang::En, d);  // digits
    d.setTextColor(ACCENT);
    d.drawCenterString(text, mid, 204);
    d.fillRoundRect(8, 226, d.width() - 16, 8, 3, TRACK);
    d.fillRoundRect(8, 226, (d.width() - 16) * percent / 100, 8, 3, ACCENT);
  }
}
