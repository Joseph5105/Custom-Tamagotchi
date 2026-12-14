#pragma once
#include <stdint.h>
#include "pet.h"

struct InputEvents;

enum class ScreenId : uint8_t { Pet, Stats, Settings };

// A screen never switches by itself. update() returns where to go next, and
// main.cpp calls exit() on the old screen and enter() on the new one.
struct Screen {
  void     (*enter)();
  ScreenId (*update)(const InputEvents& in, uint32_t nowMs);
  void     (*exit)();
};

extern const Screen petScreen;       // src/screens/pet_screen.cpp
extern const Screen statsScreen;     // src/screens/stats_screen.cpp
extern const Screen settingsScreen;  // src/screens/settings_screen.cpp

// The one pet. main.cpp owns it and moves its time forward. Screens draw it and
// change it only through petApply() and petStartOver().
extern PetState pet;

// Set clock (main.cpp). The pet's last tick moves with the clock, so setting it passes no time.
void setClock(uint32_t epoch);

// For the test hook's [state] line, which main.cpp prints
const char* settingsSelName();       // "bright", "volume" or "time"
const char* petBarName();            // "hidden", or the selected action-bar icon
uint32_t    petBobGapMs();           // the longest time between two bobs since the last call
