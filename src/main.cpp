#include <M5Unified.h>
#include "sprites.h"
#include "settings.h"
#include "input.h"

constexpr int SCALE = 4;                  // each sprite pixel = 4x4 screen pixels
constexpr int SPR_W = CAT_W * SCALE;      // 128
constexpr int SPR_H = CAT_H * SCALE;      // 160

uint16_t bgColor;
M5Canvas canvas(&M5.Display);             // off-screen buffer, so drawing doesn't flicker
int canvasX = 0;                          // where the canvas sits on screen

// Animation state
bool bobUp = false;                       // 2-frame idle bob
uint32_t lastBob = 0;
uint32_t hopUntil = 0;                    // cat is mid-hop until this time
uint32_t blinkUntil = 0;                  // eyes closed until this time

void drawCat(int yOffset, bool eyesClosed) {
  canvas.fillScreen(bgColor);
  int top = (canvas.height() - SPR_H) / 2 + yOffset;

  for (int y = 0; y < CAT_H; y++) {
    for (int x = 0; x < CAT_W; x++) {
      uint8_t idx = CAT_PIXELS[y][x];
      if (idx == 0) continue;             // transparent
      // Blink: draw eyes (7) and shine (8) as fur, with an outline line in the middle row
      if (eyesClosed && (idx == 7 || idx == 8)) {
        idx = (y == 13) ? 1 : 2;
      }
      canvas.fillRect(x * SCALE, top + y * SCALE, SCALE, SCALE, CAT_PALETTE[idx]);
    }
  }
  canvas.pushSprite(canvasX, 0);
}

void redraw() {
  uint32_t now = millis();
  int y = bobUp ? 3 : 0;
  if (now < hopUntil) y = -12;
  drawCat(y, now < blinkUntil);
}

enum Mode { MODE_PET, MODE_SETTINGS };
Mode mode = MODE_PET;

void enterPet() {
  mode = MODE_PET;
  M5.Display.fillScreen(bgColor);   // clear the settings screen around the cat canvas
  redraw();
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);

  loadSettings();                               // saved brightness + volume
  applySettings();
  M5.BtnA.setHoldThresh(1000);                  // "hold A" = 1 second

  M5.Display.setRotation(0);                    // portrait (tall): 135 x 240. Use 2 if upside down
  bgColor = M5.Display.color565(30, 35, 60);    // soft night blue
  M5.Display.fillScreen(bgColor);

  canvas.createSprite(SPR_W, M5.Display.height());
  canvasX = (M5.Display.width() - SPR_W) / 2;
  redraw();
  Serial.println("Booted: kitty!");
}

void petLoop(const InputEvents& in) {
  uint32_t now = millis();
  bool dirty = false;

  // Hold A (1 s): open Settings
  if (in.aHold) {
    M5.Speaker.tone(1500, 60);
    mode = MODE_SETTINGS;
    settingsEnter();
    Serial.println("Open settings");
    return;
  }

  // Idle bob every half second
  if (now - lastBob > 500) {
    lastBob = now;
    bobUp = !bobUp;
    dirty = true;
  }

  // A (front), short press: hop with a happy chirp
  if (in.aClick) {
    M5.Speaker.tone(2000, 80);
    hopUntil = now + 200;
    dirty = true;
    Serial.println("BtnA: hop");
  }

  // B (side): slow blink
  if (in.bPress) {
    M5.Speaker.tone(1000, 80);
    blinkUntil = now + 300;
    dirty = true;
    Serial.println("BtnB: blink");
  }

  // PWR (left side): little squeak
  if (in.pwrClick) {
    M5.Speaker.tone(3000, 60);
    Serial.println("BtnPWR: squeak");
  }

  // Redraw when a hop or blink ends
  static bool wasAnimating = false;
  bool animating = now < hopUntil || now < blinkUntil;
  if (wasAnimating && !animating) dirty = true;
  wasAnimating = animating;

  if (dirty) redraw();
}

void loop() {
  M5.update();
  InputEvents in = readInput();

  if (in.query) printState(mode == MODE_PET ? "pet" : "settings");

  if (mode == MODE_PET) {
    petLoop(in);
  } else {
    // Hold A or click PWR: save and go back to the kitten
    if (in.aHold || in.pwrClick) {
      M5.Speaker.tone(1500, 60);
      settingsExit();
      enterPet();
      Serial.println("Close settings");
    } else {
      settingsLoop(in);
    }
  }

  delay(10);
}
