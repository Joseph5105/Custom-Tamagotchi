#pragma once
#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include "messages.h"

// A copy of what NVS holds that a wipe must not lose: the pet's save, `held`, and `fwfloor`
// (ARCHITECTURE.md section 10). The Arduino core erases all of NVS before setup() when
// nvs_flash_init() finds no free page or a newer NVS format, so the copy lives outside NVS, in the
// last 8 KB of the core dump partition. Plain C++, so pio test -e native tests it. src/storage.cpp
// gives it the flash.
//
// Two sectors of 64-byte records, little-endian:
//   0 magic u32 | 4 seq u32 | 8 floor u32 | 12 held u8 | 13 size u8 | 14..59 save (0xFF past size) |
//   60 crc32 u32 of bytes 0..59
// Records are appended to a sector until it is full. Then the other sector is erased and the next
// record goes there, so the newest record is never in the sector being erased. A record cut off by a
// power loss fails its CRC, and the newest whole one counts. A slot is free while all 64 bytes are 0xFF.
constexpr size_t MIRROR_RECORD = 64;
constexpr size_t MIRROR_SAVE_MAX = 46;  // today's save is 33 B. A later version's fits up to 46
constexpr uint8_t MIRROR_SECTORS = 2;
constexpr uint8_t MIRROR_RECORDS = SECTOR / MIRROR_RECORD;  // 64 a sector
constexpr size_t MIRROR_BYTES = MIRROR_SECTORS * SECTOR;
constexpr uint32_t MIRROR_MAGIC = 0x5252494D;  // "MIRR"

struct Mirrored {
  uint8_t size = 0;  // the save's bytes, as NVS key "pet" holds them
  std::array<uint8_t, MIRROR_SAVE_MAX> save{};
  bool held = false;   // NVS key "held" is there
  uint32_t floor = 0;  // NVS key "fwfloor", 0 when missing
  bool operator==(const Mirrored&) const = default;
};
// A Mirrored from the save's bytes. Empty when they don't fit MIRROR_SAVE_MAX.
std::optional<Mirrored> mirrored(const uint8_t* save, size_t size, bool held, uint32_t floor);

class SaveMirror {
 public:
  explicit SaveMirror(NoteFlash& flash) : flash_(flash) {}  // flash's 0 is the first sector's first byte
  // Reads every record. The newest whole one, empty when there is none.
  std::optional<Mirrored> load();
  // Appends m, unless it is the newest record already. Call load() first.
  bool write(const Mirrored& m);
  uint32_t seq() const { return seq_; }  // the newest record's, 0 for none

 private:
  NoteFlash& flash_;
  std::optional<Mirrored> newest_;
  uint32_t seq_ = 0;
  uint8_t sector_ = 0;  // the sector the next record goes in
  uint8_t next_ = 0;    // its slot there, MIRROR_RECORDS when the sector is full
};

// What boot writes back into NVS from the newest record. Only after a wipe: NVS has neither "pet" nor
// "petold". A New egg is in the mirror once it is saved, so this brings back the egg, not the pet
// before it. With "pet" there, nothing comes back, so a copy of NVS written back by USB keeps its
// own pet and floor. The pet is written last, so a reset partway restores it all again.
struct MirrorRestore {
  bool pet;    // write the save as "pet"
  bool held;   // write "held"
  bool floor;  // write "fwfloor": the mirror's is higher
};
MirrorRestore mirrorRestore(const Mirrored& m, bool nvsHasPet, bool nvsHasOld, uint32_t nvsFloor);
