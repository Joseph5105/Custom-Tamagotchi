#pragma once
#include <stdint.h>

struct InputEvents;

enum class ScreenId : uint8_t { Pet, Settings };

// A screen never switches by itself. update() returns where to go next, and
// main.cpp calls exit() on the old screen and enter() on the new one.
struct Screen {
  void     (*enter)();
  ScreenId (*update)(const InputEvents& in, uint32_t nowMs);
  void     (*exit)();
};

extern const Screen petScreen;       // src/screens/pet_screen.cpp
extern const Screen settingsScreen;  // src/screens/settings_screen.cpp

// For the test hook's [state] line, which main.cpp prints
const char* settingsSelName();       // "bright" or "volume"
const char* petBarName();            // "hidden", or the selected action-bar icon
