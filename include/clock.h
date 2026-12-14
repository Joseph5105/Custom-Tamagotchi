#pragma once
#include <stdint.h>

// "What time is it", in Unix seconds of local time (ARCHITECTURE.md section 10).
// When the RTC holds a valid time, the clock starts from it. Otherwise it starts from a
// fallback epoch, so play works but time while the Stick is off is lost. Either way it then
// counts millis(), so it never steps backwards while the Stick runs.
void     clockBegin(uint32_t fallbackEpoch);  // once, after M5.begin()
uint32_t clockNow();
bool     clockFromRtc();                      // true when the time came from the RTC
void     clockSet(uint32_t epoch);            // Set clock: writes the RTC too, when it can
