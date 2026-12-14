#pragma once
#include <stdint.h>

// The pet model: plain C++ with no M5Unified, so it builds and is tested on the Mac
// (pio test -e native). See ARCHITECTURE.md section 8.

enum class Stage  : uint8_t { Egg, Baby, Child, Teen, Adult, Elder, Gone };
enum class Action : uint8_t { Feed, Snack, Play, Clean, Sleep, Wake, Medicine };

constexpr uint8_t PET_VERSION = 1;  // save format, for M5 migrations
constexpr uint8_t STAT_MAX = 100;   // every stat is 0..STAT_MAX, and 100 is good
constexpr uint8_t MAX_POOPS = 4;

struct PetState {
  uint8_t  version;
  Stage    stage;
  uint8_t  fullness;
  uint8_t  happiness;
  uint8_t  hygiene;
  uint8_t  energy;
  uint8_t  poops;           // 0..MAX_POOPS
  bool     asleep;
  bool     sick;
  uint16_t careMistakes;    // drives which adult it becomes (M7)
  uint32_t ageMinutes;
  uint32_t lastTickEpoch;   // Unix seconds, moved 60 s per ticked minute

  // Minute counters behind the fractional rates ("-1 every 4 min"). They are state,
  // so a tick split in two lands where one long tick does.
  uint8_t  statMinutes[4];  // fullness, happiness, hygiene, energy
  uint8_t  poopMinutes;     // awake minutes since the last poop
  uint8_t  neglectMinutes;  // minutes in a row with a stat at 0 or 3+ poops

  bool operator==(const PetState&) const = default;
};

PetState    petNew(uint32_t nowEpoch);
void        petTick(PetState& s, uint32_t minutes);  // time passes: `minutes` one-minute steps
bool        petApply(PetState& s, Action a);         // a player acts. false = not allowed now
const char* stageName(Stage stage);
const char* actionName(Action a);
