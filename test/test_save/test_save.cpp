// Native unit tests for the pet's save blob (ARCHITECTURE.md section 10): pio test -e native
#include <string.h>
#include <unity.h>
#include "save_format.h"

void setUp() {}
void tearDown() {}

// A pet with a different value in every field, and its blob as section 10 lays it out.
static PetState knownPet() {
  PetState s = petNew(1797195600);  // 2026-12-13 21:00:00
  s.stage = Stage::Child;
  s.fullness = 70;
  s.happiness = 60;
  s.hygiene = 50;
  s.energy = 40;
  s.poops = 2;
  s.asleep = true;
  s.careMistakes = 258;
  s.ageMinutes = 0x01020304;
  s.statMinutes[0] = 1;
  s.statMinutes[1] = 2;
  s.statMinutes[2] = 3;
  s.statMinutes[3] = 4;
  s.poopMinutes = 179;
  s.neglectMinutes = 14;
  return s;
}

static constexpr uint8_t KNOWN_BLOB[SAVE_SIZE] = {
  'T', 'A', 'M', 'A',                  // magic
  0x01,                                // version
  0x02, 0x46, 0x3C, 0x32, 0x28,        // stage Child, fullness 70, happiness 60, hygiene 50, energy 40
  0x02, 0x01, 0x00,                    // poops 2, asleep, not sick
  0x02, 0x01,                          // careMistakes 258
  0x04, 0x03, 0x02, 0x01,              // ageMinutes 0x01020304
  0x50, 0x07, 0x1F, 0x6B,              // lastTickEpoch 1797195600
  0x01, 0x02, 0x03, 0x04, 0xB3, 0x0E,  // stat minute counters, poopMinutes 179, neglectMinutes 14
  0x3C, 0x5A,                          // CRC-16/CCITT-FALSE of the 29 bytes above
};

static void test_crc16_gives_the_standard_check_value() {
  TEST_ASSERT_EQUAL_HEX16(0x29B1, crc16(reinterpret_cast<const uint8_t*>("123456789"), 9));
}

// Saves already on a Stick must keep loading, so the layout is pinned byte for byte.
static void test_a_pet_saves_to_the_documented_bytes() {
  SaveBlob blob = encodeSave(knownPet());
  TEST_ASSERT_EQUAL_HEX8_ARRAY(KNOWN_BLOB, blob.data(), SAVE_SIZE);
}

static void test_the_documented_bytes_load_as_the_pet() {
  std::optional<PetState> s = decodeSave(KNOWN_BLOB, SAVE_SIZE);
  TEST_ASSERT_TRUE(s.has_value());
  TEST_ASSERT_TRUE(*s == knownPet());
}

static uint32_t rng = 0x5A5A5A5u;

static uint32_t rnd(uint32_t n) {  // xorshift32: the same numbers on every machine
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng % n;
}

static void test_every_pet_loads_back_exactly_as_saved() {
  for (int run = 0; run < 1000; run++) {
    PetState s = petNew(rnd(UINT32_MAX));
    s.stage = static_cast<Stage>(rnd(static_cast<uint32_t>(Stage::Gone) + 1));
    s.fullness = rnd(STAT_MAX + 1);
    s.happiness = rnd(STAT_MAX + 1);
    s.hygiene = rnd(STAT_MAX + 1);
    s.energy = rnd(STAT_MAX + 1);
    s.poops = rnd(MAX_POOPS + 1);
    s.asleep = rnd(2);
    s.sick = rnd(2);
    s.careMistakes = rnd(UINT16_MAX + 1);
    s.ageMinutes = rnd(UINT32_MAX);
    for (auto& m : s.statMinutes) m = rnd(8);
    s.poopMinutes = rnd(180);
    s.neglectMinutes = rnd(15);
    SaveBlob blob = encodeSave(s);
    std::optional<PetState> back = decodeSave(blob.data(), blob.size());
    TEST_ASSERT_TRUE(back.has_value());
    TEST_ASSERT_TRUE(*back == s);
  }
}

static void test_any_changed_byte_means_no_save() {
  for (size_t i = 0; i < SAVE_SIZE; i++) {
    for (int bit = 0; bit < 8; bit++) {
      uint8_t bad[SAVE_SIZE];
      memcpy(bad, KNOWN_BLOB, SAVE_SIZE);
      bad[i] ^= 1 << bit;
      TEST_ASSERT_FALSE_MESSAGE(decodeSave(bad, SAVE_SIZE).has_value(), "a flipped bit loaded");
    }
  }
}

static void test_an_unknown_version_means_no_save() {
  PetState s = knownPet();
  s.version = PET_VERSION + 1;  // a newer firmware's save, with a valid CRC
  SaveBlob blob = encodeSave(s);
  TEST_ASSERT_FALSE(decodeSave(blob.data(), blob.size()).has_value());
}

static void test_a_blob_of_the_wrong_size_means_no_save() {
  uint8_t longer[SAVE_SIZE + 1] = {};
  memcpy(longer, KNOWN_BLOB, SAVE_SIZE);
  TEST_ASSERT_FALSE(decodeSave(KNOWN_BLOB, SAVE_SIZE - 1).has_value());
  TEST_ASSERT_FALSE(decodeSave(longer, sizeof(longer)).has_value());
  TEST_ASSERT_FALSE(decodeSave(longer, 0).has_value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc16_gives_the_standard_check_value);
  RUN_TEST(test_a_pet_saves_to_the_documented_bytes);
  RUN_TEST(test_the_documented_bytes_load_as_the_pet);
  RUN_TEST(test_every_pet_loads_back_exactly_as_saved);
  RUN_TEST(test_any_changed_byte_means_no_save);
  RUN_TEST(test_an_unknown_version_means_no_save);
  RUN_TEST(test_a_blob_of_the_wrong_size_means_no_save);
  return UNITY_END();
}
