#include <M5Unified.h>
#include "settings.h"

Settings settings = DEFAULT_SETTINGS;

void applySettings() {
  M5.Display.setBrightness(BRIGHTNESS_PCT[settings.brightnessLevel] * 255 / 100);
  M5.Speaker.setVolume(VOLUME_VALUES[settings.volumeLevel]);
}
