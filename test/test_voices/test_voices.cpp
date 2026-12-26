// Native unit tests for voice messages from the phone (ARCHITECTURE.md section 17, milestone 15b):
// pio test -e native. Run under AddressSanitizer, on the same fake NOR flash as test_messages.
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include <algorithm>
#include <random>
#include <vector>
#include "../test_messages/fake_flash.h"
#include "adpcm.h"
#include "messages.h"

static uint32_t nowMs;  // the millis() each take() gets
constexpr uint32_t AT = 1797195600;

void setUp() { nowMs = 1000; }
void tearDown() {}

struct Voice {
  uint32_t id;
  uint32_t crc;
  Bytes bytes;
  uint8_t chunks() const { return static_cast<uint8_t>((bytes.size() + CHUNK_DATA_MAX - 1) / CHUNK_DATA_MAX); }
  uint8_t sectors() const { return static_cast<uint8_t>((SLOT_HEADER + bytes.size() + SECTOR - 1) / SECTOR); }
};

// A clip of `samples` at 12 kHz: a real header, then bytes from a seed. Any bytes decode to a sound.
static Voice makeVoice(uint32_t seed, uint32_t samples) {
  Voice v{0xB0000000u | seed, 0, Bytes(clipBytes(samples))};
  uint32_t x = seed * 2654435761u + 7;
  for (uint8_t& b : v.bytes) b = static_cast<uint8_t>(xorshift(x) >> 24);
  const uint32_t head[3] = {CLIP_MAGIC, 12000, samples};
  for (int i = 0; i < 12; ++i) v.bytes[i] = static_cast<uint8_t>(head[i / 4] >> 8 * (i % 4));
  v.crc = crc32(v.bytes.data(), v.bytes.size());
  return v;
}

static const uint8_t* d(const Voice& v) { return v.bytes.data(); }

// Sizes in sectors, with the 32-byte slot header: 2, 8 (half the region), 9, and 16 (the longest).
constexpr uint32_t SHORT = 20 * ADPCM_BLOCK_SAMPLES;        // 5,132 B, 6 chunks, 2 sectors
constexpr uint32_t HALF = 127 * ADPCM_BLOCK_SAMPLES;        // 32,524 B, 32 chunks, 8 sectors
constexpr uint32_t NINE = 140 * ADPCM_BLOCK_SAMPLES;        // 35,852 B, 36 chunks, 9 sectors
constexpr uint32_t LONGEST = 255 * ADPCM_BLOCK_SAMPLES + 416;  // 65,504 B, 64 chunks, 16 sectors

static Bytes rawChunk(uint8_t kind, uint8_t count, uint16_t index, uint32_t id, uint32_t crc, const uint8_t* data,
                      size_t size) {
  Bytes m = {kind, count, static_cast<uint8_t>(index), static_cast<uint8_t>(index >> 8)};
  for (uint32_t v : {id, crc})
    for (int i = 0; i < 4; ++i) m.push_back(static_cast<uint8_t>(v >> 8 * i));
  m.insert(m.end(), data, data + size);
  return m;
}

// Chunk i as the page sends it, through the same builder the test hook's v uses.
static Bytes chunk(const Voice& v, uint16_t index) {
  Bytes m(CHUNK_MAX);
  m.resize(msgChunk(MsgKind::Voice, v.bytes.data(), v.bytes.size(), v.id, index, m.data()));
  return m;
}

static Took send(Voices& voices, const Bytes& m) { return voices.take(m.data(), m.size(), AT, nowMs); }

static void assertTook(Took want, Took got, const char* what) {
  if (want != got) {
    char msg[200];
    snprintf(msg, sizeof msg, "want %s, got %s: %s", tookName(want), tookName(got), what);
    TEST_FAIL_MESSAGE(msg);
  }
}

static std::vector<uint16_t> inOrder(const Voice& v) {
  std::vector<uint16_t> order(v.chunks());
  for (uint16_t i = 0; i < order.size(); ++i) order[i] = i;
  return order;
}

static void sendVoice(Voices& voices, const Voice& v) {
  const std::vector<uint16_t> order = inOrder(v);
  for (size_t i = 0; i < order.size(); ++i) {
    char what[60];
    snprintf(what, sizeof what, "voice %08x, chunk %u of %zu", static_cast<unsigned>(v.id),
             static_cast<unsigned>(order[i]), order.size());
    assertTook(i + 1 < order.size() ? Took::Stored : Took::Complete, send(voices, chunk(v, order[i])), what);
  }
}

static uint32_t get32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

// The voice's bytes are where kept() says, under a whole header of its own.
static bool holds(const FakeFlash& f, const Voices& voices, const Voice& v) {
  const std::optional<Voices::Where> w = voices.kept();
  if (!w || w->length != v.bytes.size() || voices.keptId() != v.id) return false;
  const uint8_t* h = &f.mem[w->at - SLOT_HEADER];
  return get32(h) == VOICE_MAGIC && get32(h + 8) == v.id && get32(h + 16) == v.bytes.size() && h[24] == 2 &&
         memcmp(&f.mem[w->at], v.bytes.data(), v.bytes.size()) == 0;
}

// A fresh Voices on the same flash, as after a reset.
static Voices reloaded(FakeFlash& f) {
  Voices after(f);
  after.load();
  return after;
}

// --- the chunk ------------------------------------------------------------------------------

void test_the_builder_makes_chunks_both_parsers_take() {
  const Voice v = makeVoice(1, SHORT);
  for (uint16_t i = 0; i < v.chunks(); ++i) {
    const Bytes m = chunk(v, i);
    const auto got = parseVoiceChunk(m.data(), m.size());
    TEST_ASSERT_TRUE(std::holds_alternative<MsgChunk>(got));
    const MsgChunk& c = std::get<MsgChunk>(got);
    TEST_ASSERT_EQUAL(MsgKind::Voice, c.kind);
    TEST_ASSERT_EQUAL_UINT8(6, c.count);
    TEST_ASSERT_EQUAL_UINT16(i, c.index);
    TEST_ASSERT_EQUAL_HEX32(v.id, c.id);
    TEST_ASSERT_EQUAL_HEX32(v.crc, c.crc);
    TEST_ASSERT_EQUAL_size_t(i < 5 ? 1024 : 5132 - 5 * 1024, c.size);
    TEST_ASSERT_EQUAL_MEMORY(v.bytes.data() + i * 1024, c.data, c.size);
  }
  // A note through the same builder is what parseChunk() takes.
  Bytes note(NOTE_BYTES, 0x5A);
  Bytes m(CHUNK_MAX);
  m.resize(msgChunk(MsgKind::Note, note.data(), note.size(), 9, 12, m.data()));
  const MsgChunk c = std::get<MsgChunk>(parseChunk(m.data(), m.size()));
  TEST_ASSERT_EQUAL_UINT8(NOTE_CHUNKS, c.count);
  TEST_ASSERT_EQUAL_size_t(416, c.size);
  TEST_ASSERT_EQUAL_HEX32(crc32(note.data(), note.size()), c.crc);
}

// Refused on its own and through Voices, which must not touch the flash for it.
static void assertRefused(Took want, const Bytes& m, const char* what) {
  const auto parsed = parseVoiceChunk(m.data(), m.size());
  if (std::holds_alternative<Took>(parsed)) assertTook(want, std::get<Took>(parsed), what);
  FakeFlash f;
  Voices voices(f);
  assertTook(want, send(voices, m), what);
  TEST_ASSERT_EQUAL_MESSAGE(0, f.ops, what);
  TEST_ASSERT_FALSE_MESSAGE(voices.assembling(nowMs), what);
}

void test_each_malformed_chunk_is_refused_with_no_flash_touched() {
  const Voice v = makeVoice(1, SHORT);
  const Bytes c0 = chunk(v, 0);
  const uint8_t* d = v.bytes.data();
  for (size_t n = 0; n < CHUNK_HEADER; ++n) assertRefused(Took::TooShort, Bytes(c0.begin(), c0.begin() + n), "short");
  Bytes big = c0;
  big.push_back(0);
  assertRefused(Took::TooLong, big, "1037 bytes");
  for (uint8_t kind : {0, 1, 3, 255}) assertRefused(Took::BadKind, rawChunk(kind, 6, 0, v.id, v.crc, d, 1024), "kind");
  for (uint8_t count : {0, 65, 255}) assertRefused(Took::BadCount, rawChunk(2, count, 0, v.id, v.crc, d, 1024), "count");
  for (uint16_t index : {6, 64, 65535}) assertRefused(Took::BadIndex, rawChunk(2, 6, index, v.id, v.crc, d, 12), "index");
  assertRefused(Took::BadSize, rawChunk(2, 6, 0, v.id, v.crc, d, 1023), "a chunk but the last, short");
  assertRefused(Took::BadSize, rawChunk(2, 6, 5, v.id, v.crc, d, 0), "an empty last chunk");
  assertRefused(Took::BadId, rawChunk(2, 6, 0, 0, v.crc, d, 1024), "id 0");
}

void test_a_chunk_0_that_is_not_a_clips_start_is_refused_with_no_flash_touched() {
  const Voice v = makeVoice(1, SHORT);
  Bytes bad = v.bytes;
  bad[0] = 'X';
  assertRefused(Took::BadClip, rawChunk(2, 6, 0, v.id, v.crc, bad.data(), 1024), "magic");
  bad = v.bytes;
  bad[4] = 0x3F;  // a rate of 7,999 Hz
  bad[5] = 0x1F;
  assertRefused(Took::BadClip, rawChunk(2, 6, 0, v.id, v.crc, bad.data(), 1024), "rate");
  bad = v.bytes;
  memset(&bad[8], 0, 4);
  assertRefused(Took::BadClip, rawChunk(2, 6, 0, v.id, v.crc, bad.data(), 1024), "no samples");
  // One byte more than the region holds: two samples more, since the last nibble pads to a byte.
  const Voice over = makeVoice(2, LONGEST + 2);
  TEST_ASSERT_EQUAL(VOICE_CLIP_MAX + 1, over.bytes.size());
  assertRefused(Took::BadClip, rawChunk(2, 64, 0, over.id, over.crc, over.bytes.data(), 1024), "a clip too long");
  assertRefused(Took::BadClip, rawChunk(2, 1, 0, v.id, v.crc, v.bytes.data(), 11), "a header cut short");
  // The count and the last chunk's size must be the clip's.
  assertRefused(Took::BadCount, rawChunk(2, 7, 0, v.id, v.crc, d(v), 1024), "a count of 7 for 6");
  const Voice tiny = makeVoice(3, 100);  // 62 B: one chunk
  assertRefused(Took::BadSize, rawChunk(2, 1, 0, tiny.id, tiny.crc, tiny.bytes.data(), 61), "a one-chunk clip cut short");
}

// --- a voice kept ----------------------------------------------------------------------------

void test_a_voice_sent_in_order_is_kept_and_survives_a_reset() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  TEST_ASSERT_EQUAL_HEX32(0, voices.keptId());
  TEST_ASSERT_FALSE(voices.kept().has_value());
  const Voice v = makeVoice(1, SHORT);
  sendVoice(voices, v);
  TEST_ASSERT_TRUE(holds(f, voices, v));
  TEST_ASSERT_EQUAL_HEX32(0, voices.heardId());
  const Voices after = reloaded(f);
  TEST_ASSERT_TRUE(holds(f, after, v));
  TEST_ASSERT_EQUAL_HEX32(0, after.heardId());
  // The slot header: `at` is the Stick's clock, `read` 0xFF until heard.
  const uint8_t* h = &f.mem[after.kept()->at - SLOT_HEADER];
  TEST_ASSERT_EQUAL_HEX32(AT, get32(h + 20));
  TEST_ASSERT_EQUAL_HEX8(0xFF, h[25]);
}

void test_the_longest_voice_of_64_chunks_is_kept() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice v = makeVoice(1, LONGEST);
  TEST_ASSERT_EQUAL(VOICE_CLIP_MAX, v.bytes.size());
  TEST_ASSERT_EQUAL(64, v.chunks());
  sendVoice(voices, v);
  TEST_ASSERT_TRUE(holds(f, voices, v));
  TEST_ASSERT_TRUE(holds(f, reloaded(f), v));
}

void test_every_order_after_chunk_0_completes_once_on_the_last_missing_chunk() {
  std::mt19937 rng(15);
  const Voice v = makeVoice(4, NINE);
  for (int round = 0; round < 20; ++round) {
    std::vector<uint16_t> order = inOrder(v);
    std::shuffle(order.begin() + 1, order.end(), rng);
    FakeFlash f;
    Voices voices(f);
    voices.load();
    for (size_t i = 0; i < order.size(); ++i) {
      assertTook(i + 1 < order.size() ? Took::Stored : Took::Complete, send(voices, chunk(v, order[i])), "shuffled");
      TEST_ASSERT_EQUAL_HEX32(i + 1 < order.size() ? 0 : v.id, voices.keptId());
    }
    TEST_ASSERT_TRUE(holds(f, reloaded(f), v));
  }
}

void test_orphans_duplicates_and_conflicts_write_nothing() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice v = makeVoice(1, SHORT);
  // A chunk with no chunk 0 before it: the broker sent it again after a reset.
  f.ops = 0;
  for (uint16_t i = 1; i < v.chunks(); ++i) assertTook(Took::Orphan, send(voices, chunk(v, i)), "orphan");
  TEST_ASSERT_EQUAL(0, f.ops);
  send(voices, chunk(v, 0));
  send(voices, chunk(v, 1));
  const int writes = f.writes, erases = f.erases;
  assertTook(Took::Duplicate, send(voices, chunk(v, 1)), "chunk 1 again");
  Bytes other = chunk(v, 2);
  other[8] ^= 1;
  assertTook(Took::Conflict, send(voices, other), "the same id with another CRC");
  TEST_ASSERT_EQUAL(writes, f.writes);
  TEST_ASSERT_EQUAL(erases, f.erases);
  for (uint16_t i = 2; i < v.chunks(); ++i) send(voices, chunk(v, i));
  TEST_ASSERT_TRUE(holds(f, voices, v));
  // The kept voice delivered again, from chunk 0: no erase, no write.
  const long ops = f.ops;
  for (uint16_t i = 0; i < v.chunks(); ++i) assertTook(Took::Duplicate, send(voices, chunk(v, i)), "kept, again");
  TEST_ASSERT_EQUAL(ops, f.ops);
}

void test_a_last_chunk_of_the_wrong_size_is_refused() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice v = makeVoice(1, SHORT);
  for (uint16_t i = 0; i + 1 < v.chunks(); ++i) send(voices, chunk(v, i));
  const int writes = f.writes;
  Bytes last = chunk(v, 5);
  last.push_back(0);
  assertTook(Took::BadSize, send(voices, last), "a byte long");
  last.resize(last.size() - 2);
  assertTook(Took::BadSize, send(voices, last), "a byte short");
  TEST_ASSERT_EQUAL(writes, f.writes);
  assertTook(Took::Complete, send(voices, chunk(v, 5)), "the right one");
}

void test_a_wrong_crc_completes_nothing_and_keeps_the_kept_voice() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice a = makeVoice(1, SHORT);
  sendVoice(voices, a);
  Voice b = makeVoice(2, SHORT);
  b.bytes[100] ^= 0x40;  // the CRC in the header is the unchanged bytes'
  for (uint16_t i = 0; i < b.chunks(); ++i) {
    Bytes m = chunk(b, i);
    for (int k = 0; k < 4; ++k) m[8 + k] = static_cast<uint8_t>(b.crc >> 8 * k);
    assertTook(i + 1 < b.chunks() ? Took::Stored : Took::BadCrc, send(voices, m), "bad crc");
  }
  TEST_ASSERT_TRUE(holds(f, voices, a));
  TEST_ASSERT_TRUE(holds(f, reloaded(f), a));
}

// --- a new voice and the kept one ------------------------------------------------------------

void test_a_new_voice_replaces_the_kept_one_only_when_it_completes() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice a = makeVoice(1, HALF), b = makeVoice(2, HALF);
  sendVoice(voices, a);
  TEST_ASSERT_TRUE(voices.markHeard());
  const Bytes kept = f.mem;
  for (uint16_t i = 0; i + 1 < b.chunks(); ++i) {
    send(voices, chunk(b, i));
    TEST_ASSERT_TRUE(holds(f, voices, a));
    TEST_ASSERT_EQUAL_HEX32(a.id, voices.heardId());
    TEST_ASSERT_EQUAL_MEMORY(&kept[0], &f.mem[0], a.sectors() * SECTOR);  // a's sectors untouched
  }
  assertTook(Took::Complete, send(voices, chunk(b, b.chunks() - 1)), "b's last");
  TEST_ASSERT_TRUE(holds(f, voices, b));
  TEST_ASSERT_EQUAL_HEX32(0, voices.heardId());  // she hasn't heard b
  const Voices after = reloaded(f);
  TEST_ASSERT_TRUE(holds(f, after, b));
  TEST_ASSERT_EQUAL_HEX32(0, get32(&f.mem[0]));  // a's magic cleared, with no erase
}

void test_a_voice_cut_off_keeps_the_kept_one_whole() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice a = makeVoice(1, HALF), b = makeVoice(2, HALF);
  sendVoice(voices, a);
  const Bytes kept = f.mem;
  for (uint16_t i = 0; i < 20; ++i) send(voices, chunk(b, i));
  TEST_ASSERT_TRUE(voices.assembling(nowMs));
  nowMs += NOTE_IDLE_MS;
  TEST_ASSERT_FALSE(voices.assembling(nowMs));
  assertTook(Took::Orphan, send(voices, chunk(b, 20)), "after the idle time");
  TEST_ASSERT_TRUE(holds(f, voices, a));
  TEST_ASSERT_TRUE(holds(f, reloaded(f), a));
  TEST_ASSERT_EQUAL_MEMORY(&kept[0], &f.mem[0], a.sectors() * SECTOR);
}

void test_each_new_voice_goes_at_the_other_end_from_the_kept_one() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice a = makeVoice(1, SHORT), b = makeVoice(2, NINE), c = makeVoice(3, HALF);
  sendVoice(voices, a);
  TEST_ASSERT_EQUAL(SLOT_HEADER, voices.kept()->at);  // nothing kept: the bottom
  sendVoice(voices, b);
  TEST_ASSERT_EQUAL((VOICE_SECTORS - b.sectors()) * SECTOR + SLOT_HEADER, voices.kept()->at);  // the top
  sendVoice(voices, c);
  TEST_ASSERT_EQUAL(SLOT_HEADER, voices.kept()->at);
  TEST_ASSERT_TRUE(holds(f, reloaded(f), c));
}

// b at the bottom, 9 sectors, reaches into a's at the top, from sector 7: a goes at the erase of
// sector 7, not before. Then b completes alone. Had b been cut off after it, nothing would be kept.
void test_a_long_voice_drops_the_kept_one_only_when_its_erases_reach_it() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice x = makeVoice(1, SHORT), a = makeVoice(2, NINE), b = makeVoice(3, NINE);
  sendVoice(voices, x);
  sendVoice(voices, a);  // at the top: sectors 7 to 15
  TEST_ASSERT_EQUAL(7 * SECTOR + SLOT_HEADER, voices.kept()->at);
  for (uint16_t i = 0; i < b.chunks(); ++i) {
    const uint32_t end = SLOT_HEADER + (i + 1) * CHUNK_DATA_MAX;  // past this chunk's last byte
    const bool reached = end > 7 * SECTOR;
    send(voices, chunk(b, i));
    if (i + 1 < b.chunks()) TEST_ASSERT_EQUAL_HEX32(reached ? 0 : a.id, voices.keptId());
  }
  TEST_ASSERT_TRUE(holds(f, voices, b));
  TEST_ASSERT_TRUE(holds(f, reloaded(f), b));

  // Cut off once it reached a: nothing is kept, after a reset too.
  FakeFlash g;
  Voices cut(g);
  cut.load();
  sendVoice(cut, x);
  sendVoice(cut, a);
  for (uint16_t i = 0; i < 30; ++i) send(cut, chunk(b, i));
  TEST_ASSERT_EQUAL_HEX32(0, cut.keptId());
  TEST_ASSERT_EQUAL_HEX32(0, reloaded(g).keptId());
}

void test_a_new_chunk_0_takes_over_the_voice_coming_in() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice b = makeVoice(2, SHORT), c = makeVoice(3, SHORT);
  for (uint16_t i = 0; i < 3; ++i) send(voices, chunk(b, i));
  sendVoice(voices, c);
  for (uint16_t i = 3; i < b.chunks(); ++i) assertTook(Took::Orphan, send(voices, chunk(b, i)), "b's rest");
  TEST_ASSERT_TRUE(holds(f, voices, c));
}

// --- power cuts and failures -----------------------------------------------------------------

void test_a_power_cut_at_every_operation_leaves_one_whole_voice() {
  FakeFlash base;
  const Voice a = makeVoice(1, HALF), b = makeVoice(2, HALF);
  {
    Voices voices(base);
    voices.load();
    sendVoice(voices, a);
  }
  long total;
  {
    FakeFlash f = base;
    Voices voices(f);
    voices.load();
    f.ops = 0;
    sendVoice(voices, b);
    total = f.ops;
  }
  for (int torn = 0; torn < 2; ++torn) {
    for (long k = 0; k <= total; ++k) {
      char what[60];
      snprintf(what, sizeof what, "cut at op %ld of %ld, torn %d", k, total, torn);
      FakeFlash f = base;
      Voices voices(f);
      voices.load();
      f.ops = 0;
      f.cutAt = k;
      f.tornAllButLast = torn;
      for (uint16_t i = 0; i < b.chunks(); ++i) send(voices, chunk(b, i));
      f.powerBack();
      const Voices after = reloaded(f);
      const bool newer = holds(f, after, b);
      TEST_ASSERT_TRUE_MESSAGE(newer || holds(f, after, a), what);
      if (!newer) TEST_ASSERT_EQUAL_MEMORY_MESSAGE(&base.mem[0], &f.mem[0], a.sectors() * SECTOR, what);
      if (k == total) TEST_ASSERT_TRUE_MESSAGE(newer, what);
    }
  }
}

// The new voice's header is in, and the write that clears the old one's magic fails: both are whole
// in flash, and load() keeps the newer, and clears the older for good.
void test_two_whole_voices_after_a_power_cut_keep_the_newer() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice a = makeVoice(1, HALF), b = makeVoice(2, HALF);
  sendVoice(voices, a);
  f.ops = 0;
  sendVoice(voices, b);
  const long total = f.ops;  // the last op clears a's magic
  FakeFlash g;
  Voices again(g);
  again.load();
  sendVoice(again, a);
  g.ops = 0;
  g.failAt = total - 1;
  sendVoice(again, b);
  g.powerBack();
  TEST_ASSERT_EQUAL_HEX32(VOICE_MAGIC, get32(&g.mem[0]));  // a is still whole
  const Voices after = reloaded(g);
  TEST_ASSERT_TRUE(holds(g, after, b));
  TEST_ASSERT_EQUAL_HEX32(0, get32(&g.mem[0]));
  TEST_ASSERT_TRUE(holds(g, reloaded(g), b));
}

// A voice header as Voices writes it, with a high seq, over the 32 bytes at h. Its CRC is of the
// `length` bytes that follow it.
static void plantHeader(uint8_t* h, uint32_t id, uint32_t length) {
  const uint32_t fields[6] = {VOICE_MAGIC, 0x7FFFFFFF, id, crc32(h + SLOT_HEADER, length), length, AT};
  memset(h, 0xFF, SLOT_HEADER);
  for (int i = 0; i < 24; ++i) h[i] = static_cast<uint8_t>(fields[i / 4] >> 8 * (i % 4));
  h[24] = static_cast<uint8_t>(MsgKind::Voice);
}

// R9: a clip whose bytes hold a valid header at a sector start, placed where a voice ending at the
// last sector would start. At the next boot it is part of the kept voice, not a second, newer one.
void test_a_header_planted_inside_a_kept_clip_is_not_a_voice() {
  Voice v = makeVoice(1, LONGEST);  // all 16 sectors, from sector 0
  constexpr uint32_t SECTOR_AT = 12, LENGTH = 13000;  // 4 sectors: it would end at the last one
  plantHeader(&v.bytes[SECTOR_AT * SECTOR - SLOT_HEADER], 0xBAD, LENGTH);
  v.crc = crc32(v.bytes.data(), v.bytes.size());
  FakeFlash f;
  Voices voices(f);
  voices.load();
  sendVoice(voices, v);
  TEST_ASSERT_TRUE(holds(f, voices, v));
  const Voices after = reloaded(f);
  TEST_ASSERT_TRUE(holds(f, after, v));
  TEST_ASSERT_EQUAL_HEX32(VOICE_MAGIC, get32(&f.mem[0]));
}

// A whole header where no voice can start (not sector 0, and not ending at the last sector), as an
// old clip's bytes may leave, is not a voice. One that ends at the last sector is.
void test_only_a_header_where_a_voice_can_start_is_read() {
  FakeFlash f;
  plantHeader(&f.mem[5 * SECTOR], 0xBAD, 1000);
  TEST_ASSERT_EQUAL_HEX32(0, reloaded(f).keptId());
  plantHeader(&f.mem[15 * SECTOR], 0x600D, 1000);
  TEST_ASSERT_EQUAL_HEX32(0x600D, reloaded(f).keptId());
}

void test_a_flash_failure_drops_only_the_voice_coming_in() {
  FakeFlash base;
  const Voice a = makeVoice(1, SHORT), b = makeVoice(2, SHORT);
  {
    Voices voices(base);
    voices.load();
    sendVoice(voices, a);
  }
  long total;
  {
    FakeFlash f = base;
    Voices voices(f);
    voices.load();
    f.ops = 0;
    sendVoice(voices, b);
    total = f.ops;
  }
  for (long k = 0; k + 1 < total; ++k) {  // every op before a's magic is cleared
    char what[60];
    snprintf(what, sizeof what, "op %ld of %ld fails", k, total);
    FakeFlash f = base;
    Voices voices(f);
    voices.load();
    f.ops = 0;
    f.failAt = k;
    bool failed = false;
    for (uint16_t i = 0; i < b.chunks(); ++i) failed |= send(voices, chunk(b, i)) == Took::FlashFailed;
    TEST_ASSERT_TRUE_MESSAGE(failed, what);
    TEST_ASSERT_TRUE_MESSAGE(holds(f, voices, a), what);
    TEST_ASSERT_TRUE_MESSAGE(holds(f, reloaded(f), a), what);
  }
}

// --- heard ---------------------------------------------------------------------------------

void test_heard_marks_the_kept_voice_and_survives_a_reset_until_a_new_one() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  TEST_ASSERT_FALSE(voices.markHeard());  // none kept
  const Voice a = makeVoice(1, SHORT), b = makeVoice(2, SHORT);
  sendVoice(voices, a);
  TEST_ASSERT_EQUAL_HEX32(0, voices.heardId());
  TEST_ASSERT_TRUE(voices.markHeard());
  TEST_ASSERT_EQUAL_HEX32(a.id, voices.heardId());
  const int writes = f.writes;
  TEST_ASSERT_TRUE(voices.markHeard());  // again: already heard, no write
  TEST_ASSERT_EQUAL(writes, f.writes);
  Voices after = reloaded(f);
  TEST_ASSERT_EQUAL_HEX32(a.id, after.heardId());
  TEST_ASSERT_TRUE(holds(f, after, a));  // the heard byte is outside the CRC
  sendVoice(after, b);
  TEST_ASSERT_EQUAL_HEX32(b.id, after.keptId());
  TEST_ASSERT_EQUAL_HEX32(0, after.heardId());
  TEST_ASSERT_EQUAL_HEX32(0, reloaded(f).heardId());
}

void test_a_failed_heard_write_leaves_it_unheard() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  sendVoice(voices, makeVoice(1, SHORT));
  f.failAt = f.ops;
  TEST_ASSERT_FALSE(voices.markHeard());
  TEST_ASSERT_EQUAL_HEX32(0, voices.heardId());
}

// --- the start limit and the check-in --------------------------------------------------------

// A chunk 0 with a fresh id every second for an hour, on USB: 4 start, then 1 every 5 minutes. Each
// start erases one sector, so no sector is erased past 16 times in the hour, and the kept voice stays.
void test_a_flood_of_voice_starts_wears_no_sector_past_16_an_hour() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice a = makeVoice(1, SHORT);
  sendVoice(voices, a);
  std::fill(f.sectorErases.begin(), f.sectorErases.end(), 0);
  int started = 0;
  for (uint32_t second = 1; second <= 3600; ++second) {
    nowMs += 1000;
    const Voice v = makeVoice(1000 + second, SHORT);
    const long ops = f.ops;
    const Took took = send(voices, chunk(v, 0));
    if (took == Took::Throttled) TEST_ASSERT_EQUAL(ops, f.ops);
    started += took == Took::Stored;
  }
  TEST_ASSERT_EQUAL(START_BURST - 1 + 12, started);  // a's start took one of the burst; then 5, 10, ... 60 min
  TEST_ASSERT_TRUE(*std::max_element(f.sectorErases.begin(), f.sectorErases.end()) <= 16);
  TEST_ASSERT_TRUE(holds(f, voices, a));
}

void test_assembling_and_flowing_follow_the_chunks() {
  FakeFlash f;
  Voices voices(f);
  voices.load();
  const Voice v = makeVoice(1, SHORT);
  TEST_ASSERT_FALSE(voices.assembling(nowMs));
  TEST_ASSERT_FALSE(voices.flowing(nowMs));
  send(voices, chunk(v, 0));
  TEST_ASSERT_TRUE(voices.flowing(nowMs + VOICE_FLOW_MS - 1));
  TEST_ASSERT_FALSE(voices.flowing(nowMs + VOICE_FLOW_MS));
  TEST_ASSERT_TRUE(voices.assembling(nowMs + VOICE_FLOW_MS));
  TEST_ASSERT_TRUE(voices.assembling(nowMs + NOTE_IDLE_MS - 1));
  TEST_ASSERT_FALSE(voices.assembling(nowMs + NOTE_IDLE_MS));
  nowMs += 4000;
  send(voices, chunk(v, 1));  // each chunk restarts both
  TEST_ASSERT_TRUE(voices.flowing(nowMs + VOICE_FLOW_MS - 1));
  for (uint16_t i = 2; i < v.chunks(); ++i) send(voices, chunk(v, i));
  TEST_ASSERT_FALSE(voices.assembling(nowMs));
  TEST_ASSERT_FALSE(voices.flowing(nowMs));
}

// Notes and the voice keep their own limits: a burst of notes leaves the voice its starts.
void test_notes_and_the_voice_have_their_own_start_limits() {
  FakeFlash nf, vf;
  Notes notes(nf);
  Voices voices(vf);
  notes.load();
  voices.load();
  for (uint32_t i = 0; i < START_BURST; ++i) {
    Bytes note(NOTE_BYTES, static_cast<uint8_t>(i));
    Bytes m(CHUNK_MAX);
    m.resize(msgChunk(MsgKind::Note, note.data(), note.size(), 100 + i, 0, m.data()));
    notes.take(m.data(), m.size(), AT, nowMs);
  }
  sendVoice(voices, makeVoice(1, SHORT));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_builder_makes_chunks_both_parsers_take);
  RUN_TEST(test_each_malformed_chunk_is_refused_with_no_flash_touched);
  RUN_TEST(test_a_chunk_0_that_is_not_a_clips_start_is_refused_with_no_flash_touched);
  RUN_TEST(test_a_voice_sent_in_order_is_kept_and_survives_a_reset);
  RUN_TEST(test_the_longest_voice_of_64_chunks_is_kept);
  RUN_TEST(test_every_order_after_chunk_0_completes_once_on_the_last_missing_chunk);
  RUN_TEST(test_orphans_duplicates_and_conflicts_write_nothing);
  RUN_TEST(test_a_last_chunk_of_the_wrong_size_is_refused);
  RUN_TEST(test_a_wrong_crc_completes_nothing_and_keeps_the_kept_voice);
  RUN_TEST(test_a_new_voice_replaces_the_kept_one_only_when_it_completes);
  RUN_TEST(test_a_voice_cut_off_keeps_the_kept_one_whole);
  RUN_TEST(test_each_new_voice_goes_at_the_other_end_from_the_kept_one);
  RUN_TEST(test_a_long_voice_drops_the_kept_one_only_when_its_erases_reach_it);
  RUN_TEST(test_a_new_chunk_0_takes_over_the_voice_coming_in);
  RUN_TEST(test_a_power_cut_at_every_operation_leaves_one_whole_voice);
  RUN_TEST(test_two_whole_voices_after_a_power_cut_keep_the_newer);
  RUN_TEST(test_a_header_planted_inside_a_kept_clip_is_not_a_voice);
  RUN_TEST(test_only_a_header_where_a_voice_can_start_is_read);
  RUN_TEST(test_a_flash_failure_drops_only_the_voice_coming_in);
  RUN_TEST(test_heard_marks_the_kept_voice_and_survives_a_reset_until_a_new_one);
  RUN_TEST(test_a_failed_heard_write_leaves_it_unheard);
  RUN_TEST(test_a_flood_of_voice_starts_wears_no_sector_past_16_an_hour);
  RUN_TEST(test_assembling_and_flowing_follow_the_chunks);
  RUN_TEST(test_notes_and_the_voice_have_their_own_start_limits);
  return UNITY_END();
}
