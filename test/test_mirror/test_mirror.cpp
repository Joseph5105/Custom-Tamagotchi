// Native unit tests for the save mirror (include/save_mirror.h, ARCHITECTURE.md section 10):
// pio test -e native. On the fake NOR flash of test_messages, which starts full of old bytes.
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include <vector>
#include "../test_messages/fake_flash.h"
#include "save_format.h"
#include "save_mirror.h"

void setUp() {}
void tearDown() {}

constexpr uint32_t AT = 1797195600;
constexpr uint32_t FLOOR = 10300;

// What NVS would hold for a pet `minutes` old.
static Mirrored state(uint32_t minutes, bool held = false, uint32_t floor = FLOOR) {
  PetState s = petNew(AT);
  s.ageMinutes = minutes;
  s.lastTickEpoch = AT + 60 * minutes;
  const SaveBlob blob = encodeSave(s);
  return *mirrored(blob.data(), blob.size(), held, floor);
}

static std::optional<Mirrored> reloaded(FakeFlash& f) {
  SaveMirror m(f);
  return m.load();
}

void test_an_erased_or_old_flash_holds_no_record() {
  FakeFlash f;  // old bytes
  TEST_ASSERT_FALSE(reloaded(f).has_value());
  memset(f.mem.data(), 0xFF, f.mem.size());
  TEST_ASSERT_FALSE(reloaded(f).has_value());
}

void test_a_record_written_comes_back_after_a_reset() {
  FakeFlash f;
  SaveMirror m(f);
  m.load();
  const Mirrored a = state(5, true);
  TEST_ASSERT_TRUE(m.write(a));
  TEST_ASSERT_TRUE(reloaded(f) == a);
  // On an erased sector the first record needs no erase.
  FakeFlash g;
  memset(g.mem.data(), 0xFF, g.mem.size());
  SaveMirror n(g);
  n.load();
  TEST_ASSERT_TRUE(n.write(a));
  TEST_ASSERT_EQUAL(0, g.erases);
  TEST_ASSERT_TRUE(reloaded(g) == a);
}

void test_the_same_state_again_touches_no_flash() {
  FakeFlash f;
  SaveMirror m(f);
  m.load();
  TEST_ASSERT_TRUE(m.write(state(1)));
  const long ops = f.ops;
  TEST_ASSERT_TRUE(m.write(state(1)));
  TEST_ASSERT_EQUAL(ops, f.ops);
  SaveMirror after(f);
  after.load();
  TEST_ASSERT_TRUE(after.write(state(1)));  // nor after a reset
  TEST_ASSERT_EQUAL(ops + MIRROR_RECORDS * MIRROR_SECTORS, f.ops);  // load()'s reads only
}

void test_the_newest_comes_back_after_every_write_across_both_sectors() {
  FakeFlash f;
  SaveMirror m(f);
  m.load();
  for (uint32_t i = 0; i < 5 * MIRROR_RECORDS; ++i) {
    TEST_ASSERT_TRUE(m.write(state(i, i % 3 == 0, FLOOR + i / 100)));
    TEST_ASSERT_TRUE_MESSAGE(reloaded(f) == state(i, i % 3 == 0, FLOOR + i / 100), "the newest record");
  }
  TEST_ASSERT_EQUAL_UINT32(5 * MIRROR_RECORDS, m.seq());
  // Each sector is erased once per 2 sectors' worth of records, and nothing past the two is touched.
  TEST_ASSERT_LESS_OR_EQUAL(3, f.sectorErases[0]);
  TEST_ASSERT_LESS_OR_EQUAL(3, f.sectorErases[1]);
  for (size_t s = MIRROR_SECTORS; s < f.sectorErases.size(); ++s) TEST_ASSERT_EQUAL(0, f.sectorErases[s]);
}

// A power cut at any operation of any write, the erases between sectors included, leaves the last
// record whose write finished, or the one being written. The next write after it comes back.
void test_a_power_cut_at_every_operation_keeps_a_whole_record() {
  constexpr uint32_t WRITES = MIRROR_RECORDS + 3;  // past a change of sector
  long total;
  {
    FakeFlash f;
    SaveMirror m(f);
    m.load();
    f.ops = 0;
    for (uint32_t i = 0; i < WRITES; ++i) m.write(state(i));
    total = f.ops;
  }
  for (const bool allButLast : {false, true}) {
    for (long cut = 0; cut < total; ++cut) {
      FakeFlash f;
      f.tornAllButLast = allButLast;
      SaveMirror m(f);
      m.load();
      f.ops = 0;
      f.cutAt = cut;
      long lastOk = -1;
      for (uint32_t i = 0; i < WRITES; ++i)
        if (m.write(state(i))) lastOk = i;
      f.powerBack();
      const std::optional<Mirrored> back = reloaded(f);
      char what[80];
      snprintf(what, sizeof what, "cut at op %ld of %ld, last write done %ld", cut, total, lastOk);
      if (lastOk < 0) {
        TEST_ASSERT_TRUE_MESSAGE(!back || *back == state(0), what);
      } else {
        TEST_ASSERT_TRUE_MESSAGE(back && (*back == state(lastOk) || *back == state(lastOk + 1)), what);
      }
      SaveMirror again(f);
      again.load();
      TEST_ASSERT_TRUE_MESSAGE(again.write(state(1000)), what);
      TEST_ASSERT_TRUE_MESSAGE(reloaded(f) == state(1000), what);
    }
  }
}

// After New egg the egg is the newest record, so a wipe brings back the egg, held, not the pet before it.
void test_after_a_new_egg_a_wipe_brings_back_the_held_egg() {
  FakeFlash f;
  SaveMirror m(f);
  m.load();
  m.write(state(9000));             // the old pet
  m.write(state(9000, true));       // main's newEgg(): "held" first
  const Mirrored egg = state(0, true);
  m.write(egg);                     // then the egg's save
  const std::optional<Mirrored> back = reloaded(f);
  TEST_ASSERT_TRUE(back == egg);
  const MirrorRestore r = mirrorRestore(*back, false, false, 0);
  TEST_ASSERT_TRUE(r.pet);
  TEST_ASSERT_TRUE(r.held);
  TEST_ASSERT_TRUE(r.floor);
  const std::optional<PetState> pet = decodeSave(back->save.data(), back->size);
  TEST_ASSERT_TRUE(pet.has_value());
  TEST_ASSERT_EQUAL_UINT32(0, pet->ageMinutes);
}

void test_nothing_comes_back_unless_nvs_lost_both_pet_keys() {
  const Mirrored m = state(50, false);
  MirrorRestore r = mirrorRestore(m, false, false, 0);  // a wipe
  TEST_ASSERT_TRUE(r.pet);
  TEST_ASSERT_FALSE(r.held);
  TEST_ASSERT_TRUE(r.floor);
  r = mirrorRestore(m, true, false, 0);  // a pet: a copy of NVS written back keeps its own floor too
  TEST_ASSERT_FALSE(r.pet || r.held || r.floor);
  r = mirrorRestore(m, false, true, 0);  // petold alone: save_format's chooseSave restores it
  TEST_ASSERT_FALSE(r.pet || r.held || r.floor);
  r = mirrorRestore(m, false, false, FLOOR + 1);  // the floor only rises
  TEST_ASSERT_TRUE(r.pet);
  TEST_ASSERT_FALSE(r.floor);
  r = mirrorRestore(Mirrored{}, false, false, 0);  // no save in the record
  TEST_ASSERT_FALSE(r.pet || r.held || r.floor);
}

// A later firmware's longer save is mirrored as its bytes, up to 46 of them.
void test_a_save_up_to_46_bytes_is_kept_as_its_bytes() {
  uint8_t longer[MIRROR_SAVE_MAX];
  for (size_t i = 0; i < sizeof longer; ++i) longer[i] = static_cast<uint8_t>(i * 7);
  TEST_ASSERT_FALSE(mirrored(longer, MIRROR_SAVE_MAX + 1, false, 0).has_value());
  const Mirrored m = *mirrored(longer, MIRROR_SAVE_MAX, true, FLOOR);
  FakeFlash f;
  SaveMirror mirror(f);
  mirror.load();
  mirror.write(m);
  const std::optional<Mirrored> back = reloaded(f);
  TEST_ASSERT_TRUE(back == m);
  TEST_ASSERT_EQUAL_MEMORY(longer, back->save.data(), MIRROR_SAVE_MAX);
}

// A year of a save every 5 minutes, day and night: each sector is erased about 820 times, under 1 %
// of the 100,000 a sector lasts.
void test_a_year_of_saves_wears_each_sector_under_1000_erases() {
  FakeFlash f;
  SaveMirror m(f);
  m.load();
  constexpr uint32_t YEAR = 12 * 24 * 365;
  for (uint32_t i = 0; i < YEAR; ++i) m.write(state(i));
  TEST_ASSERT_LESS_OR_EQUAL(YEAR / (MIRROR_SECTORS * MIRROR_RECORDS) + 1, f.sectorErases[0]);
  TEST_ASSERT_LESS_OR_EQUAL(YEAR / (MIRROR_SECTORS * MIRROR_RECORDS) + 1, f.sectorErases[1]);
  TEST_ASSERT_TRUE(reloaded(f) == state(YEAR - 1));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_an_erased_or_old_flash_holds_no_record);
  RUN_TEST(test_a_record_written_comes_back_after_a_reset);
  RUN_TEST(test_the_same_state_again_touches_no_flash);
  RUN_TEST(test_the_newest_comes_back_after_every_write_across_both_sectors);
  RUN_TEST(test_a_power_cut_at_every_operation_keeps_a_whole_record);
  RUN_TEST(test_after_a_new_egg_a_wipe_brings_back_the_held_egg);
  RUN_TEST(test_nothing_comes_back_unless_nvs_lost_both_pet_keys);
  RUN_TEST(test_a_save_up_to_46_bytes_is_kept_as_its_bytes);
  RUN_TEST(test_a_year_of_saves_wears_each_sector_under_1000_erases);
  return UNITY_END();
}
