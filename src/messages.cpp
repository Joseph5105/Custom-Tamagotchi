#include "messages.h"
#include <string.h>
#include "adpcm.h"

namespace {

constexpr size_t LAST_CHUNK_DATA = NOTE_BYTES - (NOTE_CHUNKS - 1) * CHUNK_DATA_MAX;  // 416
constexpr uint32_t ALL_CHUNKS = (1u << NOTE_CHUNKS) - 1;
constexpr size_t READ_AT = 25;  // the slot header's read byte
static_assert(KEPT < SLOTS, "a new note always finds a slot that holds no note");

uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}

void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> 8 * i);
}

uint32_t slotAt(uint8_t slot) { return static_cast<uint32_t>(slot) * SLOT_BYTES; }

// The CRC of n bytes from `at`, read back from flash a piece at a time: the Stick has no 12 KB, let
// alone 64 KB, to spare.
bool flashCrc(NoteFlash& flash, uint32_t at, size_t n, uint32_t& crc) {
  uint8_t piece[256];
  crc = 0;
  for (size_t off = 0; off < n; off += sizeof piece) {
    const size_t k = n - off < sizeof piece ? n - off : sizeof piece;
    if (!flash.read(at + off, piece, k)) return false;
    crc = crc32(piece, k, crc);
  }
  return true;
}

bool slotCrc(NoteFlash& flash, uint8_t slot, uint32_t& crc) {
  return flashCrc(flash, slotAt(slot) + SLOT_HEADER, NOTE_BYTES, crc);
}

// A slot's header, as messages.h lays it out, written with magic last and on its own, so a slot cut
// off before it reads as free.
bool writeHeader(NoteFlash& flash, uint32_t at, uint32_t magic, uint32_t seq, uint32_t id, uint32_t crc,
                 uint32_t length, uint32_t when, MsgKind kind) {
  uint8_t h[SLOT_HEADER];
  memset(h, 0xFF, sizeof h);
  put32(h, magic);
  put32(h + 4, seq);
  put32(h + 8, id);
  put32(h + 12, crc);
  put32(h + 16, length);
  put32(h + 20, when);
  h[24] = static_cast<uint8_t>(kind);
  return flash.write(at + 4, h + 4, SLOT_HEADER - 4) && flash.write(at, h, 4);
}

// What every kind's chunk shares: a header, and at most CHUNK_MAX bytes in all.
std::variant<MsgChunk, Took> chunkHeader(const uint8_t* bytes, size_t n) {
  if (n < CHUNK_HEADER) return Took::TooShort;
  if (n > CHUNK_MAX) return Took::TooLong;
  return MsgChunk{static_cast<MsgKind>(bytes[0]), bytes[1], get16(bytes + 2), get32(bytes + 4), get32(bytes + 8),
                  bytes + CHUNK_HEADER, n - CHUNK_HEADER};
}

uint8_t voiceChunks(uint64_t length) { return static_cast<uint8_t>((length + CHUNK_DATA_MAX - 1) / CHUNK_DATA_MAX); }

size_t voiceChunkSize(uint64_t length, uint16_t index) {
  return index + 1 < voiceChunks(length) ? CHUNK_DATA_MAX : static_cast<size_t>(length - index * CHUNK_DATA_MAX);
}

uint8_t voiceSectors(uint64_t length) { return static_cast<uint8_t>((SLOT_HEADER + length + SECTOR - 1) / SECTOR); }

}  // namespace

uint32_t crc32(const uint8_t* bytes, size_t n, uint32_t crc) {
  crc = ~crc;
  for (size_t i = 0; i < n; ++i) {
    crc ^= bytes[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
  }
  return ~crc;
}

const char* tookName(Took t) {
  switch (t) {
    case Took::Stored:      return "stored";
    case Took::Complete:    return "complete";
    case Took::Duplicate:   return "duplicate";
    case Took::TooShort:    return "too short";
    case Took::TooLong:     return "too long";
    case Took::BadKind:     return "bad kind";
    case Took::BadCount:    return "bad count";
    case Took::BadIndex:    return "bad index";
    case Took::BadSize:     return "bad size";
    case Took::BadId:       return "bad id";
    case Took::Orphan:      return "orphan";
    case Took::Conflict:    return "conflict";
    case Took::BadCrc:      return "bad crc";
    case Took::FlashFailed: return "flash failed";
    case Took::Throttled:   return "throttled";
    case Took::BadClip:     return "bad clip";
  }
  return "?";
}

std::variant<MsgChunk, Took> parseChunk(const uint8_t* bytes, size_t n) {
  const std::variant<MsgChunk, Took> header = chunkHeader(bytes, n);
  if (const Took* refused = std::get_if<Took>(&header)) return *refused;
  const MsgChunk& c = std::get<MsgChunk>(header);
  if (c.kind != MsgKind::Note) return Took::BadKind;
  if (c.count != NOTE_CHUNKS) return Took::BadCount;
  if (c.index >= c.count) return Took::BadIndex;
  if (c.size != (c.index + 1 < NOTE_CHUNKS ? CHUNK_DATA_MAX : LAST_CHUNK_DATA)) return Took::BadSize;
  if (c.id == 0) return Took::BadId;
  return c;
}

std::variant<MsgChunk, Took> parseVoiceChunk(const uint8_t* bytes, size_t n) {
  const std::variant<MsgChunk, Took> header = chunkHeader(bytes, n);
  if (const Took* refused = std::get_if<Took>(&header)) return *refused;
  const MsgChunk& c = std::get<MsgChunk>(header);
  if (c.kind != MsgKind::Voice) return Took::BadKind;
  if (c.count == 0 || c.count > VOICE_CHUNKS_MAX) return Took::BadCount;
  if (c.index >= c.count) return Took::BadIndex;
  if (c.index + 1 < c.count ? c.size != CHUNK_DATA_MAX : c.size == 0) return Took::BadSize;
  if (c.id == 0) return Took::BadId;
  return c;
}

size_t msgChunk(MsgKind kind, const uint8_t* bytes, size_t n, uint32_t id, uint16_t index, uint8_t* out) {
  const size_t from = static_cast<size_t>(index) * CHUNK_DATA_MAX;
  const size_t size = n - from < CHUNK_DATA_MAX ? n - from : CHUNK_DATA_MAX;
  const uint8_t header[CHUNK_HEADER] = {static_cast<uint8_t>(kind), static_cast<uint8_t>((n + CHUNK_DATA_MAX - 1) / CHUNK_DATA_MAX),
                                        static_cast<uint8_t>(index), static_cast<uint8_t>(index >> 8)};
  memcpy(out, header, CHUNK_HEADER);
  put32(out + 4, id);
  put32(out + 8, crc32(bytes, n));
  memcpy(out + CHUNK_HEADER, bytes + from, size);
  return CHUNK_HEADER + size;
}

void Notes::load() {
  for (uint8_t i = 0; i < SLOTS; ++i) {
    slots_[i] = Slot{};
    uint8_t h[SLOT_HEADER];
    if (!flash_.read(slotAt(i), h, sizeof h)) continue;
    if (get32(h) != NOTE_MAGIC || h[24] != static_cast<uint8_t>(MsgKind::Note) || get32(h + 16) != NOTE_BYTES) {
      continue;
    }
    uint32_t crc;
    if (!slotCrc(flash_, i, crc) || crc != get32(h + 12)) continue;
    slots_[i] = Slot{true, h[READ_AT] != 0xFF, get32(h + 4), get32(h + 8), crc};
  }
  if (kept() > KEPT) dropOldest();
}

// A start comes back every START_EVERY_MS, up to START_BURST. ms - fromMs_ is wrap-safe. A gap of
// over 49 days with the limit not full counts short, so a message then may wait up to 5 minutes.
bool StartLimit::take(uint32_t ms) {
  const uint32_t back = (ms - fromMs_) / START_EVERY_MS;
  if (back >= static_cast<uint32_t>(START_BURST - starts_)) {
    starts_ = START_BURST;
    fromMs_ = ms;
  } else {
    starts_ += static_cast<uint8_t>(back);
    fromMs_ += back * START_EVERY_MS;
  }
  if (starts_ == 0) return false;
  --starts_;
  return true;
}

void Notes::dropOldest() {
  uint8_t oldest = SLOTS;
  for (uint8_t i = 0; i < SLOTS; ++i) {
    if (slots_[i].kept && (oldest == SLOTS || slots_[i].seq < slots_[oldest].seq)) oldest = i;
  }
  // If the write fails, flash keeps a 4th note, and load() drops it again at the next boot.
  const uint8_t zero[4] = {};
  flash_.write(slotAt(oldest), zero, sizeof zero);
  slots_[oldest].kept = false;
}

Took Notes::take(const uint8_t* bytes, size_t n, uint32_t at, uint32_t ms) {
  const std::variant<MsgChunk, Took> parsed = parseChunk(bytes, n);
  if (const Took* refused = std::get_if<Took>(&parsed)) return *refused;
  for (Assembly& x : assemblies_) {
    if (ms - x.heardMs >= NOTE_IDLE_MS) x.active = false;
  }
  const MsgChunk& c = std::get<MsgChunk>(parsed);
  const uint32_t bit = 1u << c.index;

  // A redelivery of a kept note must not start it again: that would erase it.
  for (const Slot& s : slots_) {
    if (s.kept && s.id == c.id && s.crc == c.crc) return Took::Duplicate;
  }

  Assembly* a = nullptr;
  for (Assembly& x : assemblies_) {
    if (x.active && x.id == c.id) a = &x;
  }
  if (a != nullptr) {
    if (a->crc != c.crc) return Took::Conflict;
    a->heardAt = ++takes_;
    a->heardMs = ms;
    if (a->got & bit) return Took::Duplicate;
  } else {
    // Only chunk 0 starts a note. The broker sends a note's chunks in order, so a later chunk with
    // no note going is one the broker sent again after a reset, of a note whose start is gone.
    if (c.index != 0) return Took::Orphan;
    if (!starts_.take(ms)) return Took::Throttled;
    // The next slot in turn that holds no note and no other note is coming into, so the erases
    // spread over all four. A free assembly takes it, else the least heard one gives way.
    uint8_t slot = SLOTS;
    for (uint8_t k = 0; k < SLOTS && slot == SLOTS; ++k) {
      const uint8_t i = (next_ + k) % SLOTS;
      bool targeted = false;
      for (const Assembly& x : assemblies_) targeted |= x.active && x.slot == i;
      if (!slots_[i].kept && !targeted) slot = i;
    }
    if (slot != SLOTS) {
      for (Assembly& x : assemblies_) {
        if (!x.active) {
          a = &x;
          break;
        }
      }
    }
    if (a == nullptr) {
      // Every slot with no note has one coming in (or no assembly is free): the least heard gives way.
      for (Assembly& x : assemblies_) {
        if (x.active && (a == nullptr || x.heardAt < a->heardAt)) a = &x;
      }
      if (slot == SLOTS) slot = a->slot;
    }
    next_ = static_cast<uint8_t>((slot + 1) % SLOTS);
    *a = Assembly{true, slot, c.id, c.crc, 0, 1, ++takes_, ms};
    if (!flash_.erase(slotAt(slot), SECTOR)) {
      a->active = false;
      return Took::FlashFailed;
    }
  }

  // Each sector the chunk reaches is erased once per note. A second erase would wipe chunks in it.
  const uint32_t from = static_cast<uint32_t>(SLOT_HEADER + c.index * CHUNK_DATA_MAX);
  for (uint32_t s = from / SECTOR; s <= (from + c.size - 1) / SECTOR; ++s) {
    if (a->erased & (1u << s)) continue;
    if (!flash_.erase(slotAt(a->slot) + s * SECTOR, SECTOR)) {
      a->active = false;
      return Took::FlashFailed;
    }
    a->erased |= static_cast<uint8_t>(1u << s);
  }
  if (!flash_.write(slotAt(a->slot) + from, c.data, c.size)) {
    a->active = false;
    return Took::FlashFailed;
  }
  a->got |= bit;
  if (a->got != ALL_CHUNKS) return Took::Stored;

  // Every chunk is in. The CRC is read back from flash, so a write that landed wrong is caught.
  a->active = false;
  uint32_t crc;
  if (!slotCrc(flash_, a->slot, crc)) return Took::FlashFailed;
  if (crc != c.crc) return Took::BadCrc;
  uint32_t seq = 0;
  for (const Slot& s : slots_) {
    if (s.kept && s.seq > seq) seq = s.seq;
  }
  ++seq;
  if (!writeHeader(flash_, slotAt(a->slot), NOTE_MAGIC, seq, c.id, c.crc, NOTE_BYTES, at, MsgKind::Note)) {
    return Took::FlashFailed;
  }
  slots_[a->slot] = Slot{true, false, seq, c.id, c.crc};
  if (kept() > KEPT) dropOldest();
  return Took::Complete;
}

uint8_t Notes::kept() const {
  uint8_t n = 0;
  for (const Slot& s : slots_) n += s.kept;
  return n;
}

uint8_t Notes::unread() const {
  uint8_t n = 0;
  for (const Slot& s : slots_) n += s.kept && !s.read;
  return n;
}

uint32_t Notes::readId() const {
  const Slot* newest = nullptr;
  for (const Slot& s : slots_) {
    if (s.kept && s.read && (newest == nullptr || s.seq > newest->seq)) newest = &s;
  }
  return newest == nullptr ? 0 : newest->id;
}

bool Notes::assembling(uint32_t ms) const {
  for (const Assembly& a : assemblies_) {
    if (a.active && ms - a.heardMs < NOTE_IDLE_MS) return true;
  }
  return false;
}

bool Notes::readNewest() {
  uint8_t newest = SLOTS;
  for (uint8_t i = 0; i < SLOTS; ++i) {
    if (slots_[i].kept && !slots_[i].read && (newest == SLOTS || slots_[i].seq > slots_[newest].seq)) newest = i;
  }
  if (newest == SLOTS) return false;
  const uint8_t zero = 0;
  if (!flash_.write(slotAt(newest) + READ_AT, &zero, 1)) return false;
  slots_[newest].read = true;
  return true;
}

void Voices::load() {
  kept_ = Kept{};
  seq_ = 0;
  Kept older{};
  // A voice starts only at an end of the region: at sector 0, or where it ends at the last sector.
  // The sectors inside a voice found are its clip, so a header there is clip bytes, not a voice.
  for (uint8_t s = 0; s < VOICE_SECTORS; ++s) {
    uint8_t h[SLOT_HEADER];
    if (!flash_.read(s * SECTOR, h, sizeof h)) continue;
    const uint32_t length = get32(h + 16);
    if (get32(h) != VOICE_MAGIC || h[24] != static_cast<uint8_t>(MsgKind::Voice) || length == 0 ||
        length > VOICE_CLIP_MAX || (s != 0 && s + voiceSectors(length) != VOICE_SECTORS)) {
      continue;
    }
    uint32_t crc;
    if (!flashCrc(flash_, s * SECTOR + SLOT_HEADER, length, crc) || crc != get32(h + 12)) continue;
    const Kept found{true, h[READ_AT] != 0xFF, s, voiceSectors(length), get32(h + 4), get32(h + 8), crc, length};
    s = static_cast<uint8_t>(s + found.sectors - 1);
    if (found.seq > seq_) seq_ = found.seq;
    if (!kept_.on || found.seq > kept_.seq) {
      older = kept_;
      kept_ = found;
    } else {
      older = found;
    }
  }
  // A power cut between a new voice's header and clearing the old one's leaves two: the older goes.
  if (older.on) {
    const uint8_t zero[4] = {};
    flash_.write(older.first * SECTOR, zero, sizeof zero);
  }
}

void Voices::dropKept() {
  // If the write fails, the erase that follows, or the CRC at the next load(), still drops it.
  const uint8_t zero[4] = {};
  flash_.write(kept_.first * SECTOR, zero, sizeof zero);
  kept_.on = false;
}

bool Voices::eraseSector(uint8_t sector) {
  if (kept_.on && sector >= kept_.first && sector < kept_.first + kept_.sectors) dropKept();
  return flash_.erase(sector * SECTOR, SECTOR);
}

Took Voices::take(const uint8_t* bytes, size_t n, uint32_t at, uint32_t ms) {
  const std::variant<MsgChunk, Took> parsed = parseVoiceChunk(bytes, n);
  if (const Took* refused = std::get_if<Took>(&parsed)) return *refused;
  if (ms - a_.heardMs >= NOTE_IDLE_MS) a_.active = false;
  const MsgChunk& c = std::get<MsgChunk>(parsed);
  const uint64_t bit = uint64_t(1) << c.index;

  // A redelivery of the kept voice must not start it again: that would erase it.
  if (kept_.on && kept_.id == c.id && kept_.crc == c.crc) return Took::Duplicate;

  if (a_.active && a_.id == c.id) {
    if (a_.crc != c.crc) return Took::Conflict;
    a_.heardMs = ms;
    if (a_.got & bit) return Took::Duplicate;
    if (c.count != a_.count) return Took::BadCount;
    if (c.size != voiceChunkSize(a_.length, c.index)) return Took::BadSize;
  } else {
    // Only chunk 0 starts a voice, as for a note. Its bytes start with the clip's header.
    if (c.index != 0) return Took::Orphan;
    const std::optional<uint64_t> length = clipLength(c.data, c.size);
    if (!length || *length > VOICE_CLIP_MAX) return Took::BadClip;
    if (c.count != voiceChunks(*length)) return Took::BadCount;
    if (c.size != voiceChunkSize(*length, 0)) return Took::BadSize;
    if (!starts_.take(ms)) return Took::Throttled;
    const uint8_t sectors = voiceSectors(*length);
    const uint8_t first = kept_.on && kept_.first == 0 ? VOICE_SECTORS - sectors : 0;
    a_ = Assembly{true, first, c.count, c.id, c.crc, static_cast<uint32_t>(*length), 0, 0, ms};
  }

  // Each sector the chunk reaches is erased once per voice. A second erase would wipe chunks in it.
  const uint32_t from = a_.first * SECTOR + SLOT_HEADER + c.index * CHUNK_DATA_MAX;
  for (uint32_t s = from / SECTOR; s <= (from + c.size - 1) / SECTOR; ++s) {
    if (a_.erased & (1u << s)) continue;
    if (!eraseSector(static_cast<uint8_t>(s))) {
      a_.active = false;
      return Took::FlashFailed;
    }
    a_.erased |= static_cast<uint16_t>(1u << s);
  }
  if (!flash_.write(from, c.data, c.size)) {
    a_.active = false;
    return Took::FlashFailed;
  }
  a_.got |= bit;
  if (a_.got != (a_.count == 64 ? ~uint64_t(0) : (uint64_t(1) << a_.count) - 1)) return Took::Stored;

  // Every chunk is in. The CRC is read back from flash, so a write that landed wrong is caught.
  a_.active = false;
  uint32_t crc;
  if (!flashCrc(flash_, a_.first * SECTOR + SLOT_HEADER, a_.length, crc)) return Took::FlashFailed;
  if (crc != c.crc) return Took::BadCrc;
  if (!writeHeader(flash_, a_.first * SECTOR, VOICE_MAGIC, seq_ + 1, c.id, c.crc, a_.length, at, MsgKind::Voice)) {
    return Took::FlashFailed;
  }
  ++seq_;
  if (kept_.on) dropKept();
  kept_ = Kept{true, false, a_.first, voiceSectors(a_.length), seq_, c.id, c.crc, a_.length};
  return Took::Complete;
}

uint32_t Voices::keptId() const { return kept_.on ? kept_.id : 0; }

uint32_t Voices::heardId() const { return kept_.on && kept_.heard ? kept_.id : 0; }

bool Voices::assembling(uint32_t ms) const { return a_.active && ms - a_.heardMs < NOTE_IDLE_MS; }

bool Voices::flowing(uint32_t ms) const { return a_.active && ms - a_.heardMs < VOICE_FLOW_MS; }

bool Voices::markHeard() {
  if (!kept_.on) return false;
  if (kept_.heard) return true;
  const uint8_t zero = 0;
  if (!flash_.write(kept_.first * SECTOR + READ_AT, &zero, 1)) return false;
  kept_.heard = true;
  return true;
}

std::optional<Voices::Where> Voices::kept() const {
  if (!kept_.on) return std::nullopt;
  return Where{kept_.first * static_cast<uint32_t>(SECTOR) + static_cast<uint32_t>(SLOT_HEADER), kept_.length};
}
