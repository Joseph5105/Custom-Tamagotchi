// Native unit tests for notes from the phone (ARCHITECTURE.md section 17): pio test -e native
// Run under AddressSanitizer, so a read past any buffer fails the run.
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include <algorithm>
#include <random>
#include <vector>
#include "messages.h"

using Bytes = std::vector<uint8_t>;

static uint32_t nowMs;  // the millis() each take() gets

void setUp() { nowMs = 1000; }
void tearDown() {}

static uint32_t xorshift(uint32_t& x) {
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}

// NOR flash over an array: an erase sets whole sectors to 0xFF, and a write can only clear bits.
// A write that needs a 0 bit to become 1 is a write into a sector not erased, and fails the test.
// It starts full of old bytes, as the spiffs partition may be after M8.
struct FakeFlash : NoteFlash {
  Bytes mem = Bytes(NOTES_BYTES);
  long ops = 0;
  long cutAt = -1;           // the power goes off during this op: it lands part way, and every later op fails
  bool tornAllButLast = false;  // a cut write lands all but its last byte, else its first half
  long failAt = -1;          // this op fails and changes nothing, and later ones work
  long rotAt = -1;           // this write reports success with a bit of it wrong
  int erases = 0, writes = 0;
  std::vector<int> sectorErases = std::vector<int>(NOTES_BYTES / SECTOR);
  bool off = false;

  FakeFlash() {
    uint32_t x = 0xC0FFEE;
    for (uint8_t& b : mem) b = static_cast<uint8_t>(xorshift(x) >> 24);
  }

  void powerBack() {
    off = false;
    cutAt = failAt = rotAt = -1;
  }

  static void inBounds(uint32_t at, size_t n) {
    if (at > NOTES_BYTES || n > NOTES_BYTES - at) TEST_FAIL_MESSAGE("flash access outside the notes' 64 KB");
  }

  bool read(uint32_t at, void* out, size_t n) override {
    inBounds(at, n);
    const long op = ops++;
    if (off || op == failAt) return false;
    if (op == cutAt) {
      off = true;
      return false;
    }
    memcpy(out, &mem[at], n);
    return true;
  }

  bool write(uint32_t at, const void* in, size_t n) override {
    inBounds(at, n);
    const long op = ops++;
    if (off || op == failAt) return false;
    const uint8_t* p = static_cast<const uint8_t*>(in);
    for (size_t i = 0; i < n; ++i) {
      if ((mem[at + i] & p[i]) != p[i]) {
        TEST_FAIL_MESSAGE("a write needs a 0 bit to become 1: its sector was not erased");
      }
    }
    ++writes;
    size_t lands = n;
    if (op == cutAt) {
      off = true;
      lands = tornAllButLast ? n - 1 : n / 2;
      if (lands < n) mem[at + lands] &= p[lands] | 0x0F;  // the next byte half programmed
    }
    for (size_t i = 0; i < lands; ++i) mem[at + i] &= p[i];
    if (op == rotAt) mem[at] ^= 0x01;
    return op != cutAt;
  }

  bool erase(uint32_t at, size_t n) override {
    if (at % SECTOR != 0 || n % SECTOR != 0 || n == 0) TEST_FAIL_MESSAGE("erase of part of a sector");
    inBounds(at, n);
    const long op = ops++;
    if (off || op == failAt) return false;
    ++erases;
    for (size_t sec = at / SECTOR; sec < (at + n) / SECTOR; ++sec) ++sectorErases[sec];
    memset(&mem[at], 0xFF, op == cutAt ? n / 2 : n);
    if (op == cutAt) off = true;
    return op != cutAt;
  }
};

struct Note {
  uint32_t id;
  uint32_t crc;
  Bytes bytes;
};

// A note of bytes from a seed. Note 1's CRC is checked against zlib's in test_crc32_is_zlibs.
static Note makeNote(uint32_t seed) {
  Note note{0xA5000000u | seed, 0, Bytes(NOTE_BYTES)};
  uint32_t x = seed * 2654435761u + 1;
  for (uint8_t& b : note.bytes) b = static_cast<uint8_t>(xorshift(x) >> 24);
  note.crc = crc32(note.bytes.data(), note.bytes.size());
  return note;
}

static Bytes rawChunk(uint8_t kind, uint8_t count, uint16_t index, uint32_t id, uint32_t crc, const uint8_t* data,
                      size_t size) {
  Bytes m = {kind,
             count,
             static_cast<uint8_t>(index),
             static_cast<uint8_t>(index >> 8),
             static_cast<uint8_t>(id),
             static_cast<uint8_t>(id >> 8),
             static_cast<uint8_t>(id >> 16),
             static_cast<uint8_t>(id >> 24),
             static_cast<uint8_t>(crc),
             static_cast<uint8_t>(crc >> 8),
             static_cast<uint8_t>(crc >> 16),
             static_cast<uint8_t>(crc >> 24)};
  m.insert(m.end(), data, data + size);
  return m;
}

static size_t chunkSize(uint16_t index) {
  return index + 1 < NOTE_CHUNKS ? CHUNK_DATA_MAX : NOTE_BYTES - (NOTE_CHUNKS - 1) * CHUNK_DATA_MAX;
}

static Bytes chunk(const Note& note, uint16_t index) {
  return rawChunk(1, NOTE_CHUNKS, index, note.id, note.crc, note.bytes.data() + index * CHUNK_DATA_MAX,
                  chunkSize(index));
}

static Took send(Notes& notes, const Bytes& m, uint32_t at = 1797195600) {
  return notes.take(m.data(), m.size(), at, nowMs);
}

static void assertTook(Took want, Took got, const char* what) {
  if (want != got) {
    char msg[200];
    snprintf(msg, sizeof msg, "want %s, got %s: %s", tookName(want), tookName(got), what);
    TEST_FAIL_MESSAGE(msg);
  }
}

static std::vector<uint16_t> inOrder() {
  std::vector<uint16_t> order(NOTE_CHUNKS);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) order[i] = i;
  return order;
}

// Chunk 0, which starts a note, then the rest backwards.
static std::vector<uint16_t> zeroThenReversed() {
  std::vector<uint16_t> order = inOrder();
  std::reverse(order.begin() + 1, order.end());
  return order;
}

// Sends a note's chunks in the given order: Stored for each but the last, which is Complete.
static void sendNote(Notes& notes, const Note& note, const std::vector<uint16_t>& order = inOrder()) {
  for (size_t i = 0; i < order.size(); ++i) {
    char what[60];
    snprintf(what, sizeof what, "note %08x, chunk %u, %zu of %zu", static_cast<unsigned>(note.id),
             static_cast<unsigned>(order[i]), i + 1, order.size());
    assertTook(i + 1 < order.size() ? Took::Stored : Took::Complete, send(notes, chunk(note, order[i])), what);
  }
}

// The giver writes the next note: long enough for the Stick to allow another start.
static void pause() { nowMs += 5 * 60 * 1000; }

static uint32_t get32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

// The slot whose header and bytes are this note's, or -1.
static int slotHolding(const FakeFlash& f, const Note& note) {
  for (int s = 0; s < SLOTS; ++s) {
    const uint8_t* h = &f.mem[s * SLOT_BYTES];
    if (get32(h) == NOTE_MAGIC && get32(h + 8) == note.id &&
        memcmp(h + SLOT_HEADER, note.bytes.data(), NOTE_BYTES) == 0) {
      return s;
    }
  }
  return -1;
}

static bool sameSlot(const Bytes& a, const Bytes& b, int slot) {
  return memcmp(&a[slot * SLOT_BYTES], &b[slot * SLOT_BYTES], SLOT_BYTES) == 0;
}

// Notes 1 to 4 sent: notes 2 to 4 are kept, every place is full, and note 1 went.
static FakeFlash full(std::vector<Note>& n);

// --- crc32 and the chunk parser -------------------------------------------------------------

void test_crc32_is_zlibs() {
  const char* nine = "123456789";
  const char* fox = "The quick brown fox jumps over the lazy dog";
  TEST_ASSERT_EQUAL_HEX32(0x00000000, crc32(nullptr, 0));
  TEST_ASSERT_EQUAL_HEX32(0xE8B7BE43, crc32(reinterpret_cast<const uint8_t*>("a"), 1));
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926, crc32(reinterpret_cast<const uint8_t*>(nine), 9));
  TEST_ASSERT_EQUAL_HEX32(0x414FA339, crc32(reinterpret_cast<const uint8_t*>(fox), strlen(fox)));
  // Chained, as zlib: crc32(b, n, crc32(a, m)) is the CRC of a then b.
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926, crc32(reinterpret_cast<const uint8_t*>(nine) + 4, 5,
                                            crc32(reinterpret_cast<const uint8_t*>(nine), 4)));
  // Python's zlib.crc32 of the same generator's bytes.
  TEST_ASSERT_EQUAL_HEX32(0x29FC72BA, makeNote(1).crc);
  TEST_ASSERT_EQUAL_HEX32(0x74ACAE3A, makeNote(2).crc);
}

void test_every_good_chunk_parses_to_its_fields() {
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    const Bytes m = chunk(note, i);
    const auto got = parseChunk(m.data(), m.size());
    TEST_ASSERT_TRUE(std::holds_alternative<MsgChunk>(got));
    const MsgChunk& c = std::get<MsgChunk>(got);
    TEST_ASSERT_EQUAL(MsgKind::Note, c.kind);
    TEST_ASSERT_EQUAL_UINT8(NOTE_CHUNKS, c.count);
    TEST_ASSERT_EQUAL_UINT16(i, c.index);
    TEST_ASSERT_EQUAL_HEX32(note.id, c.id);
    TEST_ASSERT_EQUAL_HEX32(note.crc, c.crc);
    TEST_ASSERT_EQUAL_PTR(m.data() + CHUNK_HEADER, c.data);
    TEST_ASSERT_EQUAL_size_t(i < 12 ? 1024 : 416, c.size);
  }
  // Little-endian, written out by hand.
  Bytes m = {1, 13, 12, 0, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
  m.resize(CHUNK_HEADER + 416);
  const MsgChunk c = std::get<MsgChunk>(parseChunk(m.data(), m.size()));
  TEST_ASSERT_EQUAL_UINT16(12, c.index);
  TEST_ASSERT_EQUAL_HEX32(0x44332211, c.id);
  TEST_ASSERT_EQUAL_HEX32(0x88776655, c.crc);
}

void test_took_names() {
  TEST_ASSERT_EQUAL_STRING("stored", tookName(Took::Stored));
  TEST_ASSERT_EQUAL_STRING("complete", tookName(Took::Complete));
  TEST_ASSERT_EQUAL_STRING("duplicate", tookName(Took::Duplicate));
  TEST_ASSERT_EQUAL_STRING("too short", tookName(Took::TooShort));
  TEST_ASSERT_EQUAL_STRING("throttled", tookName(Took::Throttled));
  for (int a = 0; a <= static_cast<int>(Took::Throttled); ++a) {
    TEST_ASSERT_NOT_EQUAL(0, strcmp("?", tookName(static_cast<Took>(a))));
    for (int b = 0; b < a; ++b) {
      TEST_ASSERT_NOT_EQUAL(0, strcmp(tookName(static_cast<Took>(a)), tookName(static_cast<Took>(b))));
    }
  }
}

// Parses m on its own and through Notes, which must not touch the flash for a refusal.
static void assertRefused(Took want, const Bytes& m, const char* what) {
  const auto parsed = parseChunk(m.data(), m.size());
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<Took>(parsed), what);
  assertTook(want, std::get<Took>(parsed), what);
  FakeFlash f;
  Notes notes(f);
  assertTook(want, send(notes, m), what);
  TEST_ASSERT_EQUAL_MESSAGE(0, f.ops, what);
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
}

void test_truncated_headers_are_too_short() {
  const Bytes good = chunk(makeNote(1), 0);
  TEST_ASSERT_TRUE(std::get<Took>(parseChunk(nullptr, 0)) == Took::TooShort);
  for (size_t n = 0; n < CHUNK_HEADER; ++n) {
    char what[30];
    snprintf(what, sizeof what, "%zu bytes", n);
    assertRefused(Took::TooShort, Bytes(good.begin(), good.begin() + n), what);  // exactly n on the heap
  }
}

void test_oversized_chunks_are_too_long() {
  const Note note = makeNote(1);
  Bytes m = chunk(note, 3);
  m.push_back(0);
  assertRefused(Took::TooLong, m, "1037 bytes");
  m.resize(64 * 1024, 0);
  assertRefused(Took::TooLong, m, "64 KB");
}

void test_wrong_kind_count_or_index_is_refused() {
  const Note note = makeNote(1);
  const uint8_t* d = note.bytes.data();
  for (uint8_t kind : {0, 2, 255}) {
    assertRefused(Took::BadKind, rawChunk(kind, 13, 0, note.id, note.crc, d, 1024), "kind");
  }
  for (uint8_t count : {0, 12, 14, 255}) {
    assertRefused(Took::BadCount, rawChunk(1, count, 0, note.id, note.crc, d, 1024), "count");
  }
  for (uint16_t index : {13, 255, 256, 65535}) {
    assertRefused(Took::BadIndex, rawChunk(1, 13, index, note.id, note.crc, d, 416), "index");
  }
}

void test_id_0_is_refused() {
  const Note note = makeNote(1);
  const uint8_t* d = note.bytes.data();
  assertRefused(Took::BadId, rawChunk(1, 13, 0, 0, note.crc, d, 1024), "chunk 0, id 0");
  assertRefused(Took::BadId, rawChunk(1, 13, 12, 0, note.crc, d, 416), "chunk 12, id 0");
  // The note under id 0 can't be kept, so `read` can never name it.
  FakeFlash f;
  Notes notes(f);
  notes.load();
  Note zero = makeNote(1);
  zero.id = 0;
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) assertTook(Took::BadId, send(notes, chunk(zero, i)), "id 0");
  TEST_ASSERT_EQUAL_UINT8(0, notes.kept());
  TEST_ASSERT_EQUAL(0, f.erases);
}

void test_each_wrong_size_is_refused() {
  const Note note = makeNote(1);
  const uint8_t* d = note.bytes.data();
  for (uint16_t index : {5, 12}) {
    for (size_t size : {0, 415, 417, 1023, 1024, 1025}) {
      if (size == chunkSize(index)) continue;
      char what[40];
      snprintf(what, sizeof what, "index %u, %zu bytes", static_cast<unsigned>(index), size);
      // 1025 bytes is over CHUNK_MAX, which is checked first.
      assertRefused(size > CHUNK_DATA_MAX ? Took::TooLong : Took::BadSize,
                    rawChunk(1, 13, index, note.id, note.crc, d, size), what);
    }
  }
}

// --- reassembly -----------------------------------------------------------------------------

void test_whole_note_in_order_is_kept_after_load() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  TEST_ASSERT_EQUAL_UINT8(0, notes.kept());  // old bytes are not a note
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    TEST_ASSERT_EQUAL_UINT8(0, notes.kept());
    assertTook(i < 12 ? Took::Stored : Took::Complete, send(notes, chunk(note, i)), "in order");
    TEST_ASSERT_EQUAL(i < 12, notes.assembling(nowMs));
  }
  TEST_ASSERT_EQUAL_UINT8(1, notes.kept());
  TEST_ASSERT_EQUAL_UINT8(1, notes.unread());
  TEST_ASSERT_EQUAL_UINT32(0, notes.readId());
  TEST_ASSERT_TRUE(slotHolding(f, note) >= 0);

  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(1, after.kept());
  TEST_ASSERT_EQUAL_UINT8(1, after.unread());
  TEST_ASSERT_FALSE(after.assembling(nowMs));
}

void test_slot_header_layout() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) send(notes, chunk(note, i), 1797195600);
  const int s = slotHolding(f, note);
  TEST_ASSERT_TRUE(s >= 0);
  const uint8_t* h = &f.mem[s * SLOT_BYTES];
  TEST_ASSERT_EQUAL_HEX32(NOTE_MAGIC, get32(h));
  TEST_ASSERT_EQUAL_UINT32(1, get32(h + 4));
  TEST_ASSERT_EQUAL_HEX32(note.id, get32(h + 8));
  TEST_ASSERT_EQUAL_HEX32(note.crc, get32(h + 12));
  TEST_ASSERT_EQUAL_UINT32(NOTE_BYTES, get32(h + 16));
  TEST_ASSERT_EQUAL_UINT32(1797195600, get32(h + 20));
  TEST_ASSERT_EQUAL_HEX8(1, h[24]);
  for (int i = 25; i < 32; ++i) TEST_ASSERT_EQUAL_HEX8(0xFF, h[i]);
}

void test_every_order_after_chunk_0_completes_once_on_the_last_missing_chunk() {
  std::vector<std::vector<uint16_t>> orders;
  std::vector<uint16_t> order = zeroThenReversed();
  orders.push_back(order);
  orders.push_back({0, 3, 7, 11, 12, 1, 2, 4, 5, 6, 8, 9, 10});  // the chunks across sectors next
  std::mt19937 rng(13);
  for (int i = 0; i < 30; ++i) {
    std::shuffle(order.begin() + 1, order.end(), rng);
    orders.push_back(order);
  }
  for (const auto& o : orders) {
    FakeFlash f;
    Notes notes(f);
    notes.load();
    const Note note = makeNote(2);
    sendNote(notes, note, o);
    TEST_ASSERT_TRUE(slotHolding(f, note) >= 0);
    Notes after(f);
    after.load();
    TEST_ASSERT_EQUAL_UINT8(1, after.kept());
  }
}

void test_duplicate_chunk_mid_note_rewrites_nothing() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < 6; ++i) send(notes, chunk(note, i));
  const int writes = f.writes, erases = f.erases;
  assertTook(Took::Duplicate, send(notes, chunk(note, 4)), "chunk 4 again");
  Bytes other = chunk(note, 2);
  other[CHUNK_HEADER + 10] ^= 0xFF;  // same header, other bytes
  assertTook(Took::Duplicate, send(notes, other), "chunk 2 with other bytes");
  TEST_ASSERT_EQUAL(writes, f.writes);
  TEST_ASSERT_EQUAL(erases, f.erases);
  for (uint16_t i = 6; i < NOTE_CHUNKS; ++i) send(notes, chunk(note, i));
  TEST_ASSERT_EQUAL_UINT8(1, notes.kept());
  TEST_ASSERT_TRUE(slotHolding(f, note) >= 0);
}

void test_redelivery_after_completion_is_a_duplicate_with_no_erase() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  sendNote(notes, note);
  const Bytes before = f.mem;
  f.erases = f.writes = 0;
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) assertTook(Took::Duplicate, send(notes, chunk(note, i)), "again");
  // And after a reset: the kept slot comes from flash.
  Notes after(f);
  after.load();
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) assertTook(Took::Duplicate, send(after, chunk(note, i)), "after load");
  TEST_ASSERT_EQUAL(0, f.erases);
  TEST_ASSERT_EQUAL(0, f.writes);
  TEST_ASSERT_TRUE(before == f.mem);
  TEST_ASSERT_FALSE(after.assembling(nowMs));
}

// `sent` is note 3 with a fault, beside a kept note. Afterwards note 3 itself comes in whole.
static void assertBadCrc(const Note& sent, int flipChunk) {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note kept = makeNote(1);
  sendNote(notes, kept);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    Bytes m = chunk(sent, i);
    if (i == flipChunk) m[CHUNK_HEADER + 100] ^= 0x20;
    assertTook(i < 12 ? Took::Stored : Took::BadCrc, send(notes, m), "faulty note");
  }
  TEST_ASSERT_EQUAL_UINT8(1, notes.kept());
  TEST_ASSERT_EQUAL_UINT8(1, notes.unread());
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(1, after.kept());
  // The slot is reused cleanly: the right note under the same id completes.
  sendNote(notes, makeNote(3));
  TEST_ASSERT_EQUAL_UINT8(2, notes.kept());
  TEST_ASSERT_TRUE(slotHolding(f, kept) >= 0);
  TEST_ASSERT_TRUE(slotHolding(f, makeNote(3)) >= 0);
}

void test_wrong_crc_in_the_header_is_bad_crc() {
  Note wrong = makeNote(3);
  wrong.crc ^= 1;
  assertBadCrc(wrong, -1);
}

void test_one_data_byte_flipped_is_bad_crc() { assertBadCrc(makeNote(3), 6); }

void test_crc_is_read_back_from_flash() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  f.ops = 0;
  f.rotAt = 1;  // after the erase of sector 0, chunk 0's write, which lands one bit wrong
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    assertTook(i < 12 ? Took::Stored : Took::BadCrc, send(notes, chunk(note, i)), "a write that landed wrong");
  }
  TEST_ASSERT_EQUAL_UINT8(0, notes.kept());
}

void test_same_id_with_another_crc_mid_note_is_a_conflict() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < 6; ++i) send(notes, chunk(note, i));
  Note other = makeNote(2);
  other.id = note.id;
  const long ops = f.ops;
  assertTook(Took::Conflict, send(notes, chunk(other, 6)), "another crc");
  assertTook(Took::Conflict, send(notes, chunk(other, 2)), "another crc, a chunk already in");
  TEST_ASSERT_EQUAL(ops, f.ops);
  for (uint16_t i = 6; i < NOTE_CHUNKS; ++i) send(notes, chunk(note, i));
  TEST_ASSERT_EQUAL_UINT8(1, notes.kept());
  TEST_ASSERT_TRUE(slotHolding(f, note) >= 0);
}

void test_missing_chunk_never_completes() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    if (i != 7) assertTook(Took::Stored, send(notes, chunk(note, i)), "all but chunk 7");
  }
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    if (i != 7) assertTook(Took::Duplicate, send(notes, chunk(note, i)), "again, all but chunk 7");
  }
  TEST_ASSERT_TRUE(notes.assembling(nowMs));
  TEST_ASSERT_EQUAL_UINT8(0, notes.kept());
  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(0, after.kept());
  TEST_ASSERT_FALSE(after.assembling(nowMs));
}

void test_a_fourth_note_replaces_the_oldest_once_it_completes() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  std::vector<Note> n;
  for (uint32_t s = 1; s <= 8; ++s) n.push_back(makeNote(s));
  for (int i = 0; i < 3; ++i) sendNote(notes, n[i]);
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
  TEST_ASSERT_TRUE(notes.readNewest());  // note 3
  TEST_ASSERT_EQUAL_HEX32(n[2].id, notes.readId());

  for (int i = 3; i < 8; ++i) {
    pause();
    const Bytes before = f.mem;
    const int oldest = slotHolding(f, n[i - 3]);
    sendNote(notes, n[i]);
    const int at = slotHolding(f, n[i]);
    TEST_ASSERT_EQUAL(-1, slotHolding(f, n[i - 3]));
    TEST_ASSERT_TRUE(at >= 0 && at != oldest);
    // The oldest's magic is cleared, a write with no erase, and nothing else of it changes.
    for (int b = 0; b < 4; ++b) TEST_ASSERT_EQUAL_HEX8(0, f.mem[oldest * SLOT_BYTES + b]);
    TEST_ASSERT_TRUE(memcmp(&before[oldest * SLOT_BYTES + 4], &f.mem[oldest * SLOT_BYTES + 4], SLOT_BYTES - 4) == 0);
    for (int s = 0; s < SLOTS; ++s) {
      if (s != oldest && s != at) TEST_ASSERT_TRUE_MESSAGE(sameSlot(before, f.mem, s), "another slot changed");
    }
    TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
    Notes after(f);
    after.load();
    TEST_ASSERT_EQUAL_UINT8(KEPT, after.kept());
    TEST_ASSERT_EQUAL_UINT8(notes.unread(), after.unread());
    TEST_ASSERT_EQUAL_HEX32(notes.readId(), after.readId());
  }
  // Notes 6 to 8 are kept, all unread: the read note 3 went.
  TEST_ASSERT_EQUAL_UINT8(3, notes.unread());
  TEST_ASSERT_EQUAL_UINT32(0, notes.readId());
}

void test_load_drops_the_oldest_of_four_kept_notes() {
  // A power cut after a note's magic and before the oldest's is cleared leaves four. Here the
  // clearing write fails, which leaves the same.
  std::vector<Note> n;
  for (uint32_t s = 1; s <= 4; ++s) n.push_back(makeNote(s));
  FakeFlash base;
  {
    Notes notes(base);
    notes.load();
    for (int i = 0; i < 3; ++i) sendNote(notes, n[i]);
  }
  long total;
  {
    FakeFlash f = base;
    Notes notes(f);
    notes.load();
    f.ops = 0;
    sendNote(notes, n[3]);
    total = f.ops;
  }
  FakeFlash f = base;
  Notes notes(f);
  notes.load();
  f.ops = 0;
  f.failAt = total - 1;  // the last op: clearing note 1's magic
  sendNote(notes, n[3]);
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
  for (int i = 0; i < 4; ++i) TEST_ASSERT_TRUE(slotHolding(f, n[i]) >= 0);
  f.powerBack();
  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(KEPT, after.kept());
  TEST_ASSERT_EQUAL(-1, slotHolding(f, n[0]));
  for (int i = 1; i < 4; ++i) TEST_ASSERT_TRUE(slotHolding(f, n[i]) >= 0);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(KEPT, after.kept());
}

void test_two_notes_interleaved_both_complete() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note a = makeNote(1), b = makeNote(2);
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    assertTook(i < 12 ? Took::Stored : Took::Complete, send(notes, chunk(a, i)), "a");
    assertTook(i < 12 ? Took::Stored : Took::Complete, send(notes, chunk(b, i == 0 ? 0 : 13 - i)), "b, 0 then reversed");
  }
  const int sa = slotHolding(f, a), sb = slotHolding(f, b);
  TEST_ASSERT_TRUE(sa >= 0 && sb >= 0 && sa != sb);
  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(2, after.kept());
}

void test_a_third_note_drops_the_least_heard() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  // Two kept notes, so two slots hold none.
  const Note k1 = makeNote(11), k2 = makeNote(12);
  sendNote(notes, k1);
  sendNote(notes, k2);
  pause();
  const Bytes kept = f.mem;
  const Note a = makeNote(1), b = makeNote(2), c = makeNote(3);
  for (uint16_t i = 0; i < 4; ++i) send(notes, chunk(a, i));
  for (uint16_t i = 0; i < 4; ++i) send(notes, chunk(b, i));
  // A duplicate counts as heard, so b is now the least heard.
  assertTook(Took::Duplicate, send(notes, chunk(a, 0)), "a again");
  assertTook(Took::Stored, send(notes, chunk(c, 0)), "c drops b");
  for (int s : {slotHolding(f, k1), slotHolding(f, k2)}) {
    TEST_ASSERT_TRUE_MESSAGE(s >= 0 && sameSlot(kept, f.mem, s), "three notes coming in touched a kept one");
  }
  for (uint16_t i = 4; i < NOTE_CHUNKS; ++i) send(notes, chunk(a, i));
  for (uint16_t i = 1; i < NOTE_CHUNKS; ++i) send(notes, chunk(c, i));
  const int sa = slotHolding(f, a), sc = slotHolding(f, c);
  TEST_ASSERT_TRUE(sa >= 0 && sc >= 0 && sa != sc);
  TEST_ASSERT_EQUAL(-1, slotHolding(f, b));
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());  // a, c, and 12: c's completing dropped 11
  TEST_ASSERT_EQUAL(-1, slotHolding(f, k1));
  TEST_ASSERT_TRUE(slotHolding(f, k2) >= 0);
  // b's later chunks are orphans: they could never complete, so they erase no kept note.
  const Bytes before = f.mem;
  for (uint16_t i = 4; i < NOTE_CHUNKS; ++i) assertTook(Took::Orphan, send(notes, chunk(b, i)), "b's rest");
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
  TEST_ASSERT_TRUE(before == f.mem);
}

void test_with_every_place_full_a_second_note_drops_the_first_not_a_kept_one() {
  std::vector<Note> n;
  FakeFlash f = full(n);
  Notes notes(f);
  notes.load();
  const Bytes kept = f.mem;
  const Note a = makeNote(21), b = makeNote(22);
  for (uint16_t i = 0; i < 4; ++i) send(notes, chunk(a, i));
  assertTook(Took::Stored, send(notes, chunk(b, 0)), "b takes a's slot");
  assertTook(Took::Orphan, send(notes, chunk(a, 4)), "a was dropped");
  for (int i = 1; i < 4; ++i) {
    const int s = slotHolding(f, n[i]);
    TEST_ASSERT_TRUE_MESSAGE(s >= 0 && sameSlot(kept, f.mem, s), "a kept note changed");
  }
  for (uint16_t i = 1; i < NOTE_CHUNKS; ++i) send(notes, chunk(b, i));
  TEST_ASSERT_TRUE(slotHolding(f, b) >= 0);
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
}

void test_read_newest_marks_newest_first_and_survives_load() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note n1 = makeNote(1), n2 = makeNote(2), n3 = makeNote(3);
  sendNote(notes, n1);
  sendNote(notes, n2);
  sendNote(notes, n3);
  TEST_ASSERT_EQUAL_UINT8(3, notes.unread());
  TEST_ASSERT_TRUE(notes.readNewest());
  TEST_ASSERT_EQUAL_UINT8(2, notes.unread());
  TEST_ASSERT_EQUAL_HEX32(n3.id, notes.readId());

  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(3, after.kept());
  TEST_ASSERT_EQUAL_UINT8(2, after.unread());
  TEST_ASSERT_EQUAL_HEX32(n3.id, after.readId());
  TEST_ASSERT_TRUE(after.readNewest());
  TEST_ASSERT_EQUAL_HEX8(0x00, f.mem[slotHolding(f, n2) * SLOT_BYTES + 25]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, f.mem[slotHolding(f, n1) * SLOT_BYTES + 25]);
  TEST_ASSERT_EQUAL_HEX32(n3.id, after.readId());  // still the newest read note
  TEST_ASSERT_TRUE(after.readNewest());
  TEST_ASSERT_EQUAL_UINT8(0, after.unread());
  TEST_ASSERT_FALSE(after.readNewest());
  TEST_ASSERT_EQUAL_UINT8(3, after.kept());
}

void test_load_keeps_only_whole_slots() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  std::vector<Note> n;
  for (uint32_t s = 1; s <= 3; ++s) {
    n.push_back(makeNote(s));
    sendNote(notes, n.back());
  }
  f.mem[slotHolding(f, n[0]) * SLOT_BYTES + 24] = 2;                           // kind: voice
  f.mem[slotHolding(f, n[1]) * SLOT_BYTES + 16] ^= 1;                          // length
  Notes after(f);
  after.load();
  TEST_ASSERT_EQUAL_UINT8(1, after.kept());
  const int last = slotHolding(f, n[2]);
  f.mem[last * SLOT_BYTES + SLOT_HEADER + NOTE_BYTES - 1] ^= 1;  // the last byte
  after.load();
  TEST_ASSERT_EQUAL_UINT8(0, after.kept());
  f.mem[last * SLOT_BYTES + SLOT_HEADER + NOTE_BYTES - 1] ^= 1;
  after.load();
  TEST_ASSERT_EQUAL_UINT8(1, after.kept());
  f.mem[last * SLOT_BYTES + 3] ^= 0x80;  // magic
  after.load();
  TEST_ASSERT_EQUAL_UINT8(0, after.kept());
}

void test_random_header_flips_never_complete_a_wrong_note() {
  std::mt19937 rng(42);
  const Note note = makeNote(1);
  FakeFlash blank;
  for (int round = 0; round < 3000; ++round) {
    FakeFlash f = blank;
    Notes notes(f);
    notes.load();
    const uint16_t k = rng() % NOTE_CHUNKS;
    Bytes bad = chunk(note, k);
    const int flips = 1 + rng() % 3;
    for (int i = 0; i < flips; ++i) {
      const size_t at = rng() % CHUNK_HEADER;
      bad[at] ^= static_cast<uint8_t>(1 + rng() % 255);
    }
    if (bad == chunk(note, k)) continue;
    bool refused = true, completed = false;
    for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
      if (i == k) {
        const Took t = send(notes, bad);
        TEST_ASSERT_TRUE(t != Took::Complete && t != Took::FlashFailed);
        refused &= t != Took::Stored;
      }
      const Took t = send(notes, chunk(note, i));
      TEST_ASSERT_TRUE(t != Took::FlashFailed);
      completed |= t == Took::Complete;
    }
    Notes after(f);
    after.load();
    TEST_ASSERT_EQUAL(completed, after.kept() == 1);
    if (completed) TEST_ASSERT_TRUE(slotHolding(f, note) >= 0);
    if (refused) TEST_ASSERT_TRUE_MESSAGE(completed, "a refused chunk kept the note from completing");
  }
}

// --- notes that can't complete -------------------------------------------------------------


void test_chunks_after_a_reset_mid_note_erase_no_kept_note() {
  std::vector<Note> n;
  FakeFlash f = full(n);
  const Bytes before = f.mem;
  // The reset came after the broker had chunks 0 to 4 acknowledged. It sends 5 to 12 again.
  Notes notes(f);
  notes.load();
  f.erases = f.writes = 0;
  for (uint16_t i = 5; i < NOTE_CHUNKS; ++i) assertTook(Took::Orphan, send(notes, chunk(n[4], i)), "after reset");
  TEST_ASSERT_EQUAL(0, f.erases);
  TEST_ASSERT_EQUAL(0, f.writes);
  TEST_ASSERT_TRUE(before == f.mem);
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
  // The sender sends it again, and once it completes the oldest, note 2, goes.
  sendNote(notes, n[4]);
  TEST_ASSERT_EQUAL(-1, slotHolding(f, n[1]));
  for (int i = 2; i < 5; ++i) TEST_ASSERT_TRUE(slotHolding(f, n[i]) >= 0);
}

void test_a_note_idle_for_NOTE_IDLE_MS_is_dropped() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  for (uint16_t i = 0; i < 6; ++i) send(notes, chunk(note, i));
  nowMs += NOTE_IDLE_MS - 1;
  TEST_ASSERT_TRUE(notes.assembling(nowMs));
  nowMs += 1;
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
  assertTook(Took::Orphan, send(notes, chunk(note, 6)), "a chunk after the note was dropped");
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
  // Sent again from chunk 0, it starts over and comes in.
  sendNote(notes, note);
  TEST_ASSERT_EQUAL_UINT8(1, notes.kept());
}

void test_each_chunk_restarts_the_idle_time() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note note = makeNote(1);
  nowMs = 0xFFFFFFFFu - 2;  // millis() wraps while it comes in: 1 ms apart, then as late as it can be
  for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
    char what[40];
    snprintf(what, sizeof what, "chunk %u, just in time", static_cast<unsigned>(i));
    assertTook(i < 12 ? Took::Stored : Took::Complete, send(notes, chunk(note, i)), what);
    // A duplicate counts as heard too.
    if (i == 3) {
      nowMs += NOTE_IDLE_MS - 1;
      assertTook(Took::Duplicate, send(notes, chunk(note, 3)), "chunk 3 again");
    }
    nowMs += i < 3 ? 1 : NOTE_IDLE_MS - 1;
  }
  TEST_ASSERT_EQUAL_UINT8(1, notes.kept());
}

void test_a_dropped_note_frees_its_slot_for_the_next() {
  std::vector<Note> n;
  FakeFlash f = full(n);
  const Bytes kept = f.mem;
  Notes notes(f);
  notes.load();
  for (uint16_t i = 0; i < 6; ++i) send(notes, chunk(n[4], i));
  nowMs += NOTE_IDLE_MS;
  const Note next = makeNote(6);
  sendNote(notes, next);
  // It goes where note 5 was left. Note 2, the oldest, goes when it completes, and 3 and 4 stay.
  TEST_ASSERT_EQUAL(-1, slotHolding(f, n[1]));
  for (int i = 2; i < 4; ++i) {
    const int s = slotHolding(f, n[i]);
    TEST_ASSERT_TRUE(s >= 0 && sameSlot(kept, f.mem, s));
  }
  TEST_ASSERT_TRUE(slotHolding(f, next) >= 0);
  TEST_ASSERT_EQUAL_UINT8(KEPT, notes.kept());
}

// --- power cuts and flash failures ----------------------------------------------------------

static FakeFlash full(std::vector<Note>& n) {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  for (uint32_t s = 1; s <= 5; ++s) n.push_back(makeNote(s));
  for (int i = 0; i < 4; ++i) sendNote(notes, n[i]);
  return f;
}

void test_power_cut_at_every_operation_keeps_the_other_notes() {
  std::vector<Note> n;
  const FakeFlash base = full(n);
  for (const auto& order : {inOrder(), zeroThenReversed()}) {
    long total;
    {
      FakeFlash f = base;
      Notes notes(f);
      notes.load();
      f.ops = 0;
      sendNote(notes, n[4], order);
      total = f.ops;
    }
    for (int torn = 0; torn < 2; ++torn) {
      for (long k = 0; k <= total; ++k) {
        char what[60];
        snprintf(what, sizeof what, "cut at op %ld of %ld, torn %d", k, total, torn);
        FakeFlash f = base;
        Notes notes(f);
        notes.load();
        f.ops = 0;
        f.cutAt = k;
        f.tornAllButLast = torn;
        for (uint16_t i : order) send(notes, chunk(n[4], i));
        f.powerBack();
        Notes after(f);
        after.load();
        // Notes 3 and 4 never change. Note 5 is kept or not, and note 2 goes only if it is.
        for (int i = 2; i < 4; ++i) {
          const int s = slotHolding(f, n[i]);
          TEST_ASSERT_TRUE_MESSAGE(s >= 0 && sameSlot(base.mem, f.mem, s), what);
        }
        const bool in = slotHolding(f, n[4]) >= 0;
        TEST_ASSERT_TRUE_MESSAGE(in != (slotHolding(f, n[1]) >= 0), what);
        if (!in) TEST_ASSERT_TRUE_MESSAGE(sameSlot(base.mem, f.mem, slotHolding(f, n[1])), what);
        if (k == total) TEST_ASSERT_TRUE_MESSAGE(in, what);
        TEST_ASSERT_EQUAL_MESSAGE(KEPT, after.kept(), what);
        TEST_ASSERT_EQUAL_MESSAGE(KEPT, after.unread(), what);
      }
    }
  }
}

void test_power_cut_during_read_newest_keeps_every_note() {
  for (int torn = 0; torn < 2; ++torn) {
    std::vector<Note> n;
    FakeFlash f = full(n);
    const Bytes before = f.mem;
    Notes notes(f);
    notes.load();
    f.ops = 0;
    f.cutAt = 0;
    f.tornAllButLast = torn;
    TEST_ASSERT_FALSE(notes.readNewest());
    f.powerBack();
    Notes after(f);
    after.load();
    TEST_ASSERT_EQUAL_UINT8(KEPT, after.kept());
    TEST_ASSERT_TRUE(after.unread() >= KEPT - 1);
    for (int i = 1; i < 4; ++i) TEST_ASSERT_TRUE(slotHolding(f, n[i]) >= 0);
  }
}

void test_flash_failure_drops_only_the_note_in_progress() {
  std::vector<Note> n;
  const FakeFlash base = full(n);
  long total;
  {
    FakeFlash f = base;
    Notes notes(f);
    notes.load();
    f.ops = 0;
    sendNote(notes, n[4]);
    total = f.ops;
  }
  // The last op clears note 2's magic, after note 5 is kept: test_load_drops_the_oldest_of_four_kept_notes.
  for (long k = 0; k < total - 1; ++k) {
    char what[40];
    snprintf(what, sizeof what, "op %ld of %ld fails", k, total);
    FakeFlash f = base;
    Notes notes(f);
    notes.load();
    f.ops = 0;
    f.failAt = k;
    int failed = 0, completed = 0;
    for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
      const Took t = send(notes, chunk(n[4], i));
      failed += t == Took::FlashFailed;
      completed += t == Took::Complete;
    }
    TEST_ASSERT_EQUAL_MESSAGE(1, failed, what);
    TEST_ASSERT_EQUAL_MESSAGE(0, completed, what);
    for (int i = 1; i < 4; ++i) {
      const int s = slotHolding(f, n[i]);
      TEST_ASSERT_TRUE_MESSAGE(s >= 0 && sameSlot(base.mem, f.mem, s), what);
    }
    // The sender sends the note again, and it comes in.
    for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) completed += send(notes, chunk(n[4], i)) == Took::Complete;
    TEST_ASSERT_EQUAL_MESSAGE(1, completed, what);
    Notes after(f);
    after.load();
    TEST_ASSERT_EQUAL_MESSAGE(KEPT, after.kept(), what);
    for (int i = 2; i < 5; ++i) TEST_ASSERT_TRUE_MESSAGE(slotHolding(f, n[i]) >= 0, what);
  }
}

void test_failed_read_in_load_skips_only_that_slot() {
  std::vector<Note> n;
  FakeFlash f = full(n);
  TEST_ASSERT_EQUAL(1, slotHolding(f, n[1]));  // slot 0 held note 1, which went
  Notes notes(f);
  f.ops = 0;
  f.failAt = 1;  // slot 1's header, after slot 0's
  notes.load();
  TEST_ASSERT_EQUAL_UINT8(2, notes.kept());
}

// --- what a note coming in may cost the notes kept -------------------------------------------

static Note sentFour(Notes& notes, std::vector<Note>& n) {
  for (uint32_t s = 1; s <= 5; ++s) n.push_back(makeNote(s));
  for (int i = 0; i < 4; ++i) {
    pause();
    sendNote(notes, n[i]);
  }
  return n[4];
}

// The ids of the notes whose whole slot is in flash, in slot order.
static std::vector<uint32_t> keptInFlash(const FakeFlash& f, const std::vector<Note>& n) {
  std::vector<uint32_t> ids;
  for (const Note& note : n) {
    if (slotHolding(f, note) >= 0) ids.push_back(note.id);
  }
  return ids;
}

static void assertRamMatchesFlash(const Notes& notes, FakeFlash& f, const char* what) {
  Notes fresh(f);
  fresh.load();
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(fresh.kept(), notes.kept(), what);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(fresh.unread(), notes.unread(), what);
  TEST_ASSERT_EQUAL_HEX32_MESSAGE(fresh.readId(), notes.readId(), what);
}

void test_a_note_cut_off_with_every_place_full_keeps_every_kept_note() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  std::vector<Note> n;
  const Note cut = sentFour(notes, n);
  const std::vector<uint32_t> before = keptInFlash(f, n);
  const uint8_t kept = notes.kept();
  pause();
  for (uint16_t i = 0; i < 6; ++i) send(notes, chunk(cut, i));
  nowMs += NOTE_IDLE_MS;
  TEST_ASSERT_FALSE(notes.assembling(nowMs));
  TEST_ASSERT_TRUE_MESSAGE(before == keptInFlash(f, n), "a note that never completed lost a kept one");
  TEST_ASSERT_EQUAL_UINT8(kept, notes.kept());
  assertRamMatchesFlash(notes, f, "after the cut-off note");
}

// Chunk 0s, each with a fresh id, as fast as the Stick took them on PR #34 (18.1 a second), for an
// hour. A start may cost each sector one erase, so a start limit of 4 at once and then 1 every
// 5 minutes allows at most 4 + 12 erases of any sector in the hour.
void test_a_flood_of_note_starts_keeps_the_notes_and_wears_no_sector_past_16_an_hour() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  std::vector<Note> n;
  sentFour(notes, n);
  const std::vector<uint32_t> before = keptInFlash(f, n);
  const uint8_t kept = notes.kept();
  pause();
  pause();
  pause();
  pause();
  std::fill(f.sectorErases.begin(), f.sectorErases.end(), 0);
  Bytes m = chunk(makeNote(99), 0);
  const uint32_t start = nowMs;
  long sent = 0;
  for (double t = 0; t < 3600000.0; t += 1000.0 / 18.1, ++sent) {
    nowMs = start + static_cast<uint32_t>(t);
    const uint32_t id = 0x7F000000u + static_cast<uint32_t>(sent);
    for (int b = 0; b < 4; ++b) m[4 + b] = static_cast<uint8_t>(id >> 8 * b);
    send(notes, m);
  }
  const int most = *std::max_element(f.sectorErases.begin(), f.sectorErases.end());
  int total = 0, hit = 0;
  for (int e : f.sectorErases) {
    total += e;
    hit += e > 0;
  }
  printf("WEAR flood: %ld chunk 0s in 3600 s, %d erases, %d of %zu sectors hit, at most %d on one sector\n", sent,
         total, hit, f.sectorErases.size(), most);
  TEST_ASSERT_TRUE_MESSAGE(before == keptInFlash(f, n), "the flood lost a kept note");
  TEST_ASSERT_EQUAL_UINT8(kept, notes.kept());
  TEST_ASSERT_TRUE_MESSAGE(most <= 16, "a sector erased more than 16 times in an hour");
}

// Starts that never complete each erase the header sector of the slot they come into. Taken in
// turn, four of them land on four slots.
void test_note_starts_take_the_free_slots_in_turn() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  for (uint32_t s = 1; s <= 4; ++s) {
    send(notes, chunk(makeNote(s), 0));
    nowMs += NOTE_IDLE_MS;
  }
  for (int slot = 0; slot < SLOTS; ++slot) {
    char what[40];
    snprintf(what, sizeof what, "slot %d's header sector", slot);
    TEST_ASSERT_EQUAL_MESSAGE(1, f.sectorErases[slot * SLOT_BYTES / SECTOR], what);
  }
}

// The kept notes change only when a note completes: while one comes in, kept(), unread() and
// readId() hold, and RAM always says what flash does. On 879ab96 a note that started over a kept
// one left it kept in RAM while flash had lost it.
void test_kept_and_unread_change_only_when_a_note_completes() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  std::vector<Note> n;
  for (uint32_t s = 1; s <= 5; ++s) n.push_back(makeNote(s));
  sendNote(notes, n[0]);
  TEST_ASSERT_TRUE(notes.readNewest());
  pause();
  sendNote(notes, n[1]);
  pause();
  sendNote(notes, n[2]);
  TEST_ASSERT_EQUAL_UINT8(3, notes.kept());
  TEST_ASSERT_EQUAL_UINT8(2, notes.unread());
  TEST_ASSERT_EQUAL_HEX32(n[0].id, notes.readId());
  // A note cut off after chunk 2 leaves the next slot in turn, slot 0, holding note 1.
  pause();
  const Note cut = makeNote(9);
  for (uint16_t i = 0; i < 3; ++i) assertTook(Took::Stored, send(notes, chunk(cut, i)), "the cut-off note");
  nowMs += NOTE_IDLE_MS;
  TEST_ASSERT_EQUAL_UINT8(3, notes.kept());
  TEST_ASSERT_EQUAL_UINT8(2, notes.unread());
  assertRamMatchesFlash(notes, f, "after the cut-off note");
  for (int next = 3; next <= 4; ++next) {
    pause();
    const uint8_t unread = notes.unread();
    const uint32_t readId = notes.readId();
    for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) {
      char what[60];
      snprintf(what, sizeof what, "note %d, chunk %u", next + 1, static_cast<unsigned>(i));
      const Took t = send(notes, chunk(n[next], i));
      assertRamMatchesFlash(notes, f, what);
      if (t == Took::Complete) break;
      assertTook(Took::Stored, t, what);
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(3, notes.kept(), what);
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(unread, notes.unread(), what);
      TEST_ASSERT_EQUAL_HEX32_MESSAGE(readId, notes.readId(), what);
      TEST_ASSERT_TRUE_MESSAGE(slotHolding(f, n[next - 3]) >= 0, what);
    }
    // It completed: the oldest went, and with it the read note.
    TEST_ASSERT_EQUAL_UINT8(3, notes.kept());
    TEST_ASSERT_EQUAL_UINT8(3, notes.unread());
    TEST_ASSERT_EQUAL_HEX32(0, notes.readId());
    TEST_ASSERT_EQUAL(-1, slotHolding(f, n[next - 3]));
    TEST_ASSERT_TRUE(slotHolding(f, n[next]) >= 0);
  }
}

// --- the start limit ------------------------------------------------------------------------

// START_BURST chunk 0s with fresh ids, as fast as they come.
static void burst(Notes& notes, uint32_t from) {
  for (uint32_t s = 0; s < START_BURST; ++s) {
    assertTook(Took::Stored, send(notes, chunk(makeNote(from + s), 0)), "a start within the burst");
  }
}

static void assertRefusedUntouched(Notes& notes, FakeFlash& f, const Note& note, const char* what) {
  const Bytes before = f.mem;
  const long ops = f.ops;
  assertTook(Took::Throttled, send(notes, chunk(note, 0)), what);
  TEST_ASSERT_EQUAL_MESSAGE(ops, f.ops, what);
  TEST_ASSERT_TRUE_MESSAGE(before == f.mem, what);
}

void test_a_start_over_the_limit_touches_no_flash_and_no_note_coming_in() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  burst(notes, 100);
  const Note last = makeNote(100 + START_BURST - 1), next = makeNote(200);
  assertRefusedUntouched(notes, f, next, "the start after the burst");
  // The note coming in goes on, and the refused one never started.
  assertTook(Took::Stored, send(notes, chunk(last, 1)), "the last started note goes on");
  assertTook(Took::Orphan, send(notes, chunk(next, 1)), "the refused note never started");
  nowMs += START_EVERY_MS - 1;
  assertRefusedUntouched(notes, f, next, "1 ms before a start comes back");
  nowMs += 1;
  assertTook(Took::Stored, send(notes, chunk(next, 0)), "a start came back");
  assertRefusedUntouched(notes, f, makeNote(201), "the one start was used");
}

void test_the_start_limit_counts_across_millis_wrapping() {
  for (const uint32_t from : {0xFFFFFFFFu - START_EVERY_MS / 2, 0xFFFFFFFFu, 0xFFFFFFFFu - START_EVERY_MS + 1}) {
    FakeFlash f;
    Notes notes(f);
    notes.load();
    nowMs = from;
    burst(notes, 100);
    assertRefusedUntouched(notes, f, makeNote(200), "after the burst");
    nowMs += START_EVERY_MS - 1;
    assertRefusedUntouched(notes, f, makeNote(200), "1 ms early, across the wrap");
    nowMs += 1;
    assertTook(Took::Stored, send(notes, chunk(makeNote(200), 0)), "on time, across the wrap");
    // A long quiet time fills the limit again, and no further.
    nowMs += 10 * START_EVERY_MS;
    burst(notes, 300);
    assertRefusedUntouched(notes, f, makeNote(400), "after a full burst again");
  }
}

void test_twelve_starts_an_hour_after_the_burst() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  burst(notes, 100);
  int started = 0;
  for (uint32_t second = 1; second <= 3600; ++second) {  // a chunk 0 every second for an hour
    nowMs += 1000;
    started += send(notes, chunk(makeNote(1000 + second), 0)) == Took::Stored;
  }
  TEST_ASSERT_EQUAL(12, started);  // at 5, 10, ... 60 minutes
}

// Only a start that would erase counts. A redelivered note, kept or coming in, costs none.
void test_redeliveries_use_no_starts() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  const Note kept = makeNote(1), coming = makeNote(2);
  sendNote(notes, kept);
  for (uint16_t i = 0; i < 6; ++i) send(notes, chunk(coming, i));
  for (int round = 0; round < 10; ++round) {
    for (uint16_t i = 0; i < NOTE_CHUNKS; ++i) assertTook(Took::Duplicate, send(notes, chunk(kept, i)), "kept again");
    assertTook(Took::Duplicate, send(notes, chunk(coming, 0)), "coming in, again");
  }
  for (uint32_t s = 0; s + 2 < START_BURST; ++s) {
    assertTook(Took::Stored, send(notes, chunk(makeNote(10 + s), 0)), "the burst's other starts");
  }
  assertRefusedUntouched(notes, f, makeNote(20), "the burst is used");
}

// The limit lives in RAM: a reset or a deep sleep gives a full burst again (messages.h).
void test_a_reset_gives_a_full_burst() {
  FakeFlash f;
  Notes notes(f);
  notes.load();
  burst(notes, 100);
  assertRefusedUntouched(notes, f, makeNote(200), "after the burst");
  Notes after(f);
  after.load();
  burst(after, 300);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_is_zlibs);
  RUN_TEST(test_every_good_chunk_parses_to_its_fields);
  RUN_TEST(test_took_names);
  RUN_TEST(test_truncated_headers_are_too_short);
  RUN_TEST(test_oversized_chunks_are_too_long);
  RUN_TEST(test_wrong_kind_count_or_index_is_refused);
  RUN_TEST(test_id_0_is_refused);
  RUN_TEST(test_each_wrong_size_is_refused);
  RUN_TEST(test_whole_note_in_order_is_kept_after_load);
  RUN_TEST(test_slot_header_layout);
  RUN_TEST(test_every_order_after_chunk_0_completes_once_on_the_last_missing_chunk);
  RUN_TEST(test_duplicate_chunk_mid_note_rewrites_nothing);
  RUN_TEST(test_redelivery_after_completion_is_a_duplicate_with_no_erase);
  RUN_TEST(test_wrong_crc_in_the_header_is_bad_crc);
  RUN_TEST(test_one_data_byte_flipped_is_bad_crc);
  RUN_TEST(test_crc_is_read_back_from_flash);
  RUN_TEST(test_same_id_with_another_crc_mid_note_is_a_conflict);
  RUN_TEST(test_missing_chunk_never_completes);
  RUN_TEST(test_a_fourth_note_replaces_the_oldest_once_it_completes);
  RUN_TEST(test_load_drops_the_oldest_of_four_kept_notes);
  RUN_TEST(test_two_notes_interleaved_both_complete);
  RUN_TEST(test_a_third_note_drops_the_least_heard);
  RUN_TEST(test_with_every_place_full_a_second_note_drops_the_first_not_a_kept_one);
  RUN_TEST(test_chunks_after_a_reset_mid_note_erase_no_kept_note);
  RUN_TEST(test_a_note_idle_for_NOTE_IDLE_MS_is_dropped);
  RUN_TEST(test_each_chunk_restarts_the_idle_time);
  RUN_TEST(test_a_dropped_note_frees_its_slot_for_the_next);
  RUN_TEST(test_read_newest_marks_newest_first_and_survives_load);
  RUN_TEST(test_load_keeps_only_whole_slots);
  RUN_TEST(test_random_header_flips_never_complete_a_wrong_note);
  RUN_TEST(test_power_cut_at_every_operation_keeps_the_other_notes);
  RUN_TEST(test_power_cut_during_read_newest_keeps_every_note);
  RUN_TEST(test_flash_failure_drops_only_the_note_in_progress);
  RUN_TEST(test_failed_read_in_load_skips_only_that_slot);
  RUN_TEST(test_a_note_cut_off_with_every_place_full_keeps_every_kept_note);
  RUN_TEST(test_a_flood_of_note_starts_keeps_the_notes_and_wears_no_sector_past_16_an_hour);
  RUN_TEST(test_note_starts_take_the_free_slots_in_turn);
  RUN_TEST(test_kept_and_unread_change_only_when_a_note_completes);
  RUN_TEST(test_a_start_over_the_limit_touches_no_flash_and_no_note_coming_in);
  RUN_TEST(test_the_start_limit_counts_across_millis_wrapping);
  RUN_TEST(test_twelve_starts_an_hour_after_the_burst);
  RUN_TEST(test_redeliveries_use_no_starts);
  RUN_TEST(test_a_reset_gives_a_full_burst);
  return UNITY_END();
}
