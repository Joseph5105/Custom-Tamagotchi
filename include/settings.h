#pragma once
#include <stdint.h>

// The levels each setting steps through.
static constexpr uint8_t BRIGHTNESS_PCT[] = {20, 40, 60, 80, 100};
static constexpr uint8_t VOLUME_VALUES[]  = {0, 64, 128, 255};
static constexpr const char* VOLUME_NAMES[] = {"Off", "Low", "Med", "High"};
static constexpr int NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PCT) / sizeof(BRIGHTNESS_PCT[0]);
static constexpr int NUM_VOLUME     = sizeof(VOLUME_VALUES) / sizeof(VOLUME_VALUES[0]);

// User-adjustable settings. storage.h loads and saves them.
struct Settings {
  uint8_t brightnessLevel;  // index into BRIGHTNESS_PCT
  uint8_t volumeLevel;      // index into VOLUME_VALUES and VOLUME_NAMES
  bool wifi;                // the companion web app's access point (net)
};

static constexpr Settings DEFAULT_SETTINGS = {3, 2, false};  // 80% brightness, Med volume, Wi-Fi off

extern Settings settings;

void applySettings();    // push brightness, volume and Wi-Fi to the hardware
