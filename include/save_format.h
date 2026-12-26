#pragma once
#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include "pet.h"

// The pet's save blob, NVS key tama/pet (ARCHITECTURE.md section 10). Plain C++, so it is
// tested on the Mac. Layout: the magic "TAMA", every PetState field in order (version first,
// little-endian), then a CRC-16 of everything before it.
constexpr size_t SAVE_SIZE = 33;     // version 2 (M7 on)
constexpr size_t SAVE_V1_SIZE = 31;  // version 1 (M5, M6): no form, a 1-byte neglectMinutes
using SaveBlob = std::array<uint8_t, SAVE_SIZE>;

SaveBlob                encodeSave(const PetState& s);
// Empty: no usable save. A version 1 save loads as version 2, in the form its stage starts in.
// A pet saved as Gone loads alive, at the stage and form its age and care mistakes reach.
std::optional<PetState> decodeSave(const uint8_t* data, size_t size);
uint16_t                crc16(const uint8_t* data, size_t size);  // CRC-16/CCITT-FALSE

// What boot does with the two pet keys: "pet", and "petold", which keeps a save that an earlier
// boot couldn't read, such as a newer firmware's before a rollback. Each key is its bytes, or
// nullptr and 0 when it is missing.
struct SaveChoice {
  std::optional<PetState> pet;  // the pet to load. Empty: a new egg
  bool restore;                 // pet came from petold: write it as "pet", then remove petold
  bool keep;                    // "pet" holds a save this firmware can't read, and petold is free:
                                // copy its bytes there before the new egg is written
};
SaveChoice chooseSave(const uint8_t* old, size_t oldSize, const uint8_t* cur, size_t curSize);
