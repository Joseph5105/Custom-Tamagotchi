#include "display.h"

M5Canvas canvas(&M5.Display);

void displayBegin() {
  M5.Display.setRotation(0);  // portrait (tall): 135 x 240. Use 2 if upside down
  canvas.createSprite(M5.Display.width(), M5.Display.height());
}

#ifdef TAMA_TEST_HOOK
#include <esp_rom_crc.h>

constexpr uint8_t PUSHES = 64;  // more than a second of pushes at the fastest redraw
static uint32_t pushAt[PUSHES];  // millis() of the latest pushes, a ring
static uint8_t pushes = 0;       // pushes so far, wrapping. 256 is a multiple of PUSHES

void displayPush() {
  canvas.pushSprite(0, 0);
  pushAt[pushes++ % PUSHES] = millis();
}

unsigned displayFps() {
  const uint32_t now = millis();
  unsigned n = 0;
  for (uint32_t at : pushAt) n += at && now - at < 1000;
  return n;
}

// The dump format is in tools/shot.py. A run is 3 bytes, its length - 1 and its RGB565 color
// high byte first, printed as 4 base64 chars, so every line holds whole runs.
constexpr int LINE_RUNS = 30;
constexpr int MAX_RUN = 256;

void displayShot() {
  static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const uint16_t* px = static_cast<const uint16_t*>(canvas.getBuffer());  // RGB565, bytes swapped
  const int n = canvas.width() * canvas.height();
  Serial.printf("[shot begin] w=%d h=%d scene=none t=%lu\n", (int)canvas.width(), (int)canvas.height(),
                (unsigned long)pushAt[uint8_t(pushes - 1) % PUSHES]);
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
