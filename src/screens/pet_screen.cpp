#include <M5Unified.h>
#include <algorithm>
#include <optional>
#include "anim.h"
#include "display.h"
#include "input.h"
#include "messages.h"
#include "pet.h"
#include "screen.h"
#include "settings.h"
#include "sound.h"
#include "sprites.h"
#include "voice.h"

constexpr int SCALE = 4;                  // the grown kitten: each sprite pixel = 4x4 screen pixels
constexpr int SPR_W = CAT_W * SCALE;      // 128
constexpr int SPR_H = CAT_H * SCALE;      // 160
constexpr int CAT_TOP = PET_BOTTOM - SPR_H;  // 36, the grown kitten's top edge at rest
constexpr int BOB_PX = 3;                 // idle bob moves it down this far
constexpr int HOP_PX = 12;                // a hop lifts it this far
constexpr uint16_t BG = lgfx::color565(30, 35, 60);         // soft night blue
constexpr uint16_t BG_ASLEEP = lgfx::color565(12, 14, 26);  // lights off while the pet sleeps
constexpr uint16_t BG_DIM[] = {BG, lgfx::color565(24, 28, 49), lgfx::color565(18, 21, 37), BG_ASLEEP};
static_assert(sizeof(BG_DIM) / sizeof(BG_DIM[0]) == DIM_MAX + 1, "one background per dim step");

// 10x10 icons drawn x2: the action bar, need cues along the top, poops along the bottom
constexpr int ICON_SCALE = 2;
constexpr int ICON_PX = ICON_SIZE * ICON_SCALE;  // 20
constexpr int CUE_TOP = 4;
constexpr int POOP_TOP = 210;

// Action bar along the bottom: the selected icon's name over a row of icons, at most BAR_CELLS of
// them. With more items shown, the row slides so the selected one is always in it.
constexpr int BAR_H = 38;
constexpr int BAR_CELLS = 6;
static_assert(SCREEN_W / BAR_CELLS >= ICON_PX + 2, "six icons fit across, each in its own cell");
constexpr uint32_t BAR_TIMEOUT_MS = 5000;
constexpr uint16_t BAR_BG = lgfx::color565(15, 18, 32);
constexpr uint16_t SEL_BG = lgfx::color565(70, 55, 30);
constexpr uint16_t ACCENT = lgfx::color565(255, 140, 0);
static_assert(CAT_TOP - HOP_PX >= CUE_TOP + ICON_PX && CAT_TOP + BOB_PX + SPR_H <= 240 - BAR_H,
              "the kitten stays below the need cues and above the bar");
static_assert(CAT_TOP + BOB_PX + SPR_H <= POOP_TOP && POOP_TOP + ICON_PX <= 240,
              "the poops sit between the kitten and the bottom edge");
static_assert(PROP_FLOOR <= 240 - BAR_H && PROP_FLOOR <= POOP_TOP,
              "scene props stay clear of the action bar and the poops, so neither covers the other");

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
};
static_assert(sizeof(LOOKS) / sizeof(LOOKS[0]) == static_cast<int>(Form::Elder) + 1, "one look per Form");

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

// A bar item does a pet action, plays the kept voice message, or opens the Stats screen.
enum class Item : uint8_t { Act, Listen, Stats };
struct BarItem {
  const uint8_t (*icon)[ICON_SIZE];
  Item item;
  Action action;  // for Act only
};

static const BarItem BAR[] = {
  {ICON_FEED,     Item::Act, Action::Feed},
  {ICON_PLAY,     Item::Act, Action::Play},
  {ICON_CLEAN,    Item::Act, Action::Clean},
  {ICON_SLEEP,    Item::Act, Action::Sleep},     // a toggle: Wake while the pet sleeps
  {ICON_MEDICINE, Item::Act, Action::Medicine},  // shown only while the pet is sick
  {ICON_VOICE,    Item::Listen, {}},             // shown only while a voice message is kept
  {ICON_STATS,    Item::Stats, {}},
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
static const Scene* scene = nullptr;      // the last scene started, which plays for its ms from sceneStart
static uint32_t sceneStart = 0;
static bool onScreen = false;             // from enter() to exit(): an action can start its scene
static Face talkShown = Face::Normal;     // the face Talk last drew
static bool talking = false;              // Talk played since the last idle loop
static uint32_t keptShown = 0;            // the voice kept, and whether it waited, when last drawn
static bool waitingShown = false;

// Action bar state
static bool barShown = false;
static int selected = 0;                  // index into BAR, kept while hidden so B reopens on the last icon
static uint32_t barInputAt = 0;           // last show or B press, for the timeout

// The action A on item i does now, if it is an Act. The Sleep item sends Wake while the pet sleeps.
static std::optional<Action> itemAction(int i) {
  if (BAR[i].item != Item::Act) return std::nullopt;
  if (BAR[i].action == Action::Sleep && pet.asleep) return Action::Wake;
  return BAR[i].action;
}

// The name on screen and in the serial lines
static const char* itemName(int i) {
  switch (BAR[i].item) {
    case Item::Act:    return actionName(*itemAction(i));
    case Item::Listen: return "Listen";
    case Item::Stats:  return "Stats";
  }
  return "?";
}

// The name the bar shows, in the Settings' language. Serial and [state] keep itemName()'s English.
constexpr Str ACTION_LABELS[] = {Str::BarFeed,  Str::BarSnack, Str::BarPlay,    Str::BarClean,
                                 Str::BarSleep, Str::BarWake,  Str::BarMedicine};
static_assert(sizeof(ACTION_LABELS) / sizeof(ACTION_LABELS[0]) == static_cast<int>(Action::Medicine) + 1,
              "one label per Action");

static const char* itemLabel(int i) {
  switch (BAR[i].item) {
    case Item::Act:    return tr(ACTION_LABELS[static_cast<uint8_t>(*itemAction(i))]);
    case Item::Listen: return tr(Str::BarListen);
    case Item::Stats:  return tr(Str::BarStats);
  }
  return "?";
}

static bool itemShown(int i) {
  if (BAR[i].item == Item::Listen) return voicesKept() != 0;
  return BAR[i].item != Item::Act || BAR[i].action != Action::Medicine || pet.sick;
}

static int nextShown(int i) {
  do i = (i + 1) % NUM_BAR; while (!itemShown(i));
  return i;
}

// The pet in its form, dx right of center and standing on `bottom`, with its face drawn over the sprite,
// into the canvas or straight onto the panel
static void drawPet(int dx, int bottom, bool eyesClosed, Face face, lgfx::LovyanGFX& to = canvas) {
  const Look& look = LOOKS[static_cast<uint8_t>(pet.form)];
  const int left = (SCREEN_W - look.w * look.scale) / 2 + dx;
  const int top = bottom - look.h * look.scale;
  for (int y = 0; y < look.h; y++) {
    for (int x = 0; x < look.w; x++) {
      uint8_t idx = look.pixels[y * look.w + x];
      if (idx == 0) continue;             // transparent
      // Blink: draw the kitten's eyes (7) and shine (8) as fur, with an outline line in the middle row
      if (eyesClosed && (idx == 7 || idx == 8)) {
        idx = (y == 13) ? 1 : 2;
      }
      to.fillRect(left + x * look.scale, top + y * look.scale, look.scale, look.scale,
                      look.palette[idx]);
    }
  }
  const FaceSprite& f = FACES[static_cast<uint8_t>(face)];
  for (int i = 0; i < f.n; i++) {
    const FacePixel& p = f.pixels[i];
    to.fillRect(left + p.x * look.scale, top + p.y * look.scale, look.scale, look.scale,
                    look.palette[p.index]);
  }
}

void petDrawAsleep(lgfx::LovyanGFX& to, int bottom) { drawPet(0, bottom, true, Face::Shut, to); }

// w x h palette indices, row by row, drawn at `scale` from (left, top). 0 = transparent
static void drawPixels(const uint8_t* pixels, int w, int h, int scale, const uint16_t* palette, int left,
                       int top) {
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      const uint8_t idx = pixels[y * w + x];
      if (idx) canvas.fillRect(left + x * scale, top + y * scale, scale, scale, palette[idx]);
    }
  }
}

static void drawIcon(const uint8_t (*icon)[ICON_SIZE], int left, int top) {
  drawPixels(&icon[0][0], ICON_SIZE, ICON_SIZE, ICON_SCALE, ICON_PALETTE, left, top);
}

static void drawProp(const PropAt& p) {
  const PropSprite& s = PROP_SPRITES[static_cast<uint8_t>(p.prop)];
  drawPixels(s.pixels, s.w, s.h, PROP_SCALE, PROP_PALETTE, p.x - s.w * PROP_SCALE / 2,
             p.y - s.h * PROP_SCALE / 2);
}

static void drawBar() {
  const int top = canvas.height() - BAR_H;
  int shown[NUM_BAR], n = 0, at = 0;  // the items shown, and where the selected one is among them
  for (int i = 0; i < NUM_BAR; i++) {
    if (!itemShown(i)) continue;
    if (i == selected) at = n;
    shown[n++] = i;
  }
  const int cells = std::min(n, BAR_CELLS);
  const int first = std::max(0, at - (cells - 1));
  const int cellW = canvas.width() / cells;     // 27 for five icons, 22 for six
  int x = (canvas.width() - cellW * cells) / 2;
  canvas.fillRect(0, top, canvas.width(), BAR_H, BAR_BG);
  useFont(Text::Small);
  canvas.setTextColor(ACCENT);
  // The 12 px Chinese label takes the 2 px above it and the 2 px under the icons too
  const int taller = smallH() - 8;
  canvas.drawCenterString(itemLabel(selected), canvas.width() / 2, top + 3 - taller / 2);
  const int iconTop = top + 14 + taller / 2;
  static_assert(BAR_H >= 14 + ICON_PX + 2 + 2, "the selected box, 2 px around an icon, fits a Chinese label's bar");
  for (int k = first; k < first + cells; k++) {
    const int i = shown[k];
    const int iconX = x + (cellW - ICON_PX) / 2;
    if (i == selected) {
      canvas.fillRoundRect(iconX - 2, iconTop - 2, ICON_PX + 4, ICON_PX + 4, 3, SEL_BG);
      canvas.drawRoundRect(iconX - 2, iconTop - 2, ICON_PX + 4, ICON_PX + 4, 3, ACCENT);
    }
    drawIcon(BAR[i].icon, iconX, iconTop);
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
  // A voice message waits: the bubble bobs at the right of the poops' row, which never reaches it.
  static_assert(4 + MAX_POOPS * (ICON_PX + 4) <= SCREEN_W - 4 - ICON_PX, "the bubble clears the poops");
  if (voicesWaiting()) drawIcon(ICON_VOICE, canvas.width() - 4 - ICON_PX, POOP_TOP - (bobUp ? 0 : 2));
  keptShown = voicesKept();
  waitingShown = voicesWaiting();
}

#ifdef TAMA_TEST_HOOK
static const char* const PROP_NAMES[] = {  // in Prop order
  "fish", "bitten", "bones", "heart", "cookie", "ball", "sparkle", "bubble", "sponge", "moon", "zz", "sun",
  "pill", "plus", "cross"};
static_assert(sizeof(PROP_NAMES) / sizeof(PROP_NAMES[0]) == static_cast<int>(Prop::Cross) + 1,
              "one name per Prop");

// The shot header's fields for the scene frame about to be pushed: at=<ms> props=<name>:<x>,<y>/...
static void noteShot(uint32_t at, const Pose& pose) {
  static char fields[128];
  int n = snprintf(fields, sizeof(fields), " at=%lu props=%s", (unsigned long)at, pose.nProps ? "" : "-");
  for (int i = 0; i < pose.nProps; i++) {
    const PropAt& p = pose.props[i];
    n += snprintf(fields + n, sizeof(fields) - n, "%s%s:%d,%d", i ? "/" : "",
                  PROP_NAMES[static_cast<uint8_t>(p.prop)], p.x, p.y);
  }
  displayNoteScene(scene->name, fields);
}
#endif

const Scene* petScene(uint32_t nowMs) {
  if (voicePlaying()) return &TALK;
  return scene && nowMs - sceneStart < scene->ms ? scene : nullptr;
}

// An egg has no mouth: it rocks this far right on a loud block instead.
constexpr int EGG_ROCK_PX = 3;

static void redraw(uint32_t now) {
  const uint8_t restDim = pet.asleep ? DIM_MAX : 0;
  const Scene* playing = petScene(now);
  if (playing == &TALK) {
    const uint16_t level = voiceLevel();
    talkShown = talkFace(level);
    canvas.fillScreen(BG_DIM[restDim]);
    drawCondition();
    if (pet.form == Form::Egg) {
      drawPet(talkShown == Face::MouthOpen ? EGG_ROCK_PX : 0, PET_BOTTOM, false, Face::Normal);
    } else {
      drawPet(0, PET_BOTTOM, pet.asleep, talkShown);  // asleep, it talks in its sleep
    }
#ifdef TAMA_TEST_HOOK
    static char fields[32];
    snprintf(fields, sizeof(fields), " mouth=%s level=%u", talkShown == Face::MouthOpen ? "open" : "shut", level);
    displayNoteScene(TALK.name, fields);
#endif
  } else if (playing) {
    const Look& look = LOOKS[static_cast<uint8_t>(pet.form)];
    const uint32_t at = now - sceneStart;
    const Pose pose = sceneAt(*scene, at, kittenAnchors(look.scale));
    canvas.fillScreen(BG_DIM[pose.dim == DIM_REST ? restDim : pose.dim]);
    drawCondition();
    drawPet(pose.dx, PET_BOTTOM + pose.dy, pose.face == Face::Shut, pose.face);  // the face owns the eyes
    for (int i = 0; i < pose.nProps; i++) drawProp(pose.props[i]);
#ifdef TAMA_TEST_HOOK
    noteShot(at, pose);
#endif
  } else {
    canvas.fillScreen(BG_DIM[restDim]);
    drawCondition();
    int y = bobUp ? BOB_PX : 0;
    if (now < hopUntil) y = -HOP_PX;
    drawPet(0, PET_BOTTOM + y, pet.asleep || now < blinkUntil, Face::Normal);
  }
  if (barShown) drawBar();
  displayPush();
}

static void hideBar(const char* why) {
  barShown = false;
  Serial.printf("Bar: hide (%s)\n", why);
}

static void startScene(const Scene& s, uint32_t nowMs) {
  if (!onScreen) return;
  scene = &s;
  sceneStart = nowMs;
}

void petAct(Action a, uint32_t nowMs) {
  if (!petApply(pet, a)) {
    soundTone(300, 150);                  // low buzz: the pet won't do that now
    if (pet.form != Form::Egg) startScene(REFUSED, nowMs);  // an egg has no head to shake
    Serial.printf("Action: %s (refused)\n", actionName(a));
    return;
  }
  soundPlay(ACTION_JINGLES[static_cast<uint8_t>(a)]);
  startScene(actionScene(a), nowMs);
  Serial.printf("Action: %s\n", actionName(a));
}

void petListen(uint32_t) {
  if (!voicesListen()) soundTone(300, 150);  // low buzz: none to play, or it reads wrong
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
  onScreen = true;
  lastBob = millis();  // the time on other screens is no gap in the bob
  redraw(lastBob);
}

static ScreenId petUpdate(const InputEvents& in, uint32_t now) {
  if (in.aHold) return ScreenId::Settings;  // hold A (1 s), with or without the bar. exit() ends a scene

  // A scene redraws every loop and drops short presses. The bob and the blink wait for it. Talk
  // redraws only when the face changes, so the loop stays quick for the voice it plays.
  if (const Scene* playing = petScene(now)) {
    talking = talking || playing == &TALK;
    bool dirty = playing != &TALK || talkFace(voiceLevel()) != talkShown;
    if (barShown && now - barInputAt >= BAR_TIMEOUT_MS) {
      hideBar("timeout");
      dirty = true;
    }
    if (dirty) redraw(now);
    return ScreenId::Pet;
  }

  bool dirty = false;
  if (scene || talking) {
    scene = nullptr;
    talking = false;
    lastBob = now;  // the bob's pause for the scene is no gap in it
    dirty = true;
  }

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
      if (BAR[selected].item == Item::Stats) return ScreenId::Stats;  // exit() hides the bar
      if (BAR[selected].item == Item::Listen) petListen(now);
      else petAct(*itemAction(selected), now);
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
  } else if (in.aClick && voicesWaiting()) {  // A while a voice message waits: listen to it
    petListen(now);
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

  // A voice message came, went, or was heard: the bubble and the bar's Listen follow it
  if (voicesKept() != keptShown || voicesWaiting() != waitingShown) {
    if (barShown && !itemShown(selected)) selected = nextShown(selected);  // Listen left with the voice
    dirty = true;
  }

  // Redraw when a hop or blink starts or ends
  bool animating = now < hopUntil || now < blinkUntil;
  if (animating != wasAnimating) dirty = true;
  wasAnimating = animating;

  if (dirty) redraw(now);
  return ScreenId::Pet;
}

static void petExit() {
  if (barShown) hideBar("leave");
  onScreen = false;
  scene = nullptr;
}

const Screen petScreen = {petEnter, petUpdate, petExit};
