#include "display.h"

M5Canvas canvas(&M5.Display);

void displayBegin() {
  M5.Display.setRotation(0);  // portrait (tall): 135 x 240. Use 2 if upside down
  canvas.createSprite(M5.Display.width(), M5.Display.height());
}
