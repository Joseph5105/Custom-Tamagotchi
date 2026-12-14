// Native unit tests for the idle rules (ARCHITECTURE.md section 11): pio test -e native
#include <unity.h>
#include "idle.h"

void setUp() {}
void tearDown() {}

constexpr uint32_t T0 = 5000;  // millis() when the Stick woke
constexpr uint32_t SEC = 1000;

static Idle awake() { return idleBegin(IDLE_TIMES, T0, false, false); }

// No press, then the state at `ms` after the start
static PowerState after(Idle& s, uint32_t ms, bool sleepAllowed = true) {
  idleStep(s, T0 + ms, false, false, sleepAllowed);
  return s.state;
}

// A button event with nothing held, as a click arrives (and as the test hook sends one).
// Returns true when the press was dropped because it only woke the screen.
static bool click(Idle& s, uint32_t ms) { return idleStep(s, T0 + ms, true, false, true); }

static void assertState(PowerState want, PowerState got) {
  TEST_ASSERT_EQUAL_STRING(POWER_NAMES[static_cast<int>(want)], POWER_NAMES[static_cast<int>(got)]);
}

static void test_the_screen_dims_at_30_s_turns_off_at_60_s_and_the_stick_sleeps_at_5_min() {
  Idle s = awake();
  assertState(PowerState::Awake, after(s, 30 * SEC - 1));
  assertState(PowerState::Dim, after(s, 30 * SEC));
  assertState(PowerState::Dim, after(s, 60 * SEC - 1));
  assertState(PowerState::Off, after(s, 60 * SEC));
  assertState(PowerState::Off, after(s, 300 * SEC - 1));
  assertState(PowerState::Sleep, after(s, 300 * SEC));
}

static void test_on_usb_the_screen_turns_off_but_the_stick_never_sleeps() {
  Idle s = awake();
  assertState(PowerState::Dim, after(s, 30 * SEC, false));
  assertState(PowerState::Off, after(s, 300 * SEC, false));
  assertState(PowerState::Off, after(s, 24 * 3600 * SEC, false));
  assertState(PowerState::Sleep, after(s, 24 * 3600 * SEC, true));  // unplugged: sleeps at once
}

static void test_a_press_while_awake_acts_and_restarts_the_idle_time() {
  Idle s = awake();
  TEST_ASSERT_FALSE(click(s, 20 * SEC));
  assertState(PowerState::Awake, after(s, 20 * SEC + 30 * SEC - 1));
  assertState(PowerState::Dim, after(s, 20 * SEC + 30 * SEC));
}

static void test_a_press_while_dim_only_wakes_the_screen_and_the_next_press_acts() {
  Idle s = awake();
  after(s, 45 * SEC);
  TEST_ASSERT_TRUE(click(s, 45 * SEC));
  assertState(PowerState::Awake, s.state);
  TEST_ASSERT_FALSE(click(s, 46 * SEC));
}

static void test_a_press_while_off_only_wakes_the_screen_and_the_next_press_acts() {
  Idle s = awake();
  after(s, 200 * SEC, false);
  TEST_ASSERT_TRUE(click(s, 200 * SEC));
  assertState(PowerState::Awake, s.state);
  TEST_ASSERT_FALSE(click(s, 201 * SEC));
  assertState(PowerState::Dim, after(s, 231 * SEC));  // the idle time counts from the last press
}

// A real button is down for a few loops before its click arrives on release.
static void test_a_button_held_down_wakes_the_screen_at_once_and_none_of_its_events_act() {
  Idle s = awake();
  after(s, 90 * SEC, false);
  TEST_ASSERT_TRUE(idleStep(s, T0 + 90 * SEC, false, true, false));      // pressed down
  assertState(PowerState::Awake, s.state);                                 // the screen is on already
  TEST_ASSERT_TRUE(idleStep(s, T0 + 91 * SEC, true, true, false));       // held 1 s: a hold event
  TEST_ASSERT_TRUE(idleStep(s, T0 + 91500, true, false, false));         // released: its click
  TEST_ASSERT_FALSE(idleStep(s, T0 + 92 * SEC, true, false, false));     // the next press acts
}

static void test_holding_a_button_keeps_the_screen_awake() {
  Idle s = awake();
  for (uint32_t ms = 0; ms <= 120 * SEC; ms += SEC) {
    TEST_ASSERT_FALSE(idleStep(s, T0 + ms, false, true, true));
  }
  assertState(PowerState::Awake, s.state);
}

static void test_the_button_that_woke_the_stick_does_nothing_when_released() {
  Idle s = idleBegin(IDLE_TIMES, T0, false, true);
  assertState(PowerState::Awake, s.state);
  TEST_ASSERT_TRUE(idleStep(s, T0 + 10, false, true, true));   // still down after the boot
  TEST_ASSERT_TRUE(idleStep(s, T0 + 300, true, false, true));  // released: its click is dropped
  TEST_ASSERT_FALSE(click(s, 2 * SEC));
}

static void test_a_wake_button_released_during_the_boot_leaves_the_next_press_alone() {
  Idle s = idleBegin(IDLE_TIMES, T0, false, true);
  idleStep(s, T0 + 10, false, false, true);  // the first loop finds it up
  TEST_ASSERT_FALSE(click(s, 2 * SEC));
}

static void test_a_dark_start_sleeps_at_once_on_battery_and_stays_off_on_usb() {
  Idle battery = idleBegin(IDLE_TIMES, T0, true, false);
  assertState(PowerState::Sleep, after(battery, 10));

  Idle usb = idleBegin(IDLE_TIMES, T0, true, false);
  assertState(PowerState::Off, after(usb, 10, false));
  TEST_ASSERT_TRUE(click(usb, 60 * SEC));  // a press lights the screen and does nothing else
  assertState(PowerState::Awake, usb.state);
}

static void test_the_test_hooks_shorter_times_follow_the_same_rules() {
  Idle s = idleBegin({3 * SEC, 6 * SEC, 10 * SEC}, T0, false, false);
  assertState(PowerState::Dim, after(s, 3 * SEC));
  assertState(PowerState::Off, after(s, 6 * SEC));
  assertState(PowerState::Sleep, after(s, 10 * SEC));
}

static void test_millis_wrapping_around_changes_nothing() {
  const uint32_t start = UINT32_MAX - 10 * SEC;
  Idle s = idleBegin(IDLE_TIMES, start, false, false);
  idleStep(s, start + 29 * SEC, false, false, true);  // wrapped past 0
  assertState(PowerState::Awake, s.state);
  idleStep(s, start + 30 * SEC, false, false, true);
  assertState(PowerState::Dim, s.state);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_screen_dims_at_30_s_turns_off_at_60_s_and_the_stick_sleeps_at_5_min);
  RUN_TEST(test_on_usb_the_screen_turns_off_but_the_stick_never_sleeps);
  RUN_TEST(test_a_press_while_awake_acts_and_restarts_the_idle_time);
  RUN_TEST(test_a_press_while_dim_only_wakes_the_screen_and_the_next_press_acts);
  RUN_TEST(test_a_press_while_off_only_wakes_the_screen_and_the_next_press_acts);
  RUN_TEST(test_a_button_held_down_wakes_the_screen_at_once_and_none_of_its_events_act);
  RUN_TEST(test_holding_a_button_keeps_the_screen_awake);
  RUN_TEST(test_the_button_that_woke_the_stick_does_nothing_when_released);
  RUN_TEST(test_a_wake_button_released_during_the_boot_leaves_the_next_press_alone);
  RUN_TEST(test_a_dark_start_sleeps_at_once_on_battery_and_stays_off_on_usb);
  RUN_TEST(test_the_test_hooks_shorter_times_follow_the_same_rules);
  RUN_TEST(test_millis_wrapping_around_changes_nothing);
  return UNITY_END();
}
