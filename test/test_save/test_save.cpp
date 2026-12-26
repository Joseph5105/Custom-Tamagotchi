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
  s.form = Form::Child;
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
  s.neglectMinutes = 300;
  return s;
}

static constexpr uint8_t KNOWN_BLOB[SAVE_SIZE] = {
  'T', 'A', 'M', 'A',                  // magic
  0x02,                                // version
  0x02, 0x02,                          // stage Child, form Child
  0x46, 0x3C, 0x32, 0x28,              // fullness 70, happiness 60, hygiene 50, energy 40
  0x02, 0x01, 0x00,                    // poops 2, asleep, not sick
  0x02, 0x01,                          // careMistakes 258
  0x04, 0x03, 0x02, 0x01,              // ageMinutes 0x01020304
  0x50, 0x07, 0x1F, 0x6B,              // lastTickEpoch 1797195600
  0x01, 0x02, 0x03, 0x04, 0xB3,        // stat minute counters, poopMinutes 179
  0x2C, 0x01,                          // neglectMinutes 300
  0x2B, 0x74,                          // CRC-16/CCITT-FALSE of the 31 bytes above
};

// The same pet as milestones 5 and 6 saved it (version 1): no form, and a 1-byte neglectMinutes.
static constexpr uint8_t V1_BLOB[SAVE_V1_SIZE] = {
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

// A pet saved by milestone 5 or 6 keeps every value and takes its stage's form. Saving it again
// writes today's layout.
static void test_a_version_1_save_loads_as_the_same_pet() {
  std::optional<PetState> s = decodeSave(V1_BLOB, SAVE_V1_SIZE);
  TEST_ASSERT_TRUE(s.has_value());
  PetState want = knownPet();
  want.neglectMinutes = 14;
  TEST_ASSERT_TRUE(*s == want);
  TEST_ASSERT_EQUAL(PET_VERSION, s->version);
  TEST_ASSERT_EQUAL_STRING("Child", formName(s->form));
  SaveBlob again = encodeSave(*s);
  TEST_ASSERT_TRUE(decodeSave(again.data(), again.size()) == want);
}

static void test_a_version_1_baby_loads_as_a_baby() {
  uint8_t blob[SAVE_V1_SIZE];
  memcpy(blob, V1_BLOB, SAVE_V1_SIZE);
  blob[5] = static_cast<uint8_t>(Stage::Baby);
  const uint16_t crc = crc16(blob, SAVE_V1_SIZE - 2);
  blob[SAVE_V1_SIZE - 2] = crc;
  blob[SAVE_V1_SIZE - 1] = crc >> 8;
  std::optional<PetState> s = decodeSave(blob, SAVE_V1_SIZE);
  TEST_ASSERT_TRUE(s.has_value());
  TEST_ASSERT_EQUAL_STRING("Baby", stageName(s->stage));
  TEST_ASSERT_EQUAL_STRING("Baby", formName(s->form));
}

// M7's first build saved a pet that died as stage 6 and form 8, the Gone it no longer has.
static void test_a_pet_saved_as_gone_loads_alive_at_the_stage_its_age_reaches() {
  constexpr uint32_t DAY = 24 * 60;
  const struct { uint32_t age; uint16_t mistakes; const char* stage; const char* form; } cases[] = {
    {DAY + 3 * 60, 60, "Child", "Child"},  // dead of neglect at a day old
    {12 * 60, 40, "Baby", "Baby"},
    {7 * DAY, 30, "Adult", "Tabby"},
    {21 * DAY, 0, "Elder", "Elder"},       // dead of old age
  };
  for (auto c : cases) {
    PetState want = knownPet();
    want.ageMinutes = c.age;
    want.careMistakes = c.mistakes;
    PetState gone = want;
    gone.stage = static_cast<Stage>(6);
    gone.form = static_cast<Form>(8);
    const SaveBlob blob = encodeSave(gone);
    std::optional<PetState> s = decodeSave(blob.data(), blob.size());
    TEST_ASSERT_TRUE_MESSAGE(s.has_value(), c.stage);
    TEST_ASSERT_EQUAL_STRING(c.stage, stageName(s->stage));
    TEST_ASSERT_EQUAL_STRING(c.form, formName(s->form));
    want.stage = s->stage;
    want.form = s->form;
    TEST_ASSERT_TRUE_MESSAGE(*s == want, c.stage);
    const SaveBlob again = encodeSave(*s);
    TEST_ASSERT_TRUE_MESSAGE(decodeSave(again.data(), again.size()) == want, c.stage);
  }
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
    s.stage = static_cast<Stage>(rnd(static_cast<uint32_t>(Stage::Elder) + 1));
    s.form = static_cast<Form>(rnd(static_cast<uint32_t>(Form::Elder) + 1));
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
    s.neglectMinutes = rnd(UINT16_MAX + 1);
    SaveBlob blob = encodeSave(s);
    std::optional<PetState> back = decodeSave(blob.data(), blob.size());
    TEST_ASSERT_TRUE(back.has_value());
    TEST_ASSERT_TRUE(*back == s);
  }
}

static void test_any_changed_byte_means_no_save() {
  const struct { const uint8_t* blob; size_t size; } saves[] = {
    {KNOWN_BLOB, SAVE_SIZE}, {V1_BLOB, SAVE_V1_SIZE}};
  for (auto save : saves) {
    for (size_t i = 0; i < save.size; i++) {
      for (int bit = 0; bit < 8; bit++) {
        uint8_t bad[SAVE_SIZE];
        memcpy(bad, save.blob, save.size);
        bad[i] ^= 1 << bit;
        TEST_ASSERT_FALSE_MESSAGE(decodeSave(bad, save.size).has_value(), "a flipped bit loaded");
      }
    }
  }
}

static void test_an_unknown_version_means_no_save() {
  PetState s = knownPet();
  s.version = PET_VERSION + 1;  // a newer firmware's save, with a valid CRC
  SaveBlob blob = encodeSave(s);
  TEST_ASSERT_FALSE(decodeSave(blob.data(), blob.size()).has_value());
  s.version = 1;                // a version 1 byte on a version 2 layout
  blob = encodeSave(s);
  TEST_ASSERT_FALSE(decodeSave(blob.data(), blob.size()).has_value());
}

static void test_a_stage_or_form_past_the_last_one_means_no_save() {
  PetState s = knownPet();
  s.stage = static_cast<Stage>(7);  // past Elder and the old Gone
  SaveBlob blob = encodeSave(s);
  TEST_ASSERT_FALSE(decodeSave(blob.data(), blob.size()).has_value());
  s = knownPet();
  s.form = static_cast<Form>(static_cast<uint8_t>(Form::Elder) + 1);
  blob = encodeSave(s);
  TEST_ASSERT_FALSE(decodeSave(blob.data(), blob.size()).has_value());
}

// A save with a valid CRC and stats past their range, as only a firmware bug could write, loads in range.
static void test_stats_and_poops_past_their_range_load_at_the_most() {
  PetState s = knownPet();
  s.fullness = 250;
  s.happiness = 101;
  s.hygiene = 255;
  s.energy = 200;
  s.poops = 200;
  const SaveBlob blob = encodeSave(s);
  const std::optional<PetState> back = decodeSave(blob.data(), blob.size());
  TEST_ASSERT_TRUE(back.has_value());
  TEST_ASSERT_EQUAL_UINT8(STAT_MAX, back->fullness);
  TEST_ASSERT_EQUAL_UINT8(STAT_MAX, back->happiness);
  TEST_ASSERT_EQUAL_UINT8(STAT_MAX, back->hygiene);
  TEST_ASSERT_EQUAL_UINT8(STAT_MAX, back->energy);
  TEST_ASSERT_EQUAL_UINT8(MAX_POOPS, back->poops);
  s.fullness = s.happiness = s.hygiene = s.energy = STAT_MAX;
  s.poops = MAX_POOPS;
  TEST_ASSERT_TRUE(*back == s);  // every other field as saved
}

static void test_a_blob_of_the_wrong_size_means_no_save() {
  uint8_t longer[SAVE_SIZE + 1] = {};
  memcpy(longer, KNOWN_BLOB, SAVE_SIZE);
  TEST_ASSERT_FALSE(decodeSave(KNOWN_BLOB, SAVE_SIZE - 1).has_value());
  TEST_ASSERT_FALSE(decodeSave(longer, sizeof(longer)).has_value());
  TEST_ASSERT_FALSE(decodeSave(longer, 0).has_value());
}

// ---- Boot's choice between "pet" and "petold" (ARCHITECTURE.md section 10)

// The save a newer firmware would write: a version byte this one doesn't know, with a valid CRC.
static SaveBlob newerSave(const PetState& s) {
  PetState newer = s;
  newer.version = PET_VERSION + 1;
  return encodeSave(newer);
}

static void test_a_readable_save_loads_and_nothing_is_kept_or_restored() {
  const SaveBlob cur = encodeSave(knownPet());
  SaveChoice c = chooseSave(nullptr, 0, cur.data(), cur.size());
  TEST_ASSERT_TRUE(c.pet && *c.pet == knownPet() && !c.restore && !c.keep);
  const SaveBlob old = newerSave(knownPet());  // a petold this firmware can't read waits
  c = chooseSave(old.data(), old.size(), cur.data(), cur.size());
  TEST_ASSERT_TRUE(c.pet && *c.pet == knownPet() && !c.restore && !c.keep);
}

static void test_no_save_is_a_new_egg_and_nothing_is_kept() {
  const SaveChoice c = chooseSave(nullptr, 0, nullptr, 0);
  TEST_ASSERT_TRUE(!c.pet && !c.restore && !c.keep);
}

static void test_a_save_this_firmware_cant_read_is_kept_in_petold() {
  const SaveBlob newer = newerSave(knownPet());
  uint8_t badCrc[SAVE_SIZE], longer[SAVE_SIZE + 2] = {};
  memcpy(badCrc, KNOWN_BLOB, SAVE_SIZE);
  badCrc[SAVE_SIZE - 1] ^= 1;
  memcpy(longer, KNOWN_BLOB, SAVE_SIZE);
  const struct { const uint8_t* bytes; size_t size; } unreadable[] = {
    {newer.data(), newer.size()}, {badCrc, SAVE_SIZE}, {KNOWN_BLOB, SAVE_SIZE - 1}, {longer, sizeof(longer)}};
  for (auto cur : unreadable) {
    const SaveChoice c = chooseSave(nullptr, 0, cur.bytes, cur.size);
    TEST_ASSERT_TRUE(!c.pet && c.keep && !c.restore);
  }
  // A key that read as 0 bytes (longer than storage reads) has nothing to keep
  const SaveChoice c = chooseSave(nullptr, 0, longer, 0);
  TEST_ASSERT_TRUE(!c.pet && !c.keep && !c.restore);
}

static void test_a_petold_already_kept_is_never_overwritten() {
  const SaveBlob old = newerSave(knownPet());
  PetState other = knownPet();
  other.ageMinutes = 7;
  const SaveBlob cur = newerSave(other);
  const SaveChoice c = chooseSave(old.data(), old.size(), cur.data(), cur.size());
  TEST_ASSERT_TRUE(!c.pet && !c.keep && !c.restore);
}

static void test_a_petold_this_firmware_reads_comes_back_instead_of_the_egg() {
  const SaveBlob old = encodeSave(knownPet());
  const SaveBlob egg = encodeSave(petNew(1797200000));
  SaveChoice c = chooseSave(old.data(), old.size(), egg.data(), egg.size());
  TEST_ASSERT_TRUE(c.pet && *c.pet == knownPet() && c.restore && !c.keep);
  c = chooseSave(old.data(), old.size(), nullptr, 0);
  TEST_ASSERT_TRUE(c.pet && *c.pet == knownPet() && c.restore && !c.keep);
  c = chooseSave(V1_BLOB, SAVE_V1_SIZE, egg.data(), egg.size());
  TEST_ASSERT_TRUE(c.pet && c.restore && !c.keep);
  TEST_ASSERT_EQUAL_STRING("Child", stageName(c.pet->stage));
}

// A rollback's whole trip: the older firmware keeps the newer save's bytes, and a firmware that reads
// that version brings back the same pet. Here the version byte is set back, as the test hook's O does.
static void test_the_kept_bytes_bring_back_the_same_pet() {
  const SaveBlob newer = newerSave(knownPet());
  TEST_ASSERT_TRUE(chooseSave(nullptr, 0, newer.data(), newer.size()).keep);
  SaveBlob kept = newer;
  kept[4] = PET_VERSION;
  const uint16_t crc = crc16(kept.data(), SAVE_SIZE - 2);
  kept[SAVE_SIZE - 2] = crc;
  kept[SAVE_SIZE - 1] = crc >> 8;
  const SaveBlob egg = encodeSave(petNew(1797200000));
  const SaveChoice c = chooseSave(kept.data(), kept.size(), egg.data(), egg.size());
  TEST_ASSERT_TRUE(c.pet && *c.pet == knownPet() && c.restore);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc16_gives_the_standard_check_value);
  RUN_TEST(test_a_pet_saves_to_the_documented_bytes);
  RUN_TEST(test_the_documented_bytes_load_as_the_pet);
  RUN_TEST(test_a_version_1_save_loads_as_the_same_pet);
  RUN_TEST(test_a_version_1_baby_loads_as_a_baby);
  RUN_TEST(test_a_pet_saved_as_gone_loads_alive_at_the_stage_its_age_reaches);
  RUN_TEST(test_every_pet_loads_back_exactly_as_saved);
  RUN_TEST(test_any_changed_byte_means_no_save);
  RUN_TEST(test_an_unknown_version_means_no_save);
  RUN_TEST(test_a_stage_or_form_past_the_last_one_means_no_save);
  RUN_TEST(test_stats_and_poops_past_their_range_load_at_the_most);
  RUN_TEST(test_a_blob_of_the_wrong_size_means_no_save);
  RUN_TEST(test_a_readable_save_loads_and_nothing_is_kept_or_restored);
  RUN_TEST(test_no_save_is_a_new_egg_and_nothing_is_kept);
  RUN_TEST(test_a_save_this_firmware_cant_read_is_kept_in_petold);
  RUN_TEST(test_a_petold_already_kept_is_never_overwritten);
  RUN_TEST(test_a_petold_this_firmware_reads_comes_back_instead_of_the_egg);
  RUN_TEST(test_the_kept_bytes_bring_back_the_same_pet);
  return UNITY_END();
}
