#include <M5Unified.h>
#include "display.h"
#include "input.h"
#include "pet.h"
#include "screen.h"
#include "sprites.h"

constexpr int SCALE = 4;                  // each sprite pixel = 4x4 screen pixels
constexpr int SPR_W = CAT_W * SCALE;      // 128
constexpr int SPR_H = CAT_H * SCALE;      // 160
constexpr int CAT_TOP = 36;               // kitten's top edge at rest
constexpr int BOB_PX = 3;                 // idle bob moves it down this far
constexpr int HOP_PX = 12;                // a hop lifts it this far
constexpr uint16_t BG = lgfx::color565(30, 35, 60);  // soft night blue

// Action bar along the bottom: the selected icon's name over a row of icons
constexpr int BAR_H = 38;
constexpr int ICON_SCALE = 2;             // 10x10 icons drawn 20x20
constexpr uint32_t BAR_TIMEOUT_MS = 5000;
constexpr uint16_t BAR_BG = lgfx::color565(15, 18, 32);
constexpr uint16_t SEL_BG = lgfx::color565(70, 55, 30);
constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static_assert(CAT_TOP - HOP_PX >= 0 && CAT_TOP + BOB_PX + SPR_H <= 240 - BAR_H,
              "the kitten stays on the 240 px screen and above the bar");

struct BarItem {
  const char* name;                       // on screen and in the serial lines
  const uint8_t (*icon)[ICON_SIZE];
  uint16_t toneHz;                        // plays when A does the action
};

static const BarItem BAR[] = {            // in Action order
  {"Feed",  ICON_FEED,  2600},
  {"Play",  ICON_PLAY,  3200},
  {"Clean", ICON_CLEAN, 2300},
  {"Sleep", ICON_SLEEP,  800},
  {"Stats", ICON_STATS, 1800},
};
constexpr int NUM_BAR = sizeof(BAR) / sizeof(BAR[0]);
static_assert(NUM_BAR == static_cast<int>(Action::Stats) + 1, "one bar item per Action");

// Animation state
static bool bobUp = false;                // 2-frame idle bob
static uint32_t lastBob = 0;
static uint32_t hopUntil = 0;             // cat is mid-hop until this time
static uint32_t blinkUntil = 0;           // eyes closed until this time
static uint32_t lastBlink = 0;
static uint32_t blinkGap = 3000;          // the next blink comes this long after the last
static bool wasAnimating = false;

// Action bar state
static bool barShown = false;
static Action selected = Action::Feed;    // kept while hidden, so B reopens the bar on the last icon
static uint32_t barInputAt = 0;           // last show or B press, for the timeout

static const BarItem& item(Action a) { return BAR[static_cast<int>(a)]; }

static void drawCat(int top, bool eyesClosed) {
  int left = (canvas.width() - SPR_W) / 2;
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
}

static void drawIcon(const uint8_t (*icon)[ICON_SIZE], int left, int top) {
  for (int y = 0; y < ICON_SIZE; y++) {
    for (int x = 0; x < ICON_SIZE; x++) {
      uint8_t idx = icon[y][x];
      if (idx == 0) continue;
      canvas.fillRect(left + x * ICON_SCALE, top + y * ICON_SCALE, ICON_SCALE, ICON_SCALE, ICON_PALETTE[idx]);
    }
  }
}

static void drawBar() {
  const int top = canvas.height() - BAR_H;
  const int cellW = canvas.width() / NUM_BAR;   // 27
  const int iconPx = ICON_SIZE * ICON_SCALE;    // 20
  canvas.fillRect(0, top, canvas.width(), BAR_H, BAR_BG);
  canvas.setTextSize(1);
  canvas.setTextColor(ACCENT);
  canvas.drawCenterString(item(selected).name, canvas.width() / 2, top + 3);
  for (int i = 0; i < NUM_BAR; i++) {
    int x = i * cellW;
    if (i == static_cast<int>(selected)) {
      canvas.fillRoundRect(x + 1, top + 12, cellW - 2, iconPx + 4, 3, SEL_BG);
      canvas.drawRoundRect(x + 1, top + 12, cellW - 2, iconPx + 4, 3, ACCENT);
    }
    drawIcon(BAR[i].icon, x + (cellW - iconPx) / 2, top + 14);
  }
}

static void redraw(uint32_t now) {
  int y = bobUp ? BOB_PX : 0;
  if (now < hopUntil) y = -HOP_PX;
  canvas.fillScreen(BG);
  drawCat(CAT_TOP + y, now < blinkUntil);
  if (barShown) drawBar();
  canvas.pushSprite(0, 0);
}

static void hideBar(const char* why) {
  barShown = false;
  Serial.printf("Bar: hide (%s)\n", why);
}

const char* petBarName() {
  return barShown ? item(selected).name : "hidden";
}

static void petEnter() {
  redraw(millis());
}

static ScreenId petUpdate(const InputEvents& in, uint32_t now) {
  if (in.aHold) return ScreenId::Settings;  // hold A (1 s), with or without the bar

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

  if (barShown) {
    if (in.bPress) {                      // B: next icon, wrapping after Stats
      selected = static_cast<Action>((static_cast<int>(selected) + 1) % NUM_BAR);
      barInputAt = now;
      M5.Speaker.tone(1200, 30);
      Serial.printf("Bar: %s\n", item(selected).name);
      dirty = true;
    } else if (in.aClick) {               // A: do the action. Feedback only until M4 adds the stats
      M5.Speaker.tone(item(selected).toneHz, 100);
      hopUntil = now + 200;
      Serial.printf("Action: %s\n", item(selected).name);
      hideBar("action");
      dirty = true;
    } else if (in.pwrClick) {
      M5.Speaker.tone(800, 40);
      hideBar("pwr");
      dirty = true;
    } else if (now - barInputAt >= BAR_TIMEOUT_MS) {
      hideBar("timeout");
      dirty = true;
    }
  } else if (in.bPress) {                 // B: show the bar
    barShown = true;
    barInputAt = now;
    M5.Speaker.tone(1200, 30);
    Serial.println("Bar: show");
    dirty = true;
  } else if (in.aClick) {                 // A (front), short press: hop with a happy chirp
    M5.Speaker.tone(2000, 80);
    hopUntil = now + 200;
    dirty = true;
    Serial.println("BtnA: hop");
  } else if (in.pwrClick) {               // PWR (left side): little squeak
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

static void petExit() {
  if (barShown) hideBar("leave");
}

const Screen petScreen = {petEnter, petUpdate, petExit};
