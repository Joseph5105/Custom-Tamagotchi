#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "screen.h"
#include "sprites.h"

constexpr int SCALE = 4;                  // each sprite pixel = 4x4 screen pixels
constexpr int SPR_W = CAT_W * SCALE;      // 128
constexpr int SPR_H = CAT_H * SCALE;      // 160
constexpr uint16_t BG = lgfx::color565(30, 35, 60);  // soft night blue

// Animation state
static bool bobUp = false;                // 2-frame idle bob
static uint32_t lastBob = 0;
static uint32_t hopUntil = 0;             // cat is mid-hop until this time
static uint32_t blinkUntil = 0;           // eyes closed until this time
static uint32_t lastBlink = 0;
static uint32_t blinkGap = 3000;          // the next blink comes this long after the last
static bool wasAnimating = false;

static void drawCat(int yOffset, bool eyesClosed) {
  canvas.fillScreen(BG);
  int left = (canvas.width() - SPR_W) / 2;
  int top = (canvas.height() - SPR_H) / 2 + yOffset;

  for (int y = 0; y < CAT_H; y++) {
    for (int x = 0; x < CAT_W; x++) {
      uint8_t idx = CAT_PIXELS[y][x];
      if (idx == 0) continue;             // transparent
      // Blink: draw eyes (7) and shine (8) as fur, with an outline line in the middle row
      if (eyesClosed && (idx == 7 || idx == 8)) {
        idx = (y == 13) ? 1 : 2;
      }
      canvas.fillRect(left + x * SCALE, top + y * SCALE, SCALE, SCALE, CAT_PALETTE[idx]);
    }
  }
  canvas.pushSprite(0, 0);
}

static void redraw(uint32_t now) {
  int y = bobUp ? 3 : 0;
  if (now < hopUntil) y = -12;
  drawCat(y, now < blinkUntil);
}

static void petEnter() {
  redraw(millis());
}

static ScreenId petUpdate(const InputEvents& in, uint32_t now) {
  if (in.aHold) return ScreenId::Settings;  // hold A (1 s)

  bool dirty = false;

  // Idle bob every half second
  if (now - lastBob > 500) {
    lastBob = now;
    bobUp = !bobUp;
    dirty = true;
  }

  // Idle blink at a random 3-7 s interval
  if (now - lastBlink >= blinkGap) {
    lastBlink = now;
    blinkGap = random(3000, 7001);
    blinkUntil = now + 300;
    dirty = true;
  }

  // A (front), short press: hop with a happy chirp
  if (in.aClick) {
    M5.Speaker.tone(2000, 80);
    hopUntil = now + 200;
    dirty = true;
    Serial.println("BtnA: hop");
  }

  // PWR (left side): little squeak
  if (in.pwrClick) {
    M5.Speaker.tone(3000, 60);
    Serial.println("BtnPWR: squeak");
  }

  // Redraw when a hop or blink ends
  bool animating = now < hopUntil || now < blinkUntil;
  if (wasAnimating && !animating) dirty = true;
  wasAnimating = animating;

  if (dirty) redraw(now);
  return ScreenId::Pet;
}

static void petExit() {}

const Screen petScreen = {petEnter, petUpdate, petExit};
