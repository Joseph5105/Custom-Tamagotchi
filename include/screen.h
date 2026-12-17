#pragma once
#include <stdint.h>
#include "clock.h"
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
// change it only through petApply().
extern PetState pet;

// A pet action from the bar or the web app (pet_screen.cpp): the pet does it with its jingle and a
// hop, or buzzes when petApply() refuses it. Prints "Action: <name>" or "Action: <name> (refused)".
void petAct(Action a, uint32_t nowMs);

// Sets the clock (main.cpp), for Set clock and NTP. The pet's last tick moves with it, so setting
// it passes no time.
void setClock(uint32_t epoch, ClockSource source);

// For the test hook's [state] line, which main.cpp prints
const char* settingsSelName();       // "bright", "volume", "time" or "wifi"
const char* petBarName();            // "hidden", or the selected action-bar icon
uint32_t    petBobGapMs();           // the longest time between two bobs since the last call
