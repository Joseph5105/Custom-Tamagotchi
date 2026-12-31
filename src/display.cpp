#include "display.h"
#include "font_zh.h"
#include "settings.h"

M5Canvas canvas(&M5.Display);

static const lgfx::U8g2font ZH_12(FONT_ZH_12_DATA);
static const lgfx::U8g2font ZH_16(FONT_ZH_16_DATA);

void useFont(Text size, Lang lang, lgfx::LovyanGFX& to) {
  const bool large = size == Text::Large;
  if (lang == Lang::En) {
    to.setFont(&fonts::Font0);
    to.setTextSize(large ? 2 : 1);
  } else {
    to.setFont(large ? &ZH_16 : &ZH_12);
    to.setTextSize(1);
  }
}

void useFont(Text size, lgfx::LovyanGFX& to) { useFont(size, settings.lang, to); }

int smallH(Lang lang) { return lang == Lang::En ? 8 : 12; }

int smallH() { return smallH(settings.lang); }

void displayBegin() {
  M5.Display.setRotation(0);  // portrait (tall): 135 x 240. Use 2 if upside down
  canvas.createSprite(M5.Display.width(), M5.Display.height());
}

#ifdef TAMA_TEST_HOOK
#include <esp_rom_crc.h>

constexpr uint8_t MAX_FPS = 64;
static uint32_t pushAt[MAX_FPS];
static uint8_t pushes = 0;
static_assert(256 % MAX_FPS == 0, "the uint8_t push count wraps onto the ring");

struct Frame { const char* scene; const char* fields; };  // what a push showed, for the shot's header
constexpr Frame NO_SCENE = {"none", ""};
static Frame noted = NO_SCENE;
static Frame pushed = NO_SCENE;

void displayNoteScene(const char* scene, const char* fields) { noted = {scene, fields}; }

void displayPush() {
  canvas.pushSprite(0, 0);
  pushAt[pushes++ % MAX_FPS] = millis();
  pushed = noted;
  noted = NO_SCENE;
}

unsigned displayFps() {
  const uint32_t now = millis();
  unsigned n = 0;
  for (uint32_t at : pushAt) n += at && now - at < 1000;
  return n;
}

// The dump format is in tools/shot.py.
constexpr int LINE_RUNS = 30;
constexpr int MAX_RUN = 256;

void displayShot() {
  static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const uint16_t* px = static_cast<const uint16_t*>(canvas.getBuffer());  // RGB565, bytes swapped
  const int n = canvas.width() * canvas.height();
  Serial.printf("[shot begin] w=%d h=%d scene=%s t=%lu%s\n", (int)canvas.width(), (int)canvas.height(),
                pushed.scene, (unsigned long)pushAt[uint8_t(pushes - 1) % MAX_FPS], pushed.fields);
  char line[LINE_RUNS * 4 + 1];
  int len = 0;
  for (int i = 0; i < n;) {
    int run = 1;
    while (i + run < n && run < MAX_RUN && px[i + run] == px[i]) run++;
    const uint32_t v = (uint32_t)(run - 1) << 16 | __builtin_bswap16(px[i]);
    for (int k = 18; k >= 0; k -= 6) line[len++] = B64[(v >> k) & 63];
    i += run;
    if (len == LINE_RUNS * 4 || i == n) {
      line[len] = '\0';
      Serial.println(line);
      len = 0;
    }
  }
  Serial.printf("[shot end] crc=%08lx\n",
                (unsigned long)esp_rom_crc32_le(0, reinterpret_cast<const uint8_t*>(px), n * 2));
}
#endif
