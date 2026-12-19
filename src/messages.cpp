#include "messages.h"
#include <string.h>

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

// The CRC of the note in a slot, read back from flash a piece at a time: the Stick has no 12 KB
// to spare.
bool slotCrc(NoteFlash& flash, uint8_t slot, uint32_t& crc) {
  uint8_t piece[256];
  crc = 0;
  for (size_t off = 0; off < NOTE_BYTES; off += sizeof piece) {
    const size_t n = NOTE_BYTES - off < sizeof piece ? NOTE_BYTES - off : sizeof piece;
    if (!flash.read(slotAt(slot) + SLOT_HEADER + off, piece, n)) return false;
    crc = crc32(piece, n, crc);
  }
  return true;
}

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
  }
  return "?";
}

std::variant<MsgChunk, Took> parseChunk(const uint8_t* bytes, size_t n) {
  if (n < CHUNK_HEADER) return Took::TooShort;
  if (n > CHUNK_MAX) return Took::TooLong;
  if (bytes[0] != static_cast<uint8_t>(MsgKind::Note)) return Took::BadKind;
  MsgChunk c{MsgKind::Note, bytes[1], get16(bytes + 2), get32(bytes + 4), get32(bytes + 8), bytes + CHUNK_HEADER,
          n - CHUNK_HEADER};
  if (c.count != NOTE_CHUNKS) return Took::BadCount;
  if (c.index >= c.count) return Took::BadIndex;
  if (c.size != (c.index + 1 < NOTE_CHUNKS ? CHUNK_DATA_MAX : LAST_CHUNK_DATA)) return Took::BadSize;
  if (c.id == 0) return Took::BadId;
  return c;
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

// A start comes back every START_EVERY_MS, up to START_BURST. ms - startsMs_ is wrap-safe. A gap of
// over 49 days with the limit not full counts short, so a note then may wait up to 5 minutes.
bool Notes::mayStart(uint32_t ms) {
  const uint32_t back = (ms - startsMs_) / START_EVERY_MS;
  if (back >= static_cast<uint32_t>(START_BURST - starts_)) {
    starts_ = START_BURST;
    startsMs_ = ms;
  } else {
    starts_ += static_cast<uint8_t>(back);
    startsMs_ += back * START_EVERY_MS;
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
    if (!mayStart(ms)) return Took::Throttled;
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
  uint8_t h[SLOT_HEADER];
  memset(h, 0xFF, sizeof h);
  put32(h, NOTE_MAGIC);
  put32(h + 4, seq);
  put32(h + 8, c.id);
  put32(h + 12, c.crc);
  put32(h + 16, NOTE_BYTES);
  put32(h + 20, at);
  h[24] = static_cast<uint8_t>(MsgKind::Note);
  // magic last and on its own: a slot cut off before it reads as free.
  if (!flash_.write(slotAt(a->slot) + 4, h + 4, SLOT_HEADER - 4) || !flash_.write(slotAt(a->slot), h, 4)) {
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
