// Native unit tests for the pet model: pio test -e native
// The examples check the rules in ARCHITECTURE.md sections 8 and 10. The property tests run
// thousands of random tick and action sequences (fixed seed) against section 8's 4 invariants
// and against section 10's promise that catching up equals live play.
// Every loop is bounded, so a broken rule fails a test instead of hanging the run.
#include <stdio.h>
#include <unity.h>
#include "pet.h"

void setUp() {}
void tearDown() {}

constexpr uint32_t START_EPOCH = 1000000;
constexpr uint32_t HATCH_MINUTES = 5;  // section 8: Egg to Baby
constexpr uint32_t DAY = 24 * 60;
constexpr Action ACTIONS[] = {Action::Feed, Action::Snack, Action::Play, Action::Clean,
                              Action::Sleep, Action::Wake, Action::Medicine};

// A new pet, hatched: the Baby that most examples start from.
static PetState fresh() {
  PetState s = petNew(START_EPOCH);
  petTick(s, HATCH_MINUTES);
  return s;
}

// Tick one minute at a time until the pet is starving. That minute is its first hungry one.
static void tickUntilStarving(PetState& s) {
  for (int minute = 0; s.fullness > 0; minute++) {
    TEST_ASSERT_LESS_THAN_MESSAGE(24 * 60, minute, "a day passed and fullness never reached 0");
    petTick(s, 1);
  }
}

// Time passes for a pet whose owner cleans up every hour and does nothing else. It goes hungry,
// bored and tired, but never dirty, so nothing but the length of its neglect can make it sick.
static void cleanOnly(PetState& s, uint32_t minutes) {
  for (uint32_t i = 0; i < minutes; i++) {
    petTick(s, 1);
    if (s.ageMinutes % 60 == 0) petApply(s, Action::Clean);
  }
}

// One visit from an owner who gives the pet whatever it needs, then puts it to bed if tired.
static void lookAfter(PetState& s) {
  petApply(s, Action::Wake);
  petApply(s, Action::Medicine);
  petApply(s, Action::Clean);
  for (int i = 0; i < 3 && s.happiness < 75; i++) petApply(s, Action::Play);
  for (int i = 0; i < 4 && s.fullness < STAT_MAX; i++) petApply(s, Action::Feed);
  if (s.energy < 50) petApply(s, Action::Sleep);
}

// An owner who visits every `gapMinutes`, day and night, from a new egg until it is `days` old.
static PetState raise(uint32_t gapMinutes, uint32_t days) {
  PetState s = petNew(START_EPOCH);
  const uint32_t age = days * DAY;
  for (uint32_t visit = 0; visit <= age / gapMinutes && s.ageMinutes < age; visit++) {
    petTick(s, s.ageMinutes + gapMinutes > age ? age - s.ageMinutes : gapMinutes);
    lookAfter(s);
  }
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(age, s.ageMinutes, "the pet never got that old");
  return s;
}

// A healthy pet of `stage` and `form`, `ageMinutes` old.
static PetState aged(Stage stage, Form form, uint32_t ageMinutes, uint16_t careMistakes = 0) {
  PetState s = petNew(START_EPOCH);
  s.stage = stage;
  s.form = form;
  s.ageMinutes = ageMinutes;
  s.careMistakes = careMistakes;
  return s;
}

// ---- A new pet: an egg that hatches

static void test_a_new_pet_is_an_egg_with_healthy_stats() {
  PetState s = petNew(1234);
  TEST_ASSERT_EQUAL(PET_VERSION, s.version);
  TEST_ASSERT_EQUAL_STRING("Egg", stageName(s.stage));
  TEST_ASSERT_EQUAL_STRING("Egg", formName(s.form));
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

static void test_the_egg_hatches_into_a_baby_after_exactly_5_minutes() {
  PetState s = petNew(START_EPOCH);
  petTick(s, HATCH_MINUTES - 1);
  TEST_ASSERT_EQUAL_STRING("Egg", stageName(s.stage));
  petTick(s, 1);
  TEST_ASSERT_EQUAL_STRING("Baby", stageName(s.stage));
  TEST_ASSERT_EQUAL_STRING("Baby", formName(s.form));
  TEST_ASSERT_EQUAL(HATCH_MINUTES, s.ageMinutes);
  TEST_ASSERT_EQUAL(START_EPOCH + 60 * HATCH_MINUTES, s.lastTickEpoch);
}

static void test_an_egg_takes_no_care_and_its_stats_hold_until_it_hatches() {
  PetState s = petNew(START_EPOCH);
  const PetState egg = s;
  for (Action a : ACTIONS) {
    TEST_ASSERT_FALSE_MESSAGE(petApply(s, a), actionName(a));
    TEST_ASSERT_TRUE_MESSAGE(s == egg, actionName(a));
  }
  TEST_ASSERT_FALSE(petNeedsCare(s));
  petTick(s, HATCH_MINUTES);  // the baby comes out with the new pet's stats
  PetState baby = egg;
  baby.stage = Stage::Baby;
  baby.form = Form::Baby;
  baby.ageMinutes = HATCH_MINUTES;
  baby.lastTickEpoch += 60 * HATCH_MINUTES;
  TEST_ASSERT_TRUE(s == baby);
  TEST_ASSERT_TRUE(petApply(s, Action::Feed));
}

// ---- Time passing

static void test_an_awake_hour_lowers_each_stat_at_its_rate() {
  PetState s = fresh();
  petTick(s, 60);
  TEST_ASSERT_EQUAL(80 - 15, s.fullness);   // 1 per 4 min
  TEST_ASSERT_EQUAL(80 - 12, s.happiness);  // 1 per 5 min
  TEST_ASSERT_EQUAL(100 - 7, s.hygiene);    // 1 per 8 min
  TEST_ASSERT_EQUAL(100 - 10, s.energy);    // 1 per 6 min
  TEST_ASSERT_EQUAL(HATCH_MINUTES + 60, s.ageMinutes);
  TEST_ASSERT_EQUAL(START_EPOCH + 60 * HATCH_MINUTES + 3600, s.lastTickEpoch);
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
  const uint32_t t0 = s.lastTickEpoch;
  petCatchUp(s, t0 + 59);
  TEST_ASSERT_TRUE(s == fresh());
  petCatchUp(s, t0 + 150);  // 2 minutes and 30 s
  TEST_ASSERT_EQUAL(HATCH_MINUTES + 2, s.ageMinutes);
  TEST_ASSERT_EQUAL(t0 + 120, s.lastTickEpoch);
  petCatchUp(s, t0 + 180);  // the 30 s left over and 30 more make the third minute
  TEST_ASSERT_EQUAL(HATCH_MINUTES + 3, s.ageMinutes);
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
  TEST_ASSERT_EQUAL(HATCH_MINUTES + 91, s.ageMinutes);
}

static void test_setting_the_clock_moves_the_last_tick_so_the_pet_lives_no_step() {
  const int32_t STEPS[] = {3 * 24 * 3600, -2 * 3600};
  const uint32_t INTO_THE_MINUTE = 40, TO_THE_NEXT = 20;
  for (int32_t step : STEPS) {
    PetState s = fresh();
    const uint32_t was = s.lastTickEpoch + INTO_THE_MINUTE;
    petCatchUp(s, was);
    const uint32_t age = s.ageMinutes;
    const uint32_t now = was + step;
    petClockMoved(s, was, now);
    TEST_ASSERT_EQUAL_UINT32(now - INTO_THE_MINUTE, s.lastTickEpoch);
    petCatchUp(s, now);
    TEST_ASSERT_EQUAL_UINT32(age, s.ageMinutes);
    petCatchUp(s, now + TO_THE_NEXT);
    TEST_ASSERT_EQUAL_UINT32(age + 1, s.ageMinutes);
  }
}

// The cap decides how much time counts: the pet's last tick shows it.
static void test_a_month_away_counts_only_the_last_7_days() {
  PetState away = fresh();
  PetState week = away;
  const uint32_t now = away.lastTickEpoch + 30 * 24 * 3600 + 25;
  petCatchUp(away, now);
  week.lastTickEpoch += 23 * 24 * 3600;  // the 23 days past the cap never happened
  petTick(week, 7 * DAY);
  TEST_ASSERT_TRUE_MESSAGE(away == week, "a capped catch-up equals a week of ticks after the gap");
}

static void test_a_week_away_is_not_capped_and_a_minute_more_is() {
  PetState week = fresh();
  PetState away = week, longer = week;
  petCatchUp(away, week.lastTickEpoch + 7 * 24 * 3600 + 59);
  petCatchUp(longer, week.lastTickEpoch + 7 * 24 * 3600 + 60);
  petTick(week, 7 * DAY);
  TEST_ASSERT_TRUE(away == week);
  week.lastTickEpoch += 60;  // one minute past the cap is skipped
  TEST_ASSERT_TRUE(longer == week);
}

// ---- A held pet: a new egg still in its box (ARCHITECTURE.md section 10)

static void test_a_held_egg_lives_none_of_a_month_and_its_last_tick_keeps_up() {
  PetState s = petNew(START_EPOCH);
  const PetState laid = s;
  petHold(s, START_EPOCH + 30 * 24 * 3600 + 59);
  TEST_ASSERT_EQUAL_UINT32(START_EPOCH + 30 * 24 * 3600, s.lastTickEpoch);
  s.lastTickEpoch = laid.lastTickEpoch;
  TEST_ASSERT_TRUE_MESSAGE(s == laid, "only lastTickEpoch may change");
}

static void test_a_released_egg_lives_only_the_time_since_its_release() {
  const uint32_t released = START_EPOCH + 3 * 24 * 3600 + 30;
  PetState held = petNew(START_EPOCH);
  petHold(held, released);
  petCatchUp(held, released + HATCH_MINUTES * 60);
  PetState laidThen = petNew(START_EPOCH + 3 * 24 * 3600);
  petCatchUp(laidThen, released + HATCH_MINUTES * 60);
  TEST_ASSERT_EQUAL_STRING("Baby", stageName(held.stage));
  TEST_ASSERT_TRUE_MESSAGE(held == laidThen, "the same pet as one laid when it was released");
}

static void test_a_held_egg_under_a_clock_that_went_backwards_counts_from_now() {
  PetState s = petNew(START_EPOCH);
  const PetState laid = s;
  petHold(s, START_EPOCH - 3600);
  TEST_ASSERT_EQUAL_UINT32(START_EPOCH - 3600, s.lastTickEpoch);
  s.lastTickEpoch = laid.lastTickEpoch;
  TEST_ASSERT_TRUE(s == laid);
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

// ---- Growing up: the evolution table (ARCHITECTURE.md section 8)

static void test_a_cared_for_pet_grows_at_5_minutes_1_day_3_days_and_6_days() {
  struct Change { const char* stage; uint32_t age; };
  const Change want[] = {{"Baby", 5}, {"Child", DAY}, {"Teen", 3 * DAY}, {"Adult", 6 * DAY}};
  Change got[4] = {};
  int changes = 0;
  PetState s = petNew(START_EPOCH);
  for (uint32_t minute = 1; minute <= 6 * DAY; minute++) {
    const Stage was = s.stage;
    petTick(s, 1);
    if (s.stage != was && changes++ < 4) got[changes - 1] = {stageName(s.stage), s.ageMinutes};
    if (minute % 180 == 0) lookAfter(s);  // a visit every 3 hours keeps it alive and well
  }
  TEST_ASSERT_EQUAL(4, changes);
  for (int i = 0; i < 4; i++) {
    TEST_ASSERT_EQUAL_STRING(want[i].stage, got[i].stage);
    TEST_ASSERT_EQUAL_UINT32(want[i].age, got[i].age);
  }
}

// Six days from the egg, the adult's form follows how often its owner came by.
static void test_six_days_of_visits_every_3_hours_grow_a_golden_adult() {
  PetState s = raise(3 * 60, 6);
  TEST_ASSERT_EQUAL_STRING("Adult", stageName(s.stage));
  TEST_ASSERT_LESS_OR_EQUAL(24, s.careMistakes);
  TEST_ASSERT_EQUAL_STRING("Golden", formName(s.form));
}

static void test_six_days_of_visits_every_7_and_a_half_hours_grow_a_tabby_adult() {
  PetState s = raise(7 * 60 + 30, 6);
  TEST_ASSERT_EQUAL_STRING("Adult", stageName(s.stage));
  TEST_ASSERT_GREATER_THAN(24, s.careMistakes);
  TEST_ASSERT_LESS_OR_EQUAL(72, s.careMistakes);
  TEST_ASSERT_EQUAL_STRING("Tabby", formName(s.form));
}

static void test_six_days_of_visits_every_9_hours_grow_a_scruffy_adult() {
  PetState s = raise(9 * 60, 6);
  TEST_ASSERT_EQUAL_STRING("Adult", stageName(s.stage));
  TEST_ASSERT_GREATER_THAN(72, s.careMistakes);
  TEST_ASSERT_EQUAL_STRING("Scruffy", formName(s.form));
}

// The care mistakes on the minute it grows up pick the form: 24 or fewer, 72 or fewer, more.
static void test_the_adult_form_is_picked_by_the_care_mistakes_at_6_days() {
  const struct { uint16_t mistakes; const char* form; } cases[] = {
    {0, "Golden"}, {24, "Golden"}, {25, "Tabby"}, {72, "Tabby"}, {73, "Scruffy"}, {UINT16_MAX, "Scruffy"}};
  for (auto c : cases) {
    PetState s = aged(Stage::Teen, Form::Teen, 6 * DAY - 2, c.mistakes);
    petTick(s, 1);
    TEST_ASSERT_EQUAL_STRING("Teen", stageName(s.stage));
    petTick(s, 1);
    TEST_ASSERT_EQUAL_STRING("Adult", stageName(s.stage));
    TEST_ASSERT_EQUAL_STRING(c.form, formName(s.form));
  }
}

static void test_an_adult_keeps_its_form_until_it_becomes_an_elder_at_14_days() {
  PetState s = aged(Stage::Adult, Form::Golden, 14 * DAY - 1, 500);  // many mistakes since
  petTick(s, 1);
  TEST_ASSERT_EQUAL_STRING("Elder", stageName(s.stage));
  TEST_ASSERT_EQUAL_STRING("Elder", formName(s.form));
  PetState adult = aged(Stage::Adult, Form::Golden, 14 * DAY - 2, 500);
  petTick(adult, 1);
  TEST_ASSERT_EQUAL_STRING("Golden", formName(adult.form));
}

static void test_an_elder_stays_an_elder() {
  PetState s = aged(Stage::Elder, Form::Elder, 21 * DAY - 1);
  petTick(s, 365 * DAY);
  TEST_ASSERT_EQUAL_STRING("Elder", stageName(s.stage));
  TEST_ASSERT_EQUAL_STRING("Elder", formName(s.form));
}

// ---- Long neglect: poor health, never death

static void test_12_hours_of_neglect_in_a_row_make_the_pet_sick_whatever_it_needs() {
  PetState s = fresh();
  tickUntilStarving(s);        // the 1st neglected minute
  cleanOnly(s, 12 * 60 - 2);
  TEST_ASSERT_FALSE(s.sick);
  cleanOnly(s, 1);             // the 720th
  TEST_ASSERT_TRUE(s.sick);
  TEST_ASSERT_EQUAL(12 * 60 / 15, s.careMistakes);  // still one every 15 minutes
  TEST_ASSERT_EQUAL_STRING("Baby", stageName(s.stage));
}

static void test_medicine_alone_cures_the_pet_for_15_minutes_while_the_neglect_goes_on() {
  PetState s = fresh();
  tickUntilStarving(s);
  cleanOnly(s, 12 * 60 - 1);   // sick from 12 hours of hunger
  TEST_ASSERT_TRUE(petApply(s, Action::Medicine));
  cleanOnly(s, 14);
  TEST_ASSERT_FALSE(s.sick);
  cleanOnly(s, 1);             // still hungry at the next care mistake
  TEST_ASSERT_TRUE(s.sick);
}

static void test_care_starts_the_12_hours_again() {
  PetState s = fresh();
  tickUntilStarving(s);
  cleanOnly(s, 12 * 60 - 2);   // one minute short of falling sick
  lookAfter(s);
  s.fullness = 1;
  tickUntilStarving(s);        // the 1st minute of a new streak
  cleanOnly(s, 12 * 60 - 2);
  TEST_ASSERT_FALSE_MESSAGE(s.sick, "the old streak still counted");
  cleanOnly(s, 1);
  TEST_ASSERT_TRUE(s.sick);
}

static void test_a_week_alone_leaves_the_pet_sick_not_dead_and_one_visit_brings_it_back() {
  PetState off = fresh();
  PetState on = off;
  petCatchUp(off, off.lastTickEpoch + 7 * 24 * 3600);       // the Stick off for a week
  for (uint32_t i = 0; i < 7 * DAY; i++) petTick(on, 1);  // or on, and no one came
  PetState pets[] = {off, on};
  for (PetState s : pets) {
    TEST_ASSERT_EQUAL_STRING("Adult", stageName(s.stage));
    TEST_ASSERT_EQUAL_STRING("Scruffy", formName(s.form));
    TEST_ASSERT_TRUE(s.sick);
    TEST_ASSERT_EQUAL(0, s.fullness);
    TEST_ASSERT_EQUAL(0, s.happiness);
    TEST_ASSERT_EQUAL(0, s.hygiene);
    TEST_ASSERT_EQUAL(MAX_POOPS, s.poops);
    TEST_ASSERT_TRUE(petNeedsCare(s));
    lookAfter(s);
    TEST_ASSERT_FALSE(s.sick);
    TEST_ASSERT_FALSE(petNeedsCare(s));
    const uint16_t mistakes = s.careMistakes;
    petTick(s, 3 * 60);        // it stays well until the next visit
    TEST_ASSERT_FALSE(s.sick);
    TEST_ASSERT_EQUAL(mistakes, s.careMistakes);
  }
}

// Two months is longer than a 16-bit count of minutes in a row can hold.
static void test_two_months_alone_still_count_a_care_mistake_every_15_minutes() {
  PetState s = fresh();
  s.fullness = 1;
  tickUntilStarving(s);        // the 1st neglected minute, and the pet's first
  petTick(s, 60 * DAY);
  TEST_ASSERT_EQUAL((1 + 60 * DAY) / 15, s.careMistakes);
  TEST_ASSERT_TRUE(s.sick);
  TEST_ASSERT_EQUAL_STRING("Elder", stageName(s.stage));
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

// A hatched pet anywhere in its legal range, with its minute counters scrambled by some time.
// Its random age is up to 22 days, so its first ticks grow it a stage a minute to match.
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
  s.ageMinutes = HATCH_MINUTES + rnd(22 * DAY);
  petTick(s, 1 + rnd(600));
  return s;
}

static void randomStep(PetState& s) {
  if (rnd(2)) {
    petTick(s, randomMinutes());
  } else {
    petApply(s, randomAction());
  }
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

static void test_invariant_3_one_visit_of_care_brings_any_pet_back_to_health() {
  rng = 0x3456789u;
  for (int run = 0; run < RUNS; run++) {
    PetState s = randomPet();
    for (int step = 0; step < STEPS; step++) {
      randomStep(s);
      PetState visited = s;
      lookAfter(visited);
      TEST_ASSERT_FALSE_MESSAGE(visited.sick, at(run, step));
      TEST_ASSERT_FALSE_MESSAGE(petNeedsCare(visited), at(run, step));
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
  RUN_TEST(test_a_new_pet_is_an_egg_with_healthy_stats);
  RUN_TEST(test_the_egg_hatches_into_a_baby_after_exactly_5_minutes);
  RUN_TEST(test_an_egg_takes_no_care_and_its_stats_hold_until_it_hatches);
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
  RUN_TEST(test_setting_the_clock_moves_the_last_tick_so_the_pet_lives_no_step);
  RUN_TEST(test_a_month_away_counts_only_the_last_7_days);
  RUN_TEST(test_a_week_away_is_not_capped_and_a_minute_more_is);
  RUN_TEST(test_a_held_egg_lives_none_of_a_month_and_its_last_tick_keeps_up);
  RUN_TEST(test_a_released_egg_lives_only_the_time_since_its_release);
  RUN_TEST(test_a_held_egg_under_a_clock_that_went_backwards_counts_from_now);
  RUN_TEST(test_a_new_pet_needs_no_care);
  RUN_TEST(test_any_stat_under_25_needs_care);
  RUN_TEST(test_a_sleeping_pet_low_on_energy_needs_nothing_it_is_resting);
  RUN_TEST(test_a_sick_pet_or_3_poops_need_care);
  RUN_TEST(test_four_awake_hours_leave_a_new_pet_hungry_enough_to_need_care);
  RUN_TEST(test_a_cared_for_pet_grows_at_5_minutes_1_day_3_days_and_6_days);
  RUN_TEST(test_six_days_of_visits_every_3_hours_grow_a_golden_adult);
  RUN_TEST(test_six_days_of_visits_every_7_and_a_half_hours_grow_a_tabby_adult);
  RUN_TEST(test_six_days_of_visits_every_9_hours_grow_a_scruffy_adult);
  RUN_TEST(test_the_adult_form_is_picked_by_the_care_mistakes_at_6_days);
  RUN_TEST(test_an_adult_keeps_its_form_until_it_becomes_an_elder_at_14_days);
  RUN_TEST(test_an_elder_stays_an_elder);
  RUN_TEST(test_12_hours_of_neglect_in_a_row_make_the_pet_sick_whatever_it_needs);
  RUN_TEST(test_medicine_alone_cures_the_pet_for_15_minutes_while_the_neglect_goes_on);
  RUN_TEST(test_care_starts_the_12_hours_again);
  RUN_TEST(test_a_week_alone_leaves_the_pet_sick_not_dead_and_one_visit_brings_it_back);
  RUN_TEST(test_two_months_alone_still_count_a_care_mistake_every_15_minutes);
  RUN_TEST(test_invariant_1_stats_stay_in_0_to_100_and_poops_in_0_to_4);
  RUN_TEST(test_invariant_2_one_long_tick_equals_two_ticks_that_add_up);
  RUN_TEST(test_catch_up_equals_live_ticks_however_the_calls_split_the_time);
  RUN_TEST(test_invariant_3_one_visit_of_care_brings_any_pet_back_to_health);
  RUN_TEST(test_invariant_4_actions_never_change_age_or_last_tick_time);
  return UNITY_END();
}
