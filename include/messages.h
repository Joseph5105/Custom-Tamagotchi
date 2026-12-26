#pragma once
#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <variant>

// Notes and voice messages from the phone (ARCHITECTURE.md section 17): the chunk parsers, the
// reassembly, the note slots in the first 64 KB of the spiffs partition, and the voice in the second.
// Plain C++ with no M5 or Arduino include, so pio test -e native tests it. src/note_store.cpp and
// src/voice_store.cpp give them the partition on the Stick.

// One MQTT message on tama/<id>/msg: a 12-byte header, little-endian, then the chunk's bytes.
//   0 kind u8 | 1 count u8 | 2 index u16 | 4 id u32 | 8 crc32 u32
// id is never 0, since the state's `read`, `voice` and `heard` use 0 for none: 13c's page starts
// note ids at 1, and 15b's draws a voice's at random. crc32 is the IEEE CRC-32 (zlib's) of the whole
// message, the same in every chunk. Every chunk but the last carries CHUNK_DATA_MAX bytes, and the
// last the rest.
constexpr size_t CHUNK_HEADER = 12;
constexpr size_t CHUNK_DATA_MAX = 1024;
constexpr size_t CHUNK_MAX = CHUNK_HEADER + CHUNK_DATA_MAX;

enum class MsgKind : uint8_t { Note = 1, Voice = 2 };

// A note: a 127 x 96 picture, 8-bit indexed. 256 colors in RGB565 (512 B), then a byte per pixel.
constexpr size_t NOTE_W = 127, NOTE_H = 96;
constexpr size_t NOTE_BYTES = 256 * 2 + NOTE_W * NOTE_H;  // 12,704
constexpr uint8_t NOTE_CHUNKS = (NOTE_BYTES + CHUNK_DATA_MAX - 1) / CHUNK_DATA_MAX;  // 13

uint32_t crc32(const uint8_t* bytes, size_t n, uint32_t crc = 0);  // zlib's: crc32(b, n, crc32(a, m)) chains

struct MsgChunk {
  MsgKind kind;
  uint8_t count;
  uint16_t index;
  uint32_t id;
  uint32_t crc;
  const uint8_t* data;  // inside the bytes parsed
  size_t size;
};

// What became of a chunk. Every refusal leaves the flash as it was.
enum class Took : uint8_t {
  Stored,       // written into its slot, with more to come
  Complete,     // the last one missing, and the CRC read back from flash matched: the note is kept
  Duplicate,    // a chunk already written, or one of a note already kept
  TooShort,     // under CHUNK_HEADER bytes
  TooLong,      // over CHUNK_MAX bytes
  BadKind,      // not the kind the parser takes
  BadCount,     // a note's not NOTE_CHUNKS, a voice's 0 or over VOICE_CHUNKS_MAX, or not its clip's
  BadIndex,     // not under count
  BadSize,      // not the size its index must have
  BadId,        // id 0
  Orphan,       // a chunk of a note whose chunk 0 hasn't come: it can never complete, so it erases nothing
  Conflict,     // the id of a note in progress, with another CRC
  BadCrc,       // every chunk in, and the CRC differs: dropped, and its slot stays free
  FlashFailed,  // the partition refused an erase, a write or a read: the note in progress is dropped
  Throttled,    // a chunk 0 over the start limit (START_BURST, START_EVERY_MS): refused before any erase
  BadClip,      // a voice's chunk 0 that doesn't start with a clip's header, or a clip over VOICE_CLIP_MAX
};
const char* tookName(Took t);  // "stored", "complete", "duplicate", "too short", ...

// One chunk of a note on its own: the header and its size. TooShort to BadId, or the chunk.
std::variant<MsgChunk, Took> parseChunk(const uint8_t* bytes, size_t n);

// Chunk `index` of a message of `n` bytes, header and all, into `out` (CHUNK_MAX bytes). Returns its
// size. The test hook's v sends a voice through it, as the page would.
size_t msgChunk(MsgKind kind, const uint8_t* bytes, size_t n, uint32_t id, uint16_t index, uint8_t* out);

// The notes' part of the spiffs partition. NOR flash: an erase sets whole 4 KB sectors to 0xFF,
// and a write can only clear bits.
constexpr size_t SECTOR = 4096;
constexpr uint8_t SLOTS = 4;
constexpr size_t SLOT_BYTES = 16 * 1024;
constexpr size_t NOTES_BYTES = SLOTS * SLOT_BYTES;  // 64 KB. The voice takes the next 64 KB
// At most 3 notes are kept, so a note always comes into a slot that holds none. The oldest goes
// only when a new note completes, so a note cut off or refused costs no kept note. A note needs 4
// sectors, and the 64 KB holds 16, so there is no room for a 4th kept note beside a slot to come into.
constexpr uint8_t KEPT = SLOTS - 1;
class NoteFlash {
 public:
  virtual bool read(uint32_t at, void* out, size_t n) = 0;
  virtual bool write(uint32_t at, const void* in, size_t n) = 0;
  virtual bool erase(uint32_t at, size_t n) = 0;  // at and n are whole sectors

 protected:
  ~NoteFlash() = default;
};

// A slot: a 32-byte header, then the note's bytes. Little-endian.
//   0 magic u32 | 4 seq u32 | 8 id u32 | 12 crc u32 | 16 length u32 | 20 at u32 | 24 kind u8 |
//   25 read u8 | 26..31 0xFF
// magic is written last, on its own, once every other byte of the slot is in, so a slot cut off
// at any point reads as free. seq counts kept notes, so the lowest is the oldest. read is 0xFF
// until the note is read, then 0x00, a write that only clears bits. at is the Stick's clock when
// the note came in. A kept note that goes has its magic cleared to 0, a write with no erase.
constexpr size_t SLOT_HEADER = 32;
constexpr uint32_t NOTE_MAGIC = 0x45544F4E;  // "NOTE"
static_assert(SLOT_HEADER + NOTE_BYTES <= SLOT_BYTES, "a note fits its slot");

// A note coming in is dropped once no chunk of it has come for this long. The page publishes its 13
// chunks back to back, so a whole note takes a second or two. The gap that matters is a lost link:
// the broker holds the rest of the note for the persistent session, and net reconnects 15 s later,
// then 30 s after that, each try taking up to 9 s (3 s each for TCP, TLS, and CONNACK). 120 s
// covers both tries, and a note whose sender is gone frees its slot within two minutes.
constexpr uint32_t NOTE_IDLE_MS = 120000;

// Each note started costs up to one erase of each of its slot's 4 sectors, and a sector lasts about
// 100,000. So at most 4 notes start at once, then 1 every 5 minutes: 12 an hour, at most 16 in any
// hour. A flood of chunk 0s on USB then takes over 8,000 hours to wear a sector out, not 3. The
// giver writes each note by hand, so 4 at once and one every 5 minutes after is more than he sends.
// The limit is in RAM, so a reset or a deep sleep fills it again: a timer wake comes once an hour,
// which adds at most 4 starts an hour on battery.
constexpr uint8_t START_BURST = 4;
constexpr uint32_t START_EVERY_MS = 5 * 60 * 1000;

// The start limit: START_BURST starts at once, then one more every START_EVERY_MS. It lives in RAM,
// so a reset or a deep sleep fills it again. Notes and the voice each keep their own.
class StartLimit {
 public:
  bool take(uint32_t ms);  // uses one start, if one is left

 private:
  uint8_t starts_ = START_BURST;  // starts left
  uint32_t fromMs_ = 0;           // the ms the next start is counted from
};

// The slots and the notes coming in. One writer: net's MQTT callback and main, both in the loop.
class Notes {
 public:
  // Notes coming in at once, one per slot that holds no note. A note that finds none drops the least
  // heard.
  static constexpr uint8_t ASSEMBLIES = 2;

  explicit Notes(NoteFlash& flash) : flash_(flash) {}
  // Reads each slot. A slot is kept only when its header is whole and its bytes match its CRC. A 4th
  // kept note, from a power cut as a note completed, drops the oldest.
  void load();
  // A chunk from tama/<id>/msg. `at`: the Stick's clock, kept with a note that completes. `ms`: a
  // millisecond count (millis()), which drops notes idle for NOTE_IDLE_MS first.
  // A note starts at its chunk 0, within the start limit, and the rest come in any order. It takes
  // the next slot in turn that holds no note and that no other note is coming into. When it
  // completes with KEPT notes already kept, the oldest goes.
  Took take(const uint8_t* bytes, size_t n, uint32_t at, uint32_t ms);
  uint8_t kept() const;
  uint8_t unread() const;
  // The newest read note's id, 0 when none is read. Only the newest: after reading notes 3 then 2,
  // it stays 3, so 13c's page shows "Read" on every note up to it, not on each one by itself.
  uint32_t readId() const;
  bool assembling(uint32_t ms) const;  // a note has chunks in, some still missing, and isn't idle
  bool readNewest();        // marks the newest unread note read. False when none is, or the write failed

 private:
  struct Slot {
    bool kept;
    bool read;
    uint32_t seq;
    uint32_t id;
    uint32_t crc;
  };
  struct Assembly {
    bool active;
    uint8_t slot;
    uint32_t id;
    uint32_t crc;
    uint32_t got;      // bit i: chunk i is written
    uint8_t erased;    // bit s: the slot's sector s is erased for this note
    uint32_t heardAt;  // take()'s count when a chunk last came, to find the least heard
    uint32_t heardMs;  // take()'s ms then, to drop it when idle
  };
  static_assert(NOTE_CHUNKS <= 32, "Assembly::got holds a bit per chunk");
  static_assert(SLOT_BYTES / SECTOR <= 8, "Assembly::erased holds a bit per sector");

  void dropOldest();

  NoteFlash& flash_;
  Slot slots_[SLOTS]{};
  Assembly assemblies_[ASSEMBLIES]{};
  uint32_t takes_ = 0;
  uint8_t next_ = 0;                 // the slot to try first for the next note
  StartLimit starts_;
};

// A voice message (milestone 15b): a clip (include/adpcm.h) sent as chunks of kind 2, CHUNK_DATA_MAX
// bytes in every chunk but the last, which carries the rest. Chunk 0's bytes start with the clip's own
// header, so chunk 0 gives the clip's length, and with it the count and the last chunk's size.
constexpr size_t VOICE_BYTES = 64 * 1024;                     // the spiffs partition's second 64 KB
constexpr uint8_t VOICE_SECTORS = VOICE_BYTES / SECTOR;       // 16
constexpr size_t VOICE_CLIP_MAX = VOICE_BYTES - SLOT_HEADER;  // 65,504 B: 10.77 s at 12 kHz
constexpr uint8_t VOICE_CHUNKS_MAX = (VOICE_CLIP_MAX + CHUNK_DATA_MAX - 1) / CHUNK_DATA_MAX;  // 64
constexpr uint32_t VOICE_MAGIC = 0x43494F56;                  // "VOIC"
// A voice's chunks come back to back, 64 at most. A check-in (main) stays awake past its note window
// while each comes within this of the last, up to its hard cap.
constexpr uint32_t VOICE_FLOW_MS = 5000;

// One chunk of a voice on its own. TooShort, TooLong, BadKind, BadCount (0 or over VOICE_CHUNKS_MAX),
// BadIndex, BadSize (a chunk but the last short of CHUNK_DATA_MAX, or an empty last one), BadId, or
// the chunk. Voices::take() checks the count and the last chunk's size against the clip.
std::variant<MsgChunk, Took> parseVoiceChunk(const uint8_t* bytes, size_t n);

// The voice region holds one kept voice and one coming in. Each voice lies at one end of the region,
// its slot header (as a note's: 32 bytes, VOICE_MAGIC, kind 2, `read` for heard) in its first
// sector, then the clip. A new voice goes at the other end from the kept one: the top when the kept
// one starts at sector 0, else the bottom. So two voices that fit side by side (5.4 s each at 12 kHz)
// never touch, and the kept one goes only when the new one completes, the new header written first and
// magic last, as a note's. A new voice too long to fit beside the kept one reaches into its sectors:
// the kept one goes at the first erase that reaches it, never before. One writer, in the loop.
class Voices {
 public:
  explicit Voices(NoteFlash& flash) : flash_(flash) {}  // flash's 0 is the voice region's first byte
  // Reads the header at each sector's start where a voice can begin: sector 0, or where it would end
  // at the last sector, skipping the sectors inside a voice found. A voice is kept only when its
  // header is whole and its bytes match its CRC. Two kept, from a power cut as a voice completed: the
  // newer stays.
  void load();
  // A chunk from tama/<id>/msg of kind 2. `at` and `ms` as for Notes::take(). A voice starts at its
  // chunk 0, within the start limit, and the rest come in any order. A chunk 0 with another id drops
  // the voice coming in.
  Took take(const uint8_t* bytes, size_t n, uint32_t at, uint32_t ms);
  uint32_t keptId() const;   // the kept voice's id, 0 for none
  uint32_t heardId() const;  // the kept voice's id once she listened to it, else 0
  bool assembling(uint32_t ms) const;  // a voice has chunks in, some missing, and isn't idle (NOTE_IDLE_MS)
  bool flowing(uint32_t ms) const;     // one has, and its last chunk came under VOICE_FLOW_MS ago
  bool markHeard();  // marks the kept voice heard. False when none is kept or the write failed

  struct Where {
    uint32_t at;      // the clip's first byte in the region
    uint32_t length;  // the clip's bytes
  };
  std::optional<Where> kept() const;

 private:
  struct Kept {
    bool on;
    bool heard;
    uint8_t first, sectors;  // the sectors it lies in
    uint32_t seq, id, crc, length;
  };
  struct Assembly {
    bool active;
    uint8_t first, count;
    uint32_t id, crc, length;
    uint64_t got;      // bit i: chunk i is written
    uint16_t erased;   // bit s: the region's sector s is erased for this voice
    uint32_t heardMs;  // take()'s ms when a chunk last came
  };
  static_assert(VOICE_CHUNKS_MAX <= 64, "Assembly::got holds a bit per chunk");
  static_assert(VOICE_SECTORS <= 16, "Assembly::erased holds a bit per sector");

  bool eraseSector(uint8_t sector);  // drops the kept voice first if it lies there
  void dropKept();

  NoteFlash& flash_;
  Kept kept_{};
  Assembly a_{};
  uint32_t seq_ = 0;  // the highest seq in flash
  StartLimit starts_;
};

// On the Stick (src/note_store.cpp): one Notes on the spiffs partition, which must start at
// 0x3D0000 (min_spiffs.csv), so nothing else in flash is ever written. Each call logs to serial.
void notesBegin();                                 // finds the partition and loads. Off if it isn't there
Took notesTake(const uint8_t* bytes, size_t n);    // with clockNow(), and the time the flash took
uint8_t notesUnread();
uint32_t notesReadId();
bool notesAssembling();
bool notesReadNewest();

// On the Stick (src/voice_store.cpp): one Voices on the spiffs partition's second 64 KB, mapped into
// memory so the kept clip plays straight from flash. Each call logs to serial.
void voicesBegin();                               // finds the partition, loads, and maps it. Off if it can't
Took voicesTake(const uint8_t* bytes, size_t n);  // with clockNow(), and the time the flash took
uint32_t voicesKept();     // Voices::keptId()
uint32_t voicesHeard();    // Voices::heardId()
bool voicesWaiting();      // a voice is kept, and she hasn't listened to it
bool voicesAssembling();
bool voicesFlowing();
// Plays the kept voice through voicePlay() and marks it heard. False, with a Voice: line, when none
// is kept, its bytes don't match its CRC, or voicePlay() refuses it.
bool voicesListen();
