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
