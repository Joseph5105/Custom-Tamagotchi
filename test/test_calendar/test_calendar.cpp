// Native unit tests for calendar time <-> Unix seconds (the RTC, Set clock and NTP): pio test -e native
#include <stdlib.h>
#include <unity.h>
#include "calendar.h"

void setUp() {}
void tearDown() {}

struct Known { DateTime t; uint32_t epoch; };

// Epochs from Python's calendar.timegm
static constexpr Known KNOWN[] = {
  {{1970, 1, 1, 0, 0, 0}, 0},
  {{2000, 2, 29, 12, 34, 56}, 951827696},     // a leap day in a year divisible by 400
  {{2026, 12, 13, 21, 0, 0}, 1797195600},
  {{2099, 12, 31, 23, 59, 59}, 4102444799},   // the last second the RTC can hold
  {{2100, 3, 1, 0, 0, 0}, 4107542400},        // 2100 is not a leap year
  {{2106, 2, 7, 6, 28, 15}, 4294967295},      // the last second a uint32_t can hold
};

static void assertSame(const DateTime& want, const DateTime& got) {
  TEST_ASSERT_EQUAL(want.year, got.year);
  TEST_ASSERT_EQUAL(want.month, got.month);
  TEST_ASSERT_EQUAL(want.day, got.day);
  TEST_ASSERT_EQUAL(want.hour, got.hour);
  TEST_ASSERT_EQUAL(want.minute, got.minute);
  TEST_ASSERT_EQUAL(want.second, got.second);
}

static void test_known_dates_give_their_unix_seconds_and_back() {
  for (const Known& k : KNOWN) {
    TEST_ASSERT_EQUAL_UINT32(k.epoch, toEpoch(k.t));
    assertSame(k.t, fromEpoch(k.epoch));
  }
}

static void test_february_has_29_days_only_in_leap_years() {
  TEST_ASSERT_EQUAL(29, daysInMonth(2024, 2));
  TEST_ASSERT_EQUAL(28, daysInMonth(2026, 2));
  TEST_ASSERT_EQUAL(29, daysInMonth(2000, 2));
  TEST_ASSERT_EQUAL(28, daysInMonth(2100, 2));
  TEST_ASSERT_EQUAL(31, daysInMonth(2026, 12));
  TEST_ASSERT_EQUAL(30, daysInMonth(2026, 11));
}

// Walk every day from 1970 to 2105: each is the day after the one before, in calendar order.
static void test_every_day_follows_the_one_before() {
  DateTime prev = fromEpoch(0);
  for (uint32_t day = 1; day < 49710; day++) {
    const uint32_t epoch = day * 86400 + 12 * 3600 + 34 * 60 + 56;
    const DateTime t = fromEpoch(epoch);
    const bool nextDay = t.year == prev.year && t.month == prev.month && t.day == prev.day + 1;
    const bool nextMonth = t.year == prev.year && t.month == prev.month + 1 && t.day == 1 &&
                           prev.day == daysInMonth(prev.year, prev.month);
    const bool nextYear = t.year == prev.year + 1 && t.month == 1 && t.day == 1 &&
                          prev.month == 12 && prev.day == 31;
    TEST_ASSERT_TRUE_MESSAGE(nextDay || nextMonth || nextYear, "a day was skipped or repeated");
    TEST_ASSERT_EQUAL(12, t.hour);
    TEST_ASSERT_EQUAL(34, t.minute);
    TEST_ASSERT_EQUAL(56, t.second);
    TEST_ASSERT_EQUAL_UINT32(epoch, toEpoch(t));
    prev = t;
  }
}

// NTP gives true Unix seconds. With the setup's time zone in TZ, as configTzTime() leaves it,
// localEpoch() turns them into the local time the clock keeps.
struct Zoned { const char* tz; DateTime utc; DateTime local; };
static constexpr Zoned ZONED[] = {
  {"PST8PDT,M3.2.0,M11.1.0", {2026, 1, 15, 20, 0, 0}, {2026, 1, 15, 12, 0, 0}},   // winter: UTC-8
  {"PST8PDT,M3.2.0,M11.1.0", {2026, 7, 15, 19, 0, 0}, {2026, 7, 15, 12, 0, 0}},   // summer: UTC-7
  {"PST8PDT,M3.2.0,M11.1.0", {2026, 3, 8, 9, 59, 59}, {2026, 3, 8, 1, 59, 59}},   // the second before
  {"PST8PDT,M3.2.0,M11.1.0", {2026, 3, 8, 10, 0, 0}, {2026, 3, 8, 3, 0, 0}},      // 2 am skips to 3
  {"PST8PDT,M3.2.0,M11.1.0", {2026, 11, 1, 8, 59, 59}, {2026, 11, 1, 1, 59, 59}},
  {"PST8PDT,M3.2.0,M11.1.0", {2026, 11, 1, 9, 0, 0}, {2026, 11, 1, 1, 0, 0}},     // 1 am again
  {"JST-9", {2026, 12, 16, 15, 0, 0}, {2026, 12, 17, 0, 0, 0}},                   // the next day
  {"IST-5:30", {2026, 12, 16, 0, 0, 0}, {2026, 12, 16, 5, 30, 0}},
  {"AEST-10AEDT,M10.1.0,M4.1.0/3", {2026, 1, 15, 0, 0, 0}, {2026, 1, 15, 11, 0, 0}},  // its summer
  {"UTC0", {2026, 12, 16, 12, 34, 56}, {2026, 12, 16, 12, 34, 56}},
};

static void test_ntp_time_becomes_local_time_in_the_saved_zone() {
  for (const Zoned& z : ZONED) {
    setenv("TZ", z.tz, 1);
    tzset();
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(toEpoch(z.local), localEpoch(toEpoch(z.utc)), z.tz);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_known_dates_give_their_unix_seconds_and_back);
  RUN_TEST(test_february_has_29_days_only_in_leap_years);
  RUN_TEST(test_every_day_follows_the_one_before);
  RUN_TEST(test_ntp_time_becomes_local_time_in_the_saved_zone);
  return UNITY_END();
}
