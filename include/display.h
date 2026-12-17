#pragma once
#include <M5Unified.h>

// The one full-screen off-screen buffer (135 x 240, ~63 KB). Every screen
// draws into it, then shows it with displayPush(), so nothing flickers.
extern M5Canvas canvas;

void displayBegin();  // set portrait rotation and allocate the canvas. Call once in setup()

#ifdef TAMA_TEST_HOOK
void displayPush();         // canvas.pushSprite(0, 0), and note the time for displayFps() and the shot
unsigned displayFps();      // pushes in the last second, for [state]'s fps=
void displayShot();         // print the canvas for tools/shot.py (the hook's s)
#else
// Always inlined, so the normal build's code is what it was before the test hook counted pushes
[[gnu::always_inline]] inline void displayPush() { canvas.pushSprite(0, 0); }
#endif
