#pragma once
#include <M5Unified.h>
#include "i18n.h"

// The one full-screen off-screen buffer (135 x 240, ~63 KB). Every screen
// draws into it, then shows it with displayPush(), so nothing flickers.
extern M5Canvas canvas;

void displayBegin();  // set portrait rotation and allocate the canvas. Call once in setup()

// Text comes in two sizes. Small is Font0 at size 1 in English, 8 px tall, and efont's 12 px Chinese
// (src/font_zh.cpp) in Traditional Chinese. Large is Font0 at size 2 and the 16 px Chinese, both
// 16 px tall. Every screen picks one before it draws text. `lang` is the Settings' unless given.
enum class Text : uint8_t { Small, Large };
void useFont(Text size, lgfx::LovyanGFX& to = canvas);
void useFont(Text size, Lang lang, lgfx::LovyanGFX& to = canvas);
// A Small line's height, 8 px in English or 12 in Chinese: rows step by it, plus a gap.
int smallH(Lang lang);
int smallH();  // in the Settings' language

#ifdef TAMA_TEST_HOOK
void displayPush();         // canvas.pushSprite(0, 0), and note the time for displayFps() and the shot
unsigned displayFps();      // pushes in the last second
void displayShot();         // print the canvas for tools/shot.py
// The next push shows a frame of this scene. The shot's header names it and adds `fields`, which
// must stay as they are until the next push. A push with no scene noted shows scene=none.
void displayNoteScene(const char* scene, const char* fields);
#else
// GCC outlines it without always_inline, which changes the normal build's size
[[gnu::always_inline]] inline void displayPush() { canvas.pushSprite(0, 0); }
#endif
