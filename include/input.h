#pragma once

// One loop's worth of button events. Screens read these instead of M5.Btn*,
// so a test build can inject presses over serial (see TAMA_TEST_HOOK).
struct InputEvents {
  bool aClick;    // A, short press
  bool aHold;     // A, held 1 s
  bool bPress;    // B
  bool pwrClick;  // PWR, short press
  bool query;     // test hook only: print a [state] line
  bool timeWarp;  // test hook only: an hour passes for the pet
  bool newPet;    // test hook only: start a new pet, as a first boot does
};

InputEvents readInput();  // call once per loop, after M5.update()
