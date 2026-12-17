#pragma once
#include <stdint.h>

// "What time is it", in Unix seconds of local time (ARCHITECTURE.md section 10).
// When the RTC holds a valid time, the clock starts from it. Otherwise it starts from a
// fallback epoch, so play works but time while the Stick is off is lost. Either way it then
// counts millis(), so it never steps backwards while the Stick runs.
enum class ClockSource : uint8_t { Millis, Rtc, Ntp };  // where the time came from
static constexpr const char* CLOCK_NAMES[] = {"millis", "rtc", "ntp"};  // [state] clock=

void        clockBegin(uint32_t fallbackEpoch);  // once, after M5.begin()
uint32_t    clockNow();
ClockSource clockSource();
// Sets the time and writes it to the RTC when it can. `source` is Ntp for a time from the
// internet, or Rtc for Set clock, which counts as Millis if the RTC can't keep it.
void        clockSet(uint32_t epoch, ClockSource source);
