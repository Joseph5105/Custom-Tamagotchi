#include <M5Unified.h>
#include <algorithm>
#include <optional>
#include "clock.h"
#include "display.h"
#include "input.h"
#include "pet.h"
#include "screen.h"
#include "sound.h"
#include "sprites.h"

constexpr int SCALE = 4;                  // the grown kitten: each sprite pixel = 4x4 screen pixels
constexpr int SPR_W = CAT_W * SCALE;      // 128
constexpr int SPR_H = CAT_H * SCALE;      // 160
constexpr int CAT_TOP = 36;               // the grown kitten's top edge at rest
constexpr int PET_BOTTOM = CAT_TOP + SPR_H;  // every form stands here, centered
constexpr int BOB_PX = 3;                 // idle bob moves it down this far
constexpr int HOP_PX = 12;                // a hop lifts it this far
constexpr uint16_t BG = lgfx::color565(30, 35, 60);         // soft night blue
constexpr uint16_t BG_ASLEEP = lgfx::color565(12, 14, 26);  // lights off while the pet sleeps

// 10x10 icons drawn x2: the action bar, need cues along the top, poops along the bottom
constexpr int ICON_SCALE = 2;
constexpr int ICON_PX = ICON_SIZE * ICON_SCALE;  // 20
constexpr int CUE_TOP = 4;
constexpr int POOP_TOP = 210;

// Action bar along the bottom: the selected icon's name over a row of icons
constexpr int BAR_H = 38;
constexpr uint32_t BAR_TIMEOUT_MS = 5000;
constexpr uint16_t BAR_BG = lgfx::color565(15, 18, 32);
constexpr uint16_t SEL_BG = lgfx::color565(70, 55, 30);
constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static_assert(CAT_TOP - HOP_PX >= CUE_TOP + ICON_PX && CAT_TOP + BOB_PX + SPR_H <= 240 - BAR_H,
              "the kitten stays below the need cues and above the bar");
static_assert(CAT_TOP + BOB_PX + SPR_H <= POOP_TOP && POOP_TOP + ICON_PX <= 240,
              "the poops sit between the kitten and the bottom edge");

// How each form is drawn: a sprite, its palette, and its size. The kitten grows by its scale.
struct Look {
  const uint8_t* pixels;   // w x h palette indices, row by row. 0 = transparent, 7 and 8 = eyes
  int w, h, scale;
  const uint16_t* palette;
};

constexpr Look LOOKS[] = {  // in Form order
  {&EGG_PIXELS[0][0], EGG_W, EGG_H, 4, EGG_PALETTE},      // Egg
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 2, CAT_PALETTE},      // Baby
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 3, CAT_PALETTE},      // Child
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 4, CAT_PALETTE},      // Teen
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 4, GOLDEN_PALETTE},   // Golden
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 4, TABBY_PALETTE},    // Tabby
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 4, SCRUFFY_PALETTE},  // Scruffy
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 4, ELDER_PALETTE},    // Elder
  {&CAT_PIXELS[0][0], CAT_W, CAT_H, 4, GHOST_PALETTE},    // Gone
};
static_assert(sizeof(LOOKS) / sizeof(LOOKS[0]) == static_cast<int>(Form::Gone) + 1, "one look per Form");

constexpr bool looksFit() {
  for (const Look& look : LOOKS) {
    if (look.w * look.scale > SPR_W || look.h * look.scale > SPR_H) return false;
  }
  return true;
}
static_assert(looksFit(), "every form fits in the grown kitten's place");

// What each pet action plays when the pet does it, from the bar or the web app
static const Note* const ACTION_JINGLES[] = {  // in Action order
  jingle::Eat, jingle::Eat, jingle::Play, jingle::Clean, jingle::Sleep, jingle::Sleep,
  jingle::Medicine};
static_assert(sizeof(ACTION_JINGLES) / sizeof(ACTION_JINGLES[0]) == static_cast<int>(Action::Medicine) + 1,
              "one jingle per Action");

// A bar item does a pet action, or opens the Stats screen when it has none.
struct BarItem {
  const uint8_t (*icon)[ICON_SIZE];
  std::optional<Action> action;
};

static const BarItem BAR[] = {
  {ICON_FEED,     Action::Feed},
  {ICON_PLAY,     Action::Play},
  {ICON_CLEAN,    Action::Clean},
  {ICON_SLEEP,    Action::Sleep},     // a toggle: Wake while the pet sleeps
  {ICON_MEDICINE, Action::Medicine},  // shown only while the pet is sick
  {ICON_STATS,    std::nullopt},
};
constexpr int NUM_BAR = sizeof(BAR) / sizeof(BAR[0]);

// Animation state
static bool bobUp = false;                // 2-frame idle bob
static uint32_t lastBob = 0;
static uint32_t bobGapMs = 0;             // the longest time between two bobs, for [state]
static uint32_t hopUntil = 0;             // cat is mid-hop until this time
static uint32_t blinkUntil = 0;           // eyes closed until this time
static uint32_t lastBlink = 0;
static uint32_t blinkGap = 3000;          // the next blink comes this long after the last
static bool wasAnimating = false;

// Action bar state
static bool barShown = false;
static int selected = 0;                  // index into BAR, kept while hidden so B reopens on the last icon
static uint32_t barInputAt = 0;           // last show or B press, for the timeout

// What A on item i does now. The Sleep item sends Wake while the pet sleeps.
static std::optional<Action> itemAction(int i) {
  if (BAR[i].action == Action::Sleep && pet.asleep) return Action::Wake;
  return BAR[i].action;
}

// The name on screen and in the serial lines
static const char* itemName(int i) {
  std::optional<Action> a = itemAction(i);
  return a ? actionName(*a) : "Stats";
}

static bool itemShown(int i) { return BAR[i].action != Action::Medicine || pet.sick; }

static int nextShown(int i) {
  do i = (i + 1) % NUM_BAR; while (!itemShown(i));
  return i;
}

// The pet in its form, standing on `bottom`
static void drawPet(int bottom, bool eyesClosed) {
  const Look& look = LOOKS[static_cast<uint8_t>(pet.form)];
  const int left = (canvas.width() - look.w * look.scale) / 2;
  const int top = bottom - look.h * look.scale;
  for (int y = 0; y < look.h; y++) {
    for (int x = 0; x < look.w; x++) {
      uint8_t idx = look.pixels[y * look.w + x];
      if (idx == 0) continue;             // transparent
      // Blink: draw the kitten's eyes (7) and shine (8) as fur, with an outline line in the middle row
      if (eyesClosed && (idx == 7 || idx == 8)) {
        idx = (y == 13) ? 1 : 2;
      }
      canvas.fillRect(left + x * look.scale, top + y * look.scale, look.scale, look.scale,
                      look.palette[idx]);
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
  int shown = 0;
  for (int i = 0; i < NUM_BAR; i++) shown += itemShown(i);
  const int cellW = canvas.width() / shown;     // 27 for five icons, 22 for six
  int x = (canvas.width() - cellW * shown) / 2;
  canvas.fillRect(0, top, canvas.width(), BAR_H, BAR_BG);
  canvas.setTextSize(1);
  canvas.setTextColor(ACCENT);
  canvas.drawCenterString(itemName(selected), canvas.width() / 2, top + 3);
  for (int i = 0; i < NUM_BAR; i++) {
    if (!itemShown(i)) continue;
    const int iconX = x + (cellW - ICON_PX) / 2;
    if (i == selected) {
      canvas.fillRoundRect(iconX - 2, top + 12, ICON_PX + 4, ICON_PX + 4, 3, SEL_BG);
      canvas.drawRoundRect(iconX - 2, top + 12, ICON_PX + 4, ICON_PX + 4, 3, ACCENT);
    }
    drawIcon(BAR[i].icon, iconX, top + 14);
    x += cellW;
  }
}

// The pet's condition: a cue for each need, Zz while it sleeps, and its poops
static void drawCondition() {
  int x = 4;
  auto cue = [&x](bool need, const uint8_t (*icon)[ICON_SIZE]) {
    if (!need) return;
    drawIcon(icon, x, CUE_TOP);
    x += ICON_PX + 4;
  };
  cue(pet.fullness < NEED_BELOW, ICON_FEED);
  cue(pet.happiness < NEED_BELOW, ICON_PLAY);
  cue(pet.hygiene < NEED_BELOW, ICON_CLEAN);
  cue(!pet.asleep && pet.energy < NEED_BELOW, ICON_SLEEP);
  cue(pet.sick, ICON_MEDICINE);
  if (pet.asleep) drawIcon(ICON_SLEEP, canvas.width() - 4 - ICON_PX, CUE_TOP);
  for (int i = 0; i < pet.poops; i++) drawIcon(ICON_POOP, 4 + i * (ICON_PX + 4), POOP_TOP);
}

static void redraw(uint32_t now) {
  int y = bobUp ? BOB_PX : 0;
  if (now < hopUntil) y = -HOP_PX;
  canvas.fillScreen(pet.asleep ? BG_ASLEEP : BG);
  const bool gone = pet.stage == Stage::Gone;
  if (gone) {
    canvas.setTextSize(1);
    canvas.setTextColor(ACCENT);
    canvas.drawCenterString("A: start over", canvas.width() / 2, CUE_TOP + 6);
  } else {
    drawCondition();
  }
  drawPet(PET_BOTTOM + y, gone || pet.asleep || now < blinkUntil);
  if (barShown) drawBar();
  canvas.pushSprite(0, 0);
}

static void hideBar(const char* why) {
  barShown = false;
  Serial.printf("Bar: hide (%s)\n", why);
}

bool petAct(Action a, uint32_t nowMs) {
  if (!petApply(pet, a)) {
    soundTone(300, 150);                  // low buzz: the pet won't do that now
    Serial.printf("Action: %s (refused)\n", actionName(a));
    return false;
  }
  soundPlay(ACTION_JINGLES[static_cast<uint8_t>(a)]);
  hopUntil = nowMs + 200;
  Serial.printf("Action: %s\n", actionName(a));
  return true;
}

const char* petBarName() {
  return barShown ? itemName(selected) : "hidden";
}

uint32_t petBobGapMs() {
  const uint32_t gap = bobGapMs;
  bobGapMs = 0;
  return gap;
}

static void petEnter() {
  lastBob = millis();  // the time on other screens is no gap in the bob
  redraw(lastBob);
}

static ScreenId petUpdate(const InputEvents& in, uint32_t now) {
  if (in.aHold) return ScreenId::Settings;  // hold A (1 s), with or without the bar

  bool dirty = false;

  // Idle bob every half second
  if (now - lastBob > 500) {
    bobGapMs = std::max(bobGapMs, now - lastBob);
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
      selected = nextShown(selected);
      barInputAt = now;
      soundTone(1200, 30);
      Serial.printf("Bar: %s\n", itemName(selected));
      dirty = true;
    } else if (in.aClick) {               // A: do the selected item
      std::optional<Action> action = itemAction(selected);
      if (!action) return ScreenId::Stats;  // exit() hides the bar
      petAct(*action, now);
      hideBar("action");
      dirty = true;
    } else if (in.pwrClick) {
      soundTone(800, 40);
      hideBar("pwr");
      dirty = true;
    } else if (now - barInputAt >= BAR_TIMEOUT_MS) {
      hideBar("timeout");
      dirty = true;
    }
  } else if (in.bPress) {                 // B: show the bar
    barShown = true;
    if (!itemShown(selected)) selected = nextShown(selected);  // Medicine left once cured
    barInputAt = now;
    soundTone(1200, 30);
    Serial.println("Bar: show");
    dirty = true;
  } else if (in.aClick && pet.stage == Stage::Gone) {  // A: start over with a new egg
    petStartOver(pet, clockNow());
    soundTone(2000, 80);
    Serial.println("BtnA: start over");
    dirty = true;
  } else if (in.aClick) {                 // A (front), short press: hop with a happy chirp
    soundTone(2000, 80);
    hopUntil = now + 200;
    dirty = true;
    Serial.println("BtnA: hop");
  } else if (in.pwrClick) {               // PWR (left side): little squeak
    soundTone(3000, 60);
    Serial.println("BtnPWR: squeak");
  }

  // Redraw when a hop or blink starts or ends. A web action's hop starts outside update().
  bool animating = now < hopUntil || now < blinkUntil;
  if (animating != wasAnimating) dirty = true;
  wasAnimating = animating;

  if (dirty) redraw(now);
  return ScreenId::Pet;
}

static void petExit() {
  if (barShown) hideBar("leave");
}

const Screen petScreen = {petEnter, petUpdate, petExit};
