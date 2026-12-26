#include "save_mirror.h"
#include <string.h>

namespace {

constexpr size_t CRC_AT = MIRROR_RECORD - 4;
constexpr size_t SAVE_AT = 14;
static_assert(SAVE_AT + MIRROR_SAVE_MAX == CRC_AT, "the save fills the record up to its CRC");
static_assert(MIRROR_SECTORS == 2, "write() alternates between two sectors");

uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}

void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> 8 * i);
}

uint32_t slotAt(uint8_t sector, uint8_t slot) { return sector * SECTOR + slot * MIRROR_RECORD; }

bool isFree(const uint8_t (&r)[MIRROR_RECORD]) {
  for (uint8_t b : r)
    if (b != 0xFF) return false;
  return true;
}

// The record's seq and contents, or empty when it isn't a whole record.
std::optional<std::pair<uint32_t, Mirrored>> decode(const uint8_t (&r)[MIRROR_RECORD]) {
  if (get32(r) != MIRROR_MAGIC || crc32(r, CRC_AT) != get32(r + CRC_AT)) return std::nullopt;
  if (r[13] > MIRROR_SAVE_MAX || r[12] > 1) return std::nullopt;
  std::optional<Mirrored> m = mirrored(r + SAVE_AT, r[13], r[12] != 0, get32(r + 8));
  if (!m) return std::nullopt;
  return std::pair{get32(r + 4), *m};
}

}  // namespace

std::optional<Mirrored> mirrored(const uint8_t* save, size_t size, bool held, uint32_t floor) {
  if (size > MIRROR_SAVE_MAX) return std::nullopt;
  Mirrored m;
  m.size = static_cast<uint8_t>(size);
  if (size) memcpy(m.save.data(), save, size);
  m.held = held;
  m.floor = floor;
  return m;
}

std::optional<Mirrored> SaveMirror::load() {
  newest_.reset();
  seq_ = 0;
  uint8_t used[MIRROR_SECTORS] = {};  // each sector's slots up to its last one not free
  uint8_t newestSector = 0;
  for (uint8_t s = 0; s < MIRROR_SECTORS; ++s) {
    for (uint8_t i = 0; i < MIRROR_RECORDS; ++i) {
      uint8_t r[MIRROR_RECORD];
      const bool read = flash_.read(slotAt(s, i), r, sizeof r);
      if (read && isFree(r)) continue;
      used[s] = i + 1;  // a slot that can't be read is never written either
      if (!read) continue;
      const auto found = decode(r);
      if (found && (!newest_ || found->first > seq_)) {
        seq_ = found->first;
        newest_ = found->second;
        newestSector = s;
      }
    }
  }
  sector_ = newestSector;
  next_ = used[newestSector];
  return newest_;
}

bool SaveMirror::write(const Mirrored& m) {
  if (newest_ == m) return true;
  if (next_ >= MIRROR_RECORDS) {
    const uint8_t other = static_cast<uint8_t>(1 - sector_);
    if (!flash_.erase(other * SECTOR, SECTOR)) return false;
    sector_ = other;
    next_ = 0;
  }
  uint8_t r[MIRROR_RECORD];
  memset(r, 0xFF, sizeof r);
  put32(r, MIRROR_MAGIC);
  put32(r + 4, seq_ + 1);
  put32(r + 8, m.floor);
  r[12] = m.held;
  r[13] = m.size;
  memcpy(r + SAVE_AT, m.save.data(), m.size);
  put32(r + CRC_AT, crc32(r, CRC_AT));
  // The slot is used even if the write fails partway: the next record goes in the one after.
  if (!flash_.write(slotAt(sector_, next_++), r, sizeof r)) return false;
  ++seq_;
  newest_ = m;
  return true;
}

MirrorRestore mirrorRestore(const Mirrored& m, bool nvsHasPet, bool nvsHasOld, uint32_t nvsFloor) {
  const bool wiped = !nvsHasPet && !nvsHasOld && m.size > 0;
  return {wiped, wiped && m.held, wiped && m.floor > nvsFloor};
}
