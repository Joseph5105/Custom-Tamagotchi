#include <M5Unified.h>
#include "calendar.h"
#include "clock.h"

static uint32_t baseEpoch = 0;  // the time at millis() == baseMs
static uint32_t baseMs = 0;
static ClockSource source = ClockSource::Millis;

// The RTC's time, if it has a valid one. A BM8563 that lost power, or was never set, raises
// its voltage-low flag. This Stick's came that way, with month 0, which getDateTime() rejects.
static bool readRtc(uint32_t& epoch) {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.isEnabled() || !M5.Rtc.getDateTime(&dt) || M5.Rtc.getVoltLow()) return false;
  epoch = toEpoch({uint16_t(dt.date.year), uint8_t(dt.date.month), uint8_t(dt.date.date),
                   uint8_t(dt.time.hours), uint8_t(dt.time.minutes), uint8_t(dt.time.seconds)});
  return true;
}

static void startFrom(uint32_t epoch) {
  baseEpoch = epoch;
  baseMs = millis();
}

void clockBegin(uint32_t fallbackEpoch) {
  uint32_t rtc = 0;
  const bool fromRtc = readRtc(rtc);
  source = fromRtc ? ClockSource::Rtc : ClockSource::Millis;
  startFrom(fromRtc ? rtc : fallbackEpoch);
}

uint32_t clockNow() {
  uint32_t secs = (millis() - baseMs) / 1000;
  baseEpoch += secs;  // fold whole seconds into the base, so millis() wrapping never matters
  baseMs += secs * 1000;
  return baseEpoch;
}

ClockSource clockSource() { return source; }

void clockSet(uint32_t epoch, ClockSource from) {
  DateTime t = fromEpoch(epoch);
  m5::rtc_date_t date(t.year, t.month, t.day);  // the weekday is worked out from the date
  m5::rtc_time_t time(t.hour, t.minute, t.second);
  const bool kept = M5.Rtc.isEnabled() && M5.Rtc.setDateTime(&date, &time);
  source = from == ClockSource::Ntp ? ClockSource::Ntp : kept ? ClockSource::Rtc : ClockSource::Millis;
  startFrom(epoch);
}
