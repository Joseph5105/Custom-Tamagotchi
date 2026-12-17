#pragma once
#include <M5Unified.h>

// The one full-screen off-screen buffer (135 x 240, ~63 KB). Every screen
// draws into it, then shows it with displayPush(), so nothing flickers.
extern M5Canvas canvas;

void displayBegin();  // set portrait rotation and allocate the canvas. Call once in setup()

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
