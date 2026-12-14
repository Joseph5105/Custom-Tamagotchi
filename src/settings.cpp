#include <M5Unified.h>
#include "power.h"
#include "settings.h"

Settings settings = DEFAULT_SETTINGS;

void applySettings() {
  powerApplyBrightness();  // power owns the backlight: it dims and turns it off when idle
  M5.Speaker.setVolume(VOLUME_VALUES[settings.volumeLevel]);
}
