#pragma once
#include <stdint.h>

// The pet model: plain C++ with no M5Unified, so it can be tested on the Mac.
// Milestone 3b has only the actions on the action bar. PetState and the rules come in M4.
enum class Action : uint8_t { Feed, Play, Clean, Sleep, Stats };
