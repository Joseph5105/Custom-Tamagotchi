#pragma once
#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include "pet.h"

// The pet's save blob, NVS key tama/pet (ARCHITECTURE.md section 10). Plain C++, so it is
// tested on the Mac. Layout: the magic "TAMA", every PetState field in order (version first,
// little-endian), then a CRC-16 of everything before it.
constexpr size_t SAVE_SIZE = 31;
using SaveBlob = std::array<uint8_t, SAVE_SIZE>;

SaveBlob                encodeSave(const PetState& s);
std::optional<PetState> decodeSave(const uint8_t* data, size_t size);  // empty: no usable save
uint16_t                crc16(const uint8_t* data, size_t size);       // CRC-16/CCITT-FALSE
