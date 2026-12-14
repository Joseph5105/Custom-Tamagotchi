#include "save_format.h"
#include <type_traits>

namespace {

constexpr uint8_t MAGIC[4] = {'T', 'A', 'M', 'A'};
constexpr size_t CRC_AT = SAVE_SIZE - 2;

// Every saved field, in blob order. encodeSave and decodeSave walk this one list.
template <class Pet, class Field>
constexpr void eachField(Pet& s, Field field) {
  field(s.version);
  field(s.stage);
  field(s.fullness);
  field(s.happiness);
  field(s.hygiene);
  field(s.energy);
  field(s.poops);
  field(s.asleep);
  field(s.sick);
  field(s.careMistakes);
  field(s.ageMinutes);
  field(s.lastTickEpoch);
  for (auto& m : s.statMinutes) field(m);
  field(s.poopMinutes);
  field(s.neglectMinutes);
}

constexpr size_t fieldBytes() {
  size_t n = 0;
  PetState s{};
  eachField(s, [&n](const auto& v) { n += sizeof(v); });
  return n;
}
static_assert(sizeof(MAGIC) + fieldBytes() + 2 == SAVE_SIZE, "SAVE_SIZE matches the field list");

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
  eachField(s, [&](const auto& v) {
    uint32_t bits = static_cast<uint32_t>(v);
    for (size_t i = 0; i < sizeof(v); i++) blob[at++] = bits >> (8 * i);
  });
  uint16_t crc = crc16(blob.data(), CRC_AT);
  blob[CRC_AT] = crc;
  blob[CRC_AT + 1] = crc >> 8;
  return blob;
}

std::optional<PetState> decodeSave(const uint8_t* data, size_t size) {
  if (size != SAVE_SIZE) return std::nullopt;
  for (size_t i = 0; i < sizeof(MAGIC); i++) {
    if (data[i] != MAGIC[i]) return std::nullopt;
  }
  if (crc16(data, CRC_AT) != (data[CRC_AT] | data[CRC_AT + 1] << 8)) return std::nullopt;
  if (data[sizeof(MAGIC)] != PET_VERSION) return std::nullopt;  // the version byte comes first

  PetState s{};
  size_t at = sizeof(MAGIC);
  eachField(s, [&](auto& v) {
    uint32_t bits = 0;
    for (size_t i = 0; i < sizeof(v); i++) bits |= uint32_t(data[at++]) << (8 * i);
    v = static_cast<std::remove_reference_t<decltype(v)>>(bits);
  });
  return s;
}
