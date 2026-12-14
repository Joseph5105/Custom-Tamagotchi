#include <M5Unified.h>
#include <Preferences.h>
#include "settings.h"

static constexpr Settings DEFAULTS = {3, 2};  // 80% brightness, Med volume
Settings settings = DEFAULTS;

static Preferences prefs;

void loadSettings() {
  prefs.begin("tama", true);  // read-only
  settings.brightnessLevel = prefs.getUChar("bright", settings.brightnessLevel);
  settings.volumeLevel     = prefs.getUChar("volume", settings.volumeLevel);
  prefs.end();
  // Guard against bad saved values
  if (settings.brightnessLevel >= NUM_BRIGHTNESS) settings.brightnessLevel = DEFAULTS.brightnessLevel;
  if (settings.volumeLevel >= NUM_VOLUME) settings.volumeLevel = DEFAULTS.volumeLevel;
}

void saveSettings() {
  prefs.begin("tama", false);
  prefs.putUChar("bright", settings.brightnessLevel);
  prefs.putUChar("volume", settings.volumeLevel);
  prefs.end();
}

void applySettings() {
  M5.Display.setBrightness(BRIGHTNESS_PCT[settings.brightnessLevel] * 255 / 100);
  M5.Speaker.setVolume(VOLUME_VALUES[settings.volumeLevel]);
}
