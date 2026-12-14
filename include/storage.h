#pragma once
#include <stdint.h>
#include <optional>
#include "pet.h"

// Everything kept in flash, in NVS namespace "tama" (ARCHITECTURE.md section 10).
// storage reads and writes. main and the screens decide when.

void loadSettings();  // brightness and volume, keys "bright" and "volume" (defaults if not saved)
void saveSettings();

enum class SaveResult : uint8_t { Unchanged, Written, Failed };

std::optional<PetState> loadPet();          // empty: no save, or one that is damaged or unknown
SaveResult              savePet(const PetState& s);  // key "pet". Writes only when it changed
