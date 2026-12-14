// Native unit tests for the pet model: pio test -e native
// The examples check the rules in ARCHITECTURE.md sections 8 and 10. The property tests run
// thousands of random tick and action sequences (fixed seed) against section 8's 4 invariants
// and against section 10's promise that catching up equals live play.
#include <stdio.h>
#include <unity.h>
#include "pet.h"

void setUp() {}
void tearDown() {}

constexpr uint32_t START_EPOCH = 1000000;
constexpr Action ACTIONS[] = {Action::Feed, Action::Snack, Action::Play, Action::Clean,
                              Action::Sleep, Action::Wake, Action::Medicine};

static PetState fresh() { return petNew(START_EPOCH); }

// Tick one minute at a time until the pet is starving. That minute is its first hungry one.
static void tickUntilStarving(PetState& s) {
  for (int minute = 0; s.fullness > 0; minute++) {
    TEST_ASSERT_LESS_THAN_MESSAGE(24 * 60, minute, "a day passed and fullness never reached 0");
    petTick(s, 1);
  }
}

// ---- A new pet

static void test_a_new_pet_is_a_healthy_awake_baby() {
  PetState s = petNew(1234);
  TEST_ASSERT_EQUAL(PET_VERSION, s.version);
  TEST_ASSERT_EQUAL_STRING("Baby", stageName(s.stage));
  TEST_ASSERT_EQUAL(80, s.fullness);
  TEST_ASSERT_EQUAL(80, s.happiness);
  TEST_ASSERT_EQUAL(100, s.hygiene);
  TEST_ASSERT_EQUAL(100, s.energy);
  TEST_ASSERT_EQUAL(0, s.poops);
  TEST_ASSERT_FALSE(s.asleep);
  TEST_ASSERT_FALSE(s.sick);
  TEST_ASSERT_EQUAL(0, s.careMistakes);
  TEST_ASSERT_EQUAL(0, s.ageMinutes);
  TEST_ASSERT_EQUAL(1234, s.lastTickEpoch);
}

// ---- Time passing

static void test_an_awake_hour_lowers_each_stat_at_its_rate() {
  PetState s = fresh();
  petTick(s, 60);
  TEST_ASSERT_EQUAL(80 - 15, s.fullness);   // 1 per 4 min
  TEST_ASSERT_EQUAL(80 - 12, s.happiness);  // 1 per 5 min
  TEST_ASSERT_EQUAL(100 - 7, s.hygiene);    // 1 per 8 min
  TEST_ASSERT_EQUAL(100 - 10, s.energy);    // 1 per 6 min
  TEST_ASSERT_EQUAL(60, s.ageMinutes);
  TEST_ASSERT_EQUAL(START_EPOCH + 3600, s.lastTickEpoch);
}

static void test_fullness_drops_exactly_15_every_awake_hour() {
  PetState s = fresh();
  s.fullness = 100;
  for (int hour = 1; hour <= 6; hour++) {
    petTick(s, 60);
    TEST_ASSERT_EQUAL(100 - 15 * hour, s.fullness);
  }
}

static void test_a_poop_comes_every_3_awake_hours_and_they_stop_at_4() {
  PetState s = fresh();
  petTick(s, 179);
  TEST_ASSERT_EQUAL(0, s.poops);
  petTick(s, 1);
  TEST_ASSERT_EQUAL(1, s.poops);
  petTick(s, 5 * 180);
  TEST_ASSERT_EQUAL(4, s.poops);
}

static void test_a_sleeping_pet_gains_2_energy_a_minute_and_wakes_at_100() {
  PetState s = fresh();
  s.energy = 50;
  TEST_ASSERT_TRUE(petApply(s, Action::Sleep));
  petTick(s, 24);
  TEST_ASSERT_EQUAL(98, s.energy);
  TEST_ASSERT_TRUE(s.asleep);
  petTick(s, 1);
  TEST_ASSERT_EQUAL(100, s.energy);
  TEST_ASSERT_FALSE(s.asleep);
}

static void test_a_sleeping_pet_gets_hungry_at_half_speed_and_nothing_else_drops() {
  PetState s = fresh();
  s.energy = 0;  // 50 minutes of sleep until rested
  petApply(s, Action::Sleep);
  petTick(s, 48);
  TEST_ASSERT_TRUE(s.asleep);
  TEST_ASSERT_EQUAL(80 - 6, s.fullness);  // 1 per 8 min
  TEST_ASSERT_EQUAL(80, s.happiness);
  TEST_ASSERT_EQUAL(100, s.hygiene);
}

static void test_the_poop_clock_stops_while_the_pet_sleeps() {
  PetState s = fresh();
  petTick(s, 179);
  s.energy = 0;
  petApply(s, Action::Sleep);
  petTick(s, 40);
  TEST_ASSERT_EQUAL(0, s.poops);
  petApply(s, Action::Wake);
  petTick(s, 1);
  TEST_ASSERT_EQUAL(1, s.poops);
}

// ---- Neglect, care mistakes, sickness

static void test_15_neglected_minutes_in_a_row_are_a_care_mistake() {
  PetState s = fresh();
  s.fullness = 1;
  tickUntilStarving(s);
  petTick(s, 13);
  TEST_ASSERT_EQUAL(0, s.careMistakes);
  petTick(s, 1);  // the 15th hungry minute
  TEST_ASSERT_EQUAL(1, s.careMistakes);
  petTick(s, 15);
  TEST_ASSERT_EQUAL(2, s.careMistakes);
  TEST_ASSERT_FALSE(s.sick);  // hunger counts a mistake but does not make it sick
}

static void test_care_in_time_restarts_the_15_minutes() {
  PetState s = fresh();
  s.fullness = 1;
  tickUntilStarving(s);
  petTick(s, 13);  // 14 hungry minutes
  petApply(s, Action::Feed);
  tickUntilStarving(s);
  petTick(s, 13);  // 14 hungry minutes again
  TEST_ASSERT_EQUAL(0, s.careMistakes);
}

static void test_15_minutes_with_3_poops_makes_the_pet_sick() {
  PetState s = fresh();
  s.poops = 3;
  petTick(s, 14);
  TEST_ASSERT_FALSE(s.sick);
  petTick(s, 1);
  TEST_ASSERT_TRUE(s.sick);
  TEST_ASSERT_EQUAL(1, s.careMistakes);
}

// ---- Actions

static void test_feed_adds_25_fullness_up_to_100() {
  PetState s = fresh();
  s.fullness = 50;
  TEST_ASSERT_TRUE(petApply(s, Action::Feed));
  TEST_ASSERT_EQUAL(75, s.fullness);
  TEST_ASSERT_TRUE(petApply(s, Action::Feed));
  TEST_ASSERT_EQUAL(100, s.fullness);
}

static void test_play_trades_food_hygiene_and_energy_for_happiness() {
  PetState s = fresh();
  s.happiness = 50;
  TEST_ASSERT_TRUE(petApply(s, Action::Play));
  TEST_ASSERT_EQUAL(75, s.happiness);
  TEST_ASSERT_EQUAL(75, s.fullness);
  TEST_ASSERT_EQUAL(95, s.hygiene);
  TEST_ASSERT_EQUAL(90, s.energy);
}

static void test_clean_clears_the_poops_and_restores_hygiene() {
  PetState s = fresh();
  petTick(s, 2 * 180);
  TEST_ASSERT_EQUAL(2, s.poops);
  TEST_ASSERT_TRUE(petApply(s, Action::Clean));
  TEST_ASSERT_EQUAL(0, s.poops);
  TEST_ASSERT_EQUAL(100, s.hygiene);
}

static void test_sleep_and_wake_each_work_only_once() {
  PetState s = fresh();
  TEST_ASSERT_FALSE(petApply(s, Action::Wake));
  TEST_ASSERT_TRUE(petApply(s, Action::Sleep));
  TEST_ASSERT_TRUE(s.asleep);
  TEST_ASSERT_FALSE(petApply(s, Action::Sleep));
  TEST_ASSERT_TRUE(petApply(s, Action::Wake));
  TEST_ASSERT_FALSE(s.asleep);
}

static void test_a_sleeping_pet_refuses_everything_but_wake() {
  PetState s = fresh();
  s.sick = true;
  petApply(s, Action::Sleep);
  const PetState asleep = s;
  for (Action a : ACTIONS) {
    if (a == Action::Wake) continue;
    TEST_ASSERT_FALSE_MESSAGE(petApply(s, a), actionName(a));
    TEST_ASSERT_TRUE_MESSAGE(s == asleep, actionName(a));
  }
  TEST_ASSERT_TRUE(petApply(s, Action::Wake));
}

static void test_medicine_works_only_on_a_sick_pet_and_cures_it() {
  PetState s = fresh();
  TEST_ASSERT_FALSE(petApply(s, Action::Medicine));
  s.sick = true;
  TEST_ASSERT_TRUE(petApply(s, Action::Medicine));
  TEST_ASSERT_FALSE(s.sick);
}

static void test_a_sick_pet_will_not_play_but_takes_other_care() {
  PetState s = fresh();
  s.sick = true;
  const PetState before = s;
  TEST_ASSERT_FALSE(petApply(s, Action::Play));
  TEST_ASSERT_TRUE(s == before);
  TEST_ASSERT_TRUE(petApply(s, Action::Feed));
}

// ---- Catching up (ARCHITECTURE.md section 10)

static void test_catch_up_counts_whole_minutes_and_keeps_the_seconds_left_over() {
  PetState s = fresh();
  petCatchUp(s, START_EPOCH + 59);
  TEST_ASSERT_TRUE(s == fresh());
  petCatchUp(s, START_EPOCH + 150);  // 2 minutes and 30 s
  TEST_ASSERT_EQUAL(2, s.ageMinutes);
  TEST_ASSERT_EQUAL(START_EPOCH + 120, s.lastTickEpoch);
  petCatchUp(s, START_EPOCH + 180);  // the 30 s left over and 30 more make the third minute
  TEST_ASSERT_EQUAL(3, s.ageMinutes);
}

static void test_a_clock_that_went_backwards_keeps_the_stats_and_counts_from_now() {
  PetState s = fresh();
  petTick(s, 90);
  PetState before = s;
  const uint32_t now = s.lastTickEpoch - 3600;
  petCatchUp(s, now);
  TEST_ASSERT_EQUAL(now, s.lastTickEpoch);
  s.lastTickEpoch = before.lastTickEpoch;
  TEST_ASSERT_TRUE_MESSAGE(s == before, "only lastTickEpoch may change");
  s.lastTickEpoch = now;
  petCatchUp(s, now + 60);
  TEST_ASSERT_EQUAL(91, s.ageMinutes);
}

static void test_a_month_away_ages_the_pet_exactly_7_days() {
  PetState away = fresh();
  const uint32_t now = START_EPOCH + 30 * 24 * 3600 + 25;
  petCatchUp(away, now);
  PetState week = fresh();
  petTick(week, 7 * 24 * 60);
  TEST_ASSERT_EQUAL(7 * 24 * 60, away.ageMinutes);
  TEST_ASSERT_EQUAL(now - 25, away.lastTickEpoch);  // the 23 days past the cap are skipped
  away.lastTickEpoch = week.lastTickEpoch;
  TEST_ASSERT_TRUE_MESSAGE(away == week, "a capped catch-up equals a week of ticks");
}

static void test_a_week_away_is_not_capped() {
  PetState away = fresh();
  petCatchUp(away, START_EPOCH + 7 * 24 * 3600 + 59);
  TEST_ASSERT_EQUAL(7 * 24 * 60, away.ageMinutes);
  TEST_ASSERT_EQUAL(START_EPOCH + 7 * 24 * 3600, away.lastTickEpoch);
}

// ---- Needs care (the hourly timer wake beeps for it)

static void test_a_new_pet_needs_no_care() {
  TEST_ASSERT_FALSE(petNeedsCare(fresh()));
}

static void test_any_stat_under_25_needs_care() {
  uint8_t PetState::* const stats[] = {&PetState::fullness, &PetState::happiness,
                                       &PetState::hygiene, &PetState::energy};
  for (auto stat : stats) {
    PetState s = fresh();
    s.*stat = 25;
    TEST_ASSERT_FALSE(petNeedsCare(s));
    s.*stat = 24;
    TEST_ASSERT_TRUE(petNeedsCare(s));
  }
}

static void test_a_sleeping_pet_low_on_energy_needs_nothing_it_is_resting() {
  PetState s = fresh();
  s.energy = 10;
  s.asleep = true;
  TEST_ASSERT_FALSE(petNeedsCare(s));
  s.fullness = 10;  // but hunger still counts while it sleeps
  TEST_ASSERT_TRUE(petNeedsCare(s));
}

static void test_a_sick_pet_or_3_poops_need_care() {
  PetState sick = fresh();
  sick.sick = true;
  TEST_ASSERT_TRUE(petNeedsCare(sick));
  PetState poops = fresh();
  poops.poops = 2;
  TEST_ASSERT_FALSE(petNeedsCare(poops));
  poops.poops = 3;
  TEST_ASSERT_TRUE(petNeedsCare(poops));
}

static void test_four_awake_hours_leave_a_new_pet_hungry_enough_to_need_care() {
  PetState s = fresh();
  petTick(s, 3 * 60);
  TEST_ASSERT_FALSE(petNeedsCare(s));  // fullness 35
  petTick(s, 60);
  TEST_ASSERT_EQUAL(20, s.fullness);
  TEST_ASSERT_TRUE(petNeedsCare(s));
}

static void test_a_gone_pet_needs_nothing() {
  PetState s = fresh();
  s.fullness = 0;
  s.sick = true;
  s.stage = Stage::Gone;
  TEST_ASSERT_FALSE(petNeedsCare(s));
}

// ---- Invariants (ARCHITECTURE.md section 8), checked over random sequences

constexpr int RUNS = 300;
constexpr int STEPS = 100;

static uint32_t rng;

static uint32_t rnd(uint32_t n) {  // xorshift32: the same numbers on every machine
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng % n;
}

static Action randomAction() { return ACTIONS[rnd(sizeof(ACTIONS) / sizeof(ACTIONS[0]))]; }

// Mostly short gaps, sometimes hours, sometimes up to 3 days of catch-up.
static uint32_t randomMinutes() {
  static constexpr uint32_t SPANS[] = {3, 60, 600, 3 * 24 * 60};
  return rnd(SPANS[rnd(4)] + 1);
}

// A pet anywhere in its legal range, with its minute counters scrambled by some time.
static PetState randomPet() {
  PetState s = petNew(rnd(2000000000));
  s.fullness = rnd(STAT_MAX + 1);
  s.happiness = rnd(STAT_MAX + 1);
  s.hygiene = rnd(STAT_MAX + 1);
  s.energy = rnd(STAT_MAX + 1);
  s.poops = rnd(MAX_POOPS + 1);
  s.asleep = rnd(2);
  s.sick = rnd(2);
  s.careMistakes = rnd(100);
  s.ageMinutes = rnd(100000);
  petTick(s, rnd(600));
  return s;
}

// One random step: a tick or an action. Returns true when it was an action.
static bool randomStep(PetState& s) {
  if (rnd(2)) {
    petTick(s, randomMinutes());
    return false;
  }
  petApply(s, randomAction());
  return true;
}

static char where[48];

static const char* at(int run, int step) {
  snprintf(where, sizeof(where), "run %d step %d", run, step);
  return where;
}

static void test_invariant_1_stats_stay_in_0_to_100_and_poops_in_0_to_4() {
  rng = 0x1234567u;
  for (int run = 0; run < RUNS; run++) {
    PetState s = randomPet();
    for (int step = 0; step < STEPS; step++) {
      randomStep(s);
      bool ok = s.fullness <= 100 && s.happiness <= 100 && s.hygiene <= 100 &&
                s.energy <= 100 && s.poops <= 4;
      TEST_ASSERT_TRUE_MESSAGE(ok, at(run, step));
    }
  }
}

static void test_invariant_2_one_long_tick_equals_two_ticks_that_add_up() {
  rng = 0x2345678u;
  for (int run = 0; run < RUNS; run++) {
    PetState s = randomPet();
    for (int step = 0; step < STEPS; step++) {
      uint32_t n = randomMinutes();
      uint32_t a = rnd(n + 1);
      PetState whole = s, split = s;
      petTick(whole, n);
      petTick(split, a);
      petTick(split, n - a);
      TEST_ASSERT_TRUE_MESSAGE(whole == split, at(run, step));
      s = whole;
      petApply(s, randomAction());
    }
  }
}

// Catch-up of N minutes, in one call at boot or in many from the live loop, is N live ticks.
static void test_catch_up_equals_live_ticks_however_the_calls_split_the_time() {
  rng = 0x6789ABCu;
  for (int run = 0; run < RUNS; run++) {
    PetState s = randomPet();
    for (int step = 0; step < 10; step++) {
      const uint32_t minutes = randomMinutes();
      const uint32_t now = s.lastTickEpoch + minutes * 60 + rnd(60);
      PetState live = s, boot = s, loop = s;
      for (uint32_t i = 0; i < minutes; i++) petTick(live, 1);
      petCatchUp(boot, now);
      for (uint32_t t = s.lastTickEpoch; t < now; t += 1 + rnd(90)) petCatchUp(loop, t);
      petCatchUp(loop, now);
      TEST_ASSERT_TRUE_MESSAGE(boot == live, at(run, step));
      TEST_ASSERT_TRUE_MESSAGE(loop == live, at(run, step));
      s = live;
      petApply(s, randomAction());
    }
  }
}

static void test_invariant_3_a_gone_pet_ignores_ticks_and_actions() {
  rng = 0x3456789u;
  for (int run = 0; run < RUNS; run++) {
    PetState s = randomPet();
    s.stage = Stage::Gone;
    const PetState gone = s;
    for (int step = 0; step < STEPS; step++) {
      petTick(s, randomMinutes());
      petCatchUp(s, rnd(UINT32_MAX));
      TEST_ASSERT_FALSE_MESSAGE(petApply(s, randomAction()), at(run, step));
      TEST_ASSERT_TRUE_MESSAGE(s == gone, at(run, step));
    }
  }
}

static void test_invariant_4_actions_never_change_age_or_last_tick_time() {
  rng = 0x456789Au;
  for (int run = 0; run < RUNS; run++) {
    PetState s = randomPet();
    for (int step = 0; step < STEPS; step++) {
      randomStep(s);
      const PetState before = s;
      petApply(s, randomAction());
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(before.ageMinutes, s.ageMinutes, at(run, step));
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(before.lastTickEpoch, s.lastTickEpoch, at(run, step));
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_new_pet_is_a_healthy_awake_baby);
  RUN_TEST(test_an_awake_hour_lowers_each_stat_at_its_rate);
  RUN_TEST(test_fullness_drops_exactly_15_every_awake_hour);
  RUN_TEST(test_a_poop_comes_every_3_awake_hours_and_they_stop_at_4);
  RUN_TEST(test_a_sleeping_pet_gains_2_energy_a_minute_and_wakes_at_100);
  RUN_TEST(test_a_sleeping_pet_gets_hungry_at_half_speed_and_nothing_else_drops);
  RUN_TEST(test_the_poop_clock_stops_while_the_pet_sleeps);
  RUN_TEST(test_15_neglected_minutes_in_a_row_are_a_care_mistake);
  RUN_TEST(test_care_in_time_restarts_the_15_minutes);
  RUN_TEST(test_15_minutes_with_3_poops_makes_the_pet_sick);
  RUN_TEST(test_feed_adds_25_fullness_up_to_100);
  RUN_TEST(test_play_trades_food_hygiene_and_energy_for_happiness);
  RUN_TEST(test_clean_clears_the_poops_and_restores_hygiene);
  RUN_TEST(test_sleep_and_wake_each_work_only_once);
  RUN_TEST(test_a_sleeping_pet_refuses_everything_but_wake);
  RUN_TEST(test_medicine_works_only_on_a_sick_pet_and_cures_it);
  RUN_TEST(test_a_sick_pet_will_not_play_but_takes_other_care);
  RUN_TEST(test_catch_up_counts_whole_minutes_and_keeps_the_seconds_left_over);
  RUN_TEST(test_a_clock_that_went_backwards_keeps_the_stats_and_counts_from_now);
  RUN_TEST(test_a_month_away_ages_the_pet_exactly_7_days);
  RUN_TEST(test_a_week_away_is_not_capped);
  RUN_TEST(test_a_new_pet_needs_no_care);
  RUN_TEST(test_any_stat_under_25_needs_care);
  RUN_TEST(test_a_sleeping_pet_low_on_energy_needs_nothing_it_is_resting);
  RUN_TEST(test_a_sick_pet_or_3_poops_need_care);
  RUN_TEST(test_four_awake_hours_leave_a_new_pet_hungry_enough_to_need_care);
  RUN_TEST(test_a_gone_pet_needs_nothing);
  RUN_TEST(test_catch_up_equals_live_ticks_however_the_calls_split_the_time);
  RUN_TEST(test_invariant_1_stats_stay_in_0_to_100_and_poops_in_0_to_4);
  RUN_TEST(test_invariant_2_one_long_tick_equals_two_ticks_that_add_up);
  RUN_TEST(test_invariant_3_a_gone_pet_ignores_ticks_and_actions);
  RUN_TEST(test_invariant_4_actions_never_change_age_or_last_tick_time);
  return UNITY_END();
}
