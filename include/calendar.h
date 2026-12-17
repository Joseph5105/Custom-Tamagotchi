#pragma once
#include <stdint.h>
#include <time.h>

// Calendar time <-> Unix seconds, for the RTC, Set clock and NTP. Plain C++, tested on the Mac.
// The Stick keeps local time and counts it as if it were UTC.
struct DateTime {
  uint16_t year;   // 1970..2105
  uint8_t  month;  // 1..12
  uint8_t  day;    // 1..daysInMonth()
  uint8_t  hour, minute, second;
};

constexpr bool isLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

constexpr uint8_t daysInMonth(int year, int month) {
  constexpr uint8_t DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return DAYS[month - 1] + (month == 2 && isLeapYear(year));
}

// The day count follows Howard Hinnant's days_from_civil and civil_from_days: years start in
// March, so the leap day is the last day of a year.
constexpr uint32_t toEpoch(const DateTime& t) {
  const int y = t.year - (t.month <= 2);
  const int era = y / 400, yearOfEra = y - era * 400;
  const int dayOfYear = (153 * ((t.month + 9) % 12) + 2) / 5 + t.day - 1;
  const int dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  const uint32_t days = era * 146097 + dayOfEra - 719468;
  return days * 86400 + t.hour * 3600 + t.minute * 60 + t.second;
}

constexpr DateTime fromEpoch(uint32_t epoch) {
  const uint32_t secs = epoch % 86400;
  const int z = epoch / 86400 + 719468;
  const int era = z / 146097, dayOfEra = z - era * 146097;
  const int yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
  const int dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
  const int mp = (5 * dayOfYear + 2) / 153;
  const int month = mp < 10 ? mp + 3 : mp - 9;
  return {uint16_t(era * 400 + yearOfEra + (month <= 2)), uint8_t(month),
          uint8_t(dayOfYear - (153 * mp + 2) / 5 + 1),
          uint8_t(secs / 3600), uint8_t(secs / 60 % 60), uint8_t(secs % 60)};
}

// The local time at `utc` (true Unix seconds, as NTP gives) in the zone of the TZ environment
// variable, which configTzTime() sets, counted the way the clock keeps time.
inline uint32_t localEpoch(time_t utc) {
  tm t{};
  localtime_r(&utc, &t);
  return toEpoch({uint16_t(t.tm_year + 1900), uint8_t(t.tm_mon + 1), uint8_t(t.tm_mday),
                  uint8_t(t.tm_hour), uint8_t(t.tm_min), uint8_t(t.tm_sec)});
}
