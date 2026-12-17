#include "net.h"
#include "power.h"
#include "settings.h"
#include "sound.h"

Settings settings = DEFAULT_SETTINGS;

void applySettings() {
  powerApplyBrightness();  // power owns the backlight: it dims and turns it off when idle
  soundVolume(VOLUME_VALUES[settings.volumeLevel]);
  netSet(settings.wifi);
}
