#pragma once
#include <stdint.h>

struct InputEvents;

// User-adjustable settings, saved to flash (Preferences, namespace "tama").
struct Settings {
  uint8_t brightnessLevel;  // index into BRIGHTNESS_PCT (settings.cpp)
  uint8_t volumeLevel;      // index into VOLUME_VALUES (settings.cpp)
};

extern Settings settings;

void loadSettings();     // read from flash (defaults if nothing saved yet)
void saveSettings();     // write to flash
void applySettings();    // push brightness/volume to the hardware

void settingsEnter();                      // called when the Settings screen opens
void settingsExit();                       // called when it closes (saves)
void settingsLoop(const InputEvents& in);  // handle buttons + redraw while open
void printState(const char* mode);         // one [state] line on serial (test hook)
