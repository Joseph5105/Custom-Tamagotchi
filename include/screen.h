#pragma once
#include <stdint.h>
#include "clock.h"
#include "display.h"
#include "pet.h"

struct InputEvents;
struct Scene;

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

// A pet action from the bar or the web app (pet_screen.cpp): the pet does it with its jingle and its
// scene, or buzzes and plays the Refused scene when petApply() refuses it (an Egg only buzzes).
// A scene plays only on the pet screen. Prints "Action: <name>" or "Action: <name> (refused)".
void petAct(Action a, uint32_t nowMs);

// Listen (milestone 15b, ARCHITECTURE.md section 17): plays the kept voice message and marks it heard,
// as A does while its bubble waits and A on the bar's Listen does. Buzzes when there is none.
// While it plays, the pet talks (anim.h, TALK) on the pet screen.
void petListen(uint32_t nowMs);

// The scene playing now, or nullptr: TALK while a voice clip plays. main leaves web actions queued
// while one plays, so no jingle's rest cuts the voice.
const Scene* petScene(uint32_t nowMs);

// The setup question (ARCHITECTURE.md section 15), drawn over whatever screen is up. main calls it
// each loop while a setup waits and the screen under it doesn't run. A saves the setup, B throws it
// away (the test hook's y and n too). src/screens/setup_prompt.cpp
void setupPromptUpdate(const InputEvents& in);

// The Updating screen (ARCHITECTURE.md section 16): the pet asleep, `title` in the Settings'
// language, and a bar at `percent`,
// or no bar for -1. update_ota.cpp draws it while it downloads, at boot before the canvas exists,
// so it draws straight onto the panel. src/screens/update_screen.cpp
void updateScreenDraw(Str title, int percent);
// The pet asleep, its eyes shut, standing on `bottom`, drawn onto `to` (pet_screen.cpp)
void petDrawAsleep(lgfx::LovyanGFX& to, int bottom);

// A new pet: an egg, held in its box until the first press or phone action (ARCHITECTURE.md
// section 10). Settings' New egg and the test hook's n. main saves it in the same loop, as any change.
void petNewEgg();

// The pet's last tick moves with the clock, so setting it passes no time.
void setClock(uint32_t epoch, ClockSetBy by);

// For the test hook's [state] line, which main.cpp prints
const char* settingsSelName();       // the Settings entry under the cursor (settings_menu.h), or "none"
const char* settingsPageName();      // the Settings page: "menu", or the page an entry opened
const char* petBarName();            // "hidden", or the selected action-bar icon
uint32_t    petBobGapMs();           // the longest time between two bobs since the last call
