#include "pet.h"

namespace {

// The four stats, so the rate and action tables can loop over them.
enum Stat : uint8_t { FULLNESS, HAPPINESS, HYGIENE, ENERGY, NUM_STATS };
constexpr uint8_t PetState::* const STAT[NUM_STATS] = {
  &PetState::fullness, &PetState::happiness, &PetState::hygiene, &PetState::energy};

// A stat moves by `delta` once every `everyMinutes`.
struct Rate { int8_t delta; uint8_t everyMinutes; };

constexpr Rate RATES[2][NUM_STATS] = {
  // fullness   happiness   hygiene    energy
  {{-1, 4},     {-1, 5},    {-1, 8},   {-1, 6}},  // awake
  {{-1, 8},     { 0, 1},    { 0, 1},   {+2, 1}},  // asleep
};

constexpr uint8_t POOP_EVERY_MINUTES = 180;  // counts awake minutes only
constexpr uint8_t NEGLECT_MINUTES = 15;      // every 15 neglected minutes in a row is a care mistake
static_assert(NEGLECT_SICK_MINUTES % NEGLECT_MINUTES == 0,
              "a streak capped at NEGLECT_SICK_MINUTES still makes a mistake every 15 minutes");

// The evolution table (ARCHITECTURE.md section 8). Each minute, the first row that matches the
// pet's stage, age and care mistakes moves it on. Adding a form means adding a row.
struct Growth {
  Stage    from;
  uint32_t minAgeMinutes;    // age since petNew(), the egg included
  uint16_t maxCareMistakes;  // the most care mistakes this row allows
  Stage    to;
  Form     form;             // the sprite it shows from now on
};

constexpr uint32_t DAY = 24 * 60;
constexpr uint16_t ANY = UINT16_MAX;

constexpr Growth GROWTH[] = {
  //  from          min age   max mistakes  to            form
  {Stage::Egg,          5,    ANY,          Stage::Baby,  Form::Baby},
  {Stage::Baby,   1 * DAY,    ANY,          Stage::Child, Form::Child},
  {Stage::Child,  3 * DAY,    ANY,          Stage::Teen,  Form::Teen},
  {Stage::Teen,   6 * DAY,     24,          Stage::Adult, Form::Golden},   // 4 a day or fewer
  {Stage::Teen,   6 * DAY,     72,          Stage::Adult, Form::Tabby},    // 12 a day or fewer
  {Stage::Teen,   6 * DAY,    ANY,          Stage::Adult, Form::Scruffy},
  {Stage::Adult, 14 * DAY,    ANY,          Stage::Elder, Form::Elder},
};

constexpr bool onlyGrowsUp() {
  for (const Growth& g : GROWTH) {
    if (g.to <= g.from) return false;
  }
  return true;
}
static_assert(onlyGrowsUp(), "every row moves the pet to a later stage, so petGrowUp() ends");

enum class Needs : uint8_t { Awake, AwakeAndWell, AwakeAndSick, Asleep };
enum class Also  : uint8_t { Nothing, ClearPoops, FallAsleep, WakeUp, Cure };

struct Rule {
  Needs  needs;             // when the action is allowed
  int8_t delta[NUM_STATS];  // added to each stat, then clamped to 0..STAT_MAX
  Also   also;              // the one change that is not a stat
};

constexpr Rule RULES[] = {  // in Action order
  //               needs                 fullness happiness hygiene energy   also
  /* Feed     */ {Needs::Awake,        {+25,       0,        0,      0},  Also::Nothing},
  /* Snack    */ {Needs::Awake,        {+10,     +10,        0,      0},  Also::Nothing},
  /* Play     */ {Needs::AwakeAndWell, { -5,     +25,       -5,    -10},  Also::Nothing},
  /* Clean    */ {Needs::Awake,        {  0,       0,     +100,      0},  Also::ClearPoops},
  /* Sleep    */ {Needs::Awake,        {  0,       0,        0,      0},  Also::FallAsleep},
  /* Wake     */ {Needs::Asleep,       {  0,       0,        0,      0},  Also::WakeUp},
  /* Medicine */ {Needs::AwakeAndSick, {  0,     -10,        0,      0},  Also::Cure},
};
static_assert(sizeof(RULES) / sizeof(RULES[0]) == static_cast<int>(Action::Medicine) + 1,
              "one rule per Action");

constexpr const char* STAGE_NAMES[] = {"Egg", "Baby", "Child", "Teen", "Adult", "Elder"};
constexpr const char* FORM_NAMES[] = {"Egg", "Baby", "Child", "Teen", "Golden", "Tabby", "Scruffy",
                                      "Elder"};
static_assert(sizeof(STAGE_NAMES) / sizeof(STAGE_NAMES[0]) == static_cast<int>(Stage::Elder) + 1,
              "one name per Stage");
static_assert(sizeof(FORM_NAMES) / sizeof(FORM_NAMES[0]) == static_cast<int>(Form::Elder) + 1,
              "one name per Form");
constexpr const char* ACTION_NAMES[] = {"Feed", "Snack", "Play", "Clean", "Sleep", "Wake", "Medicine"};

uint8_t clampStat(int v) { return v < 0 ? 0 : v > STAT_MAX ? STAT_MAX : v; }

bool allowed(Needs needs, const PetState& s) {
  switch (needs) {
    case Needs::Awake:        return !s.asleep;
    case Needs::AwakeAndWell: return !s.asleep && !s.sick;
    case Needs::AwakeAndSick: return !s.asleep && s.sick;
    case Needs::Asleep:       return s.asleep;
  }
  return false;
}

bool hatched(Stage stage) { return stage != Stage::Egg; }

// A hatched pet's minute: its stats decay, it poops, and a need left alone is neglect.
void live(PetState& s) {
  const Rate* rate = RATES[s.asleep];
  for (int i = 0; i < NUM_STATS; i++) {
    if (++s.statMinutes[i] >= rate[i].everyMinutes) {
      s.statMinutes[i] = 0;
      s.*STAT[i] = clampStat(s.*STAT[i] + rate[i].delta);
    }
  }
  if (s.asleep && s.energy == STAT_MAX) s.asleep = false;  // wakes up rested

  if (!s.asleep && ++s.poopMinutes >= POOP_EVERY_MINUTES) {
    s.poopMinutes = 0;
    if (s.poops < MAX_POOPS) s.poops++;
  }

  bool dirty = s.poops >= TOO_MANY_POOPS || s.hygiene == 0;
  bool neglected = dirty || s.fullness == 0 || s.happiness == 0 || s.energy == 0;
  if (!neglected) {
    s.neglectMinutes = 0;
  } else if (++s.neglectMinutes % NEGLECT_MINUTES == 0) {
    if (s.careMistakes < UINT16_MAX) s.careMistakes++;
    const bool tooLong = s.neglectMinutes >= NEGLECT_SICK_MINUTES;
    if (tooLong) s.neglectMinutes = NEGLECT_SICK_MINUTES;  // it counts no further, so it can't wrap
    if (dirty || tooLong) s.sick = true;  // hunger, boredom and tiredness take 12 hours to do it
  }
}

// Moves the pet one row along the evolution table. false = no row matches.
bool grow(PetState& s) {
  for (const Growth& g : GROWTH) {
    if (g.from == s.stage && s.ageMinutes >= g.minAgeMinutes && s.careMistakes <= g.maxCareMistakes) {
      s.stage = g.to;
      s.form = g.form;
      return true;
    }
  }
  return false;
}

void stepMinute(PetState& s) {
  if (hatched(s.stage)) live(s);
  s.ageMinutes++;
  s.lastTickEpoch += 60;
  grow(s);
}

}  // namespace

PetState petNew(uint32_t nowEpoch) {
  PetState s{};
  s.version = PET_VERSION;
  s.stage = Stage::Egg;
  s.form = Form::Egg;
  s.fullness = 80;
  s.happiness = 80;
  s.hygiene = STAT_MAX;
  s.energy = STAT_MAX;
  s.lastTickEpoch = nowEpoch;
  return s;
}

void petTick(PetState& s, uint32_t minutes) {
  for (uint32_t i = 0; i < minutes; i++) stepMinute(s);
}

void petCatchUp(PetState& s, uint32_t nowEpoch) {
  if (nowEpoch < s.lastTickEpoch) {
    s.lastTickEpoch = nowEpoch;
    return;
  }
  uint32_t minutes = (nowEpoch - s.lastTickEpoch) / 60;
  if (minutes > CATCH_UP_MAX_MINUTES) {
    s.lastTickEpoch += (minutes - CATCH_UP_MAX_MINUTES) * 60;  // the time past the cap never happened
    minutes = CATCH_UP_MAX_MINUTES;
  }
  petTick(s, minutes);
}

void petHold(PetState& s, uint32_t nowEpoch) {
  if (nowEpoch < s.lastTickEpoch) s.lastTickEpoch = nowEpoch;
  else s.lastTickEpoch += (nowEpoch - s.lastTickEpoch) / 60 * 60;
}

void petClockMoved(PetState& s, uint32_t was, uint32_t now) {
  s.lastTickEpoch += now - was;
}

bool petApply(PetState& s, Action a) {
  const Rule& rule = RULES[static_cast<uint8_t>(a)];
  if (!hatched(s.stage) || !allowed(rule.needs, s)) return false;
  for (int i = 0; i < NUM_STATS; i++) s.*STAT[i] = clampStat(s.*STAT[i] + rule.delta[i]);
  switch (rule.also) {
    case Also::Nothing:    break;
    case Also::ClearPoops: s.poops = 0;      break;
    case Also::FallAsleep: s.asleep = true;  break;
    case Also::WakeUp:     s.asleep = false; break;
    case Also::Cure:       s.sick = false;   break;
  }
  return true;
}

void petGrowUp(PetState& s) {
  while (grow(s)) {}
}

bool petNeedsCare(const PetState& s) {
  return s.fullness < NEED_BELOW || s.happiness < NEED_BELOW || s.hygiene < NEED_BELOW ||
         (!s.asleep && s.energy < NEED_BELOW) || s.sick || s.poops >= TOO_MANY_POOPS;
}

const char* stageName(Stage stage) { return STAGE_NAMES[static_cast<uint8_t>(stage)]; }
const char* formName(Form form) { return FORM_NAMES[static_cast<uint8_t>(form)]; }
const char* actionName(Action a) { return ACTION_NAMES[static_cast<uint8_t>(a)]; }
