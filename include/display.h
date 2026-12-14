#pragma once
#include <M5Unified.h>

// The one full-screen off-screen buffer (135 x 240, ~63 KB). Every screen
// draws into it, then shows it with canvas.pushSprite(0, 0), so nothing flickers.
extern M5Canvas canvas;

void displayBegin();  // set portrait rotation and allocate the canvas. Call once in setup()
