#pragma once
#include <stdint.h>
#include "idle.h"

struct InputEvents;

// The idle timers, the backlight, and deep sleep (ARCHITECTURE.md section 11). power decides
// when to sleep. main saves the pet first, then calls powerSleep(), so power never touches it.

enum class Wake : uint8_t { Reset, Button, Timer };
constexpr const char* WAKE_NAMES[] = {"reset", "button", "timer"};

// Before M5.begin(): why the Stick is booting. On a timer wake the screen stays dark through
// M5.begin(), until powerBegin() knows whether the pet needs care.
Wake powerBoot();
// After setup's catch-up. Not `screenOn`: dark, and idle as if for the whole sleep time.
void powerBegin(Wake wake, bool screenOn);
// Each loop, before the screens. A button event that only woke the screen is cleared from `in`.
// `stayAwake`: never deep sleep, as on USB (a phone is joined to the Wi-Fi). The screen still dims
// and turns off.
PowerState powerUpdate(InputEvents& in, uint32_t nowMs, bool stayAwake);
// Turns the screen off and deep sleeps until button A or the hourly timer. The wake runs setup().
void powerSleep();

// The screen stays lit and the Stick awake, as if a button were pressed now. The setup question
// calls it each loop while it shows, so a screen that was off lights up for it.
void powerKeepAwake(uint32_t nowMs);
void powerApplyBrightness();  // the backlight follows the brightness setting while the screen is on
PowerState powerState();
bool powerOnUsb();            // USB power, so the Stick stays awake. Test hook u clears it

// Test hook. Both last through deep sleep and end at the next reset.
void powerFast();       // f: from now, dim, off and sleep after 3, 6 and 10 s, and a 60 s timer wake
void powerUnplugged();  // u: act as if on battery, so the Stick sleeps on USB too
