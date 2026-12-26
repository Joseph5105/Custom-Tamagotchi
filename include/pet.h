#pragma once
#include <stdint.h>

// The pet model: plain C++ with no M5Unified, so it builds and is tested on the Mac
// (pio test -e native). See ARCHITECTURE.md section 8.

enum class Stage  : uint8_t { Egg, Baby, Child, Teen, Adult, Elder };
// What the pet looks like: one form per stage, except Adult, whose form its care mistakes pick
// (Golden, Tabby, Scruffy: good, ok, bad). Each form has its own sprite.
enum class Form   : uint8_t { Egg, Baby, Child, Teen, Golden, Tabby, Scruffy, Elder };
enum class Action : uint8_t { Feed, Snack, Play, Clean, Sleep, Wake, Medicine };

constexpr uint8_t PET_VERSION = 2;  // the save format's version byte. Bump it when the fields change
constexpr uint8_t STAT_MAX = 100;   // every stat is 0..STAT_MAX, and 100 is good
constexpr uint8_t MAX_POOPS = 4;
constexpr uint8_t TOO_MANY_POOPS = 3;  // this many, left 15 minutes, is neglect
constexpr uint8_t NEED_BELOW = 25;     // a stat under this needs care, and the pet screen shows it
constexpr uint16_t NEGLECT_SICK_MINUTES = 12 * 60;  // neglected this long in a row, the pet falls sick
constexpr uint32_t CATCH_UP_MAX_MINUTES = 7 * 24 * 60;

struct PetState {
  uint8_t  version;
  Stage    stage;
  Form     form;
  uint8_t  fullness;
  uint8_t  happiness;
  uint8_t  hygiene;
  uint8_t  energy;
  uint8_t  poops;           // 0..MAX_POOPS
  bool     asleep;
  bool     sick;
  uint16_t careMistakes;    // picks which adult it becomes
  uint32_t ageMinutes;
  uint32_t lastTickEpoch;   // Unix seconds, moved 60 s per ticked minute

  // Minute counters behind the fractional rates ("-1 every 4 min"). They are state,
  // so a tick split in two lands where one long tick does.
  uint8_t  statMinutes[4];  // fullness, happiness, hygiene, energy
  uint8_t  poopMinutes;     // awake minutes since the last poop
  uint16_t neglectMinutes;  // minutes in a row with a stat at 0 or 3+ poops, capped near 12 h

  bool operator==(const PetState&) const = default;
};

PetState    petNew(uint32_t nowEpoch);                 // an Egg, which hatches 5 minutes later
// Time passes: `minutes` one-minute steps. Each grows the pet by the evolution table in pet.cpp.
// Every 15 minutes of neglect in a row is a care mistake, and it makes the pet sick when it is
// dirty or when the neglect has lasted NEGLECT_SICK_MINUTES.
void        petTick(PetState& s, uint32_t minutes);
// Time passes up to `nowEpoch`: petTick() for the whole minutes since lastTickEpoch, at most
// CATCH_UP_MAX_MINUTES. If the clock went backwards, the pet keeps its stats and counts from now.
void        petCatchUp(PetState& s, uint32_t nowEpoch);
// petCatchUp() for a held pet, a new egg still in its box (ARCHITECTURE.md section 10): it lives
// none of the time. lastTickEpoch moves the same whole minutes, so the pet doesn't live them later.
void        petHold(PetState& s, uint32_t nowEpoch);
// The clock was set from `was` to `now` (Set clock, NTP). lastTickEpoch moves by the same step, so
// the pet neither lives the difference nor sees a clock that went backwards.
void        petClockMoved(PetState& s, uint32_t was, uint32_t now);
bool        petApply(PetState& s, Action a);         // a player acts. false = not allowed now
// Moves the pet along the evolution table until no row matches: the stage and form its age and
// care mistakes reach.
void        petGrowUp(PetState& s);
// A stat under NEED_BELOW (energy only while awake), sick, or TOO_MANY_POOPS. The hourly timer
// wake beeps for this.
bool        petNeedsCare(const PetState& s);
const char* stageName(Stage stage);
const char* formName(Form form);
const char* actionName(Action a);
