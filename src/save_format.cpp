#include "save_format.h"
#include <algorithm>
#include <type_traits>

namespace {

constexpr uint8_t MAGIC[4] = {'T', 'A', 'M', 'A'};

// Every saved field, in blob order, as `version` lays them out. `field(value, bytes)` reads or
// writes one little-endian value. encodeSave writes PET_VERSION. decodeSave also reads 1.
template <class Pet, class Field>
constexpr void eachField(Pet& s, uint8_t version, Field&& field) {
  field(s.version, 1);
  field(s.stage, 1);
  if (version >= 2) field(s.form, 1);
  field(s.fullness, 1);
  field(s.happiness, 1);
  field(s.hygiene, 1);
  field(s.energy, 1);
  field(s.poops, 1);
  field(s.asleep, 1);
  field(s.sick, 1);
  field(s.careMistakes, 2);
  field(s.ageMinutes, 4);
  field(s.lastTickEpoch, 4);
  for (auto& m : s.statMinutes) field(m, 1);
  field(s.poopMinutes, 1);
  field(s.neglectMinutes, version >= 2 ? 2 : 1);  // version 1 only counted to 15
}

constexpr size_t blobSize(uint8_t version) {
  size_t n = sizeof(MAGIC) + 2;  // and the CRC
  PetState s{};
  eachField(s, version, [&n](const auto&, size_t bytes) { n += bytes; });
  return n;
}
static_assert(blobSize(PET_VERSION) == SAVE_SIZE && blobSize(1) == SAVE_V1_SIZE,
              "the sizes match the field list");
static_assert(sizeof(PetState::careMistakes) == 2 && sizeof(PetState::ageMinutes) == 4 &&
              sizeof(PetState::lastTickEpoch) == 4 && sizeof(PetState::neglectMinutes) == 2,
              "every field fits its bytes");

// A version 1 pet takes the form its stage starts in. No version 1 pet was ever an Adult.
constexpr Form V1_FORM[] = {Form::Egg, Form::Baby, Form::Child, Form::Teen, Form::Tabby,
                            Form::Elder};  // in Stage order

// The stage byte M7's first build saved for a pet that had died (Gone)
constexpr uint8_t GONE = 6;

}  // namespace

uint16_t crc16(const uint8_t* data, size_t size) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < size; i++) {
    crc ^= data[i] << 8;
    for (int bit = 0; bit < 8; bit++) crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}

SaveBlob encodeSave(const PetState& s) {
  SaveBlob blob{};
  size_t at = 0;
  for (uint8_t b : MAGIC) blob[at++] = b;
  eachField(s, PET_VERSION, [&](const auto& v, size_t bytes) {
    uint32_t bits = static_cast<uint32_t>(v);
    for (size_t i = 0; i < bytes; i++) blob[at++] = bits >> (8 * i);
  });
  uint16_t crc = crc16(blob.data(), at);
  blob[at] = crc;
  blob[at + 1] = crc >> 8;
  return blob;
}

std::optional<PetState> decodeSave(const uint8_t* data, size_t size) {
  const uint8_t version = size == SAVE_SIZE ? PET_VERSION : size == SAVE_V1_SIZE ? 1 : 0;
  if (!version) return std::nullopt;
  for (size_t i = 0; i < sizeof(MAGIC); i++) {
    if (data[i] != MAGIC[i]) return std::nullopt;
  }
  const size_t crcAt = size - 2;
  if (crc16(data, crcAt) != (data[crcAt] | data[crcAt + 1] << 8)) return std::nullopt;
  if (data[sizeof(MAGIC)] != version) return std::nullopt;  // the version byte comes first

  PetState s{};
  size_t at = sizeof(MAGIC);
  eachField(s, version, [&](auto& v, size_t bytes) {
    uint32_t bits = 0;
    for (size_t i = 0; i < bytes; i++) bits |= uint32_t(data[at++]) << (8 * i);
    v = static_cast<std::remove_reference_t<decltype(v)>>(bits);
  });
  s.version = PET_VERSION;
  // Only a firmware bug could save these out of range, but the screens draw by them.
  for (uint8_t* stat : {&s.fullness, &s.happiness, &s.hygiene, &s.energy}) *stat = std::min(*stat, STAT_MAX);
  s.poops = std::min(s.poops, MAX_POOPS);
  if (static_cast<uint8_t>(s.stage) == GONE) {
    s.stage = Stage::Egg;
    s.form = Form::Egg;
    petGrowUp(s);
    return s;
  }
  if (s.stage > Stage::Elder) return std::nullopt;
  if (version == 1) s.form = V1_FORM[static_cast<uint8_t>(s.stage)];
  if (s.form > Form::Elder) return std::nullopt;
  return s;
}

SaveChoice chooseSave(const uint8_t* old, size_t oldSize, const uint8_t* cur, size_t curSize) {
  if (std::optional<PetState> pet = decodeSave(old, oldSize)) return {pet, true, false};
  std::optional<PetState> pet = decodeSave(cur, curSize);
  return {pet, false, !pet && curSize > 0 && !old};
}
