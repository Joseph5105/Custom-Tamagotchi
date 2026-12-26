// Native unit tests for voice clips (include/adpcm.h): pio test -e native
// Run under AddressSanitizer, so a read past the clip or the step table fails the run.
#include <math.h>
#include <string.h>
#include <unity.h>
#include <vector>
#include "adpcm.h"
#include "vectors.h"

using Bytes = std::vector<uint8_t>;
using Samples = std::vector<int16_t>;

void setUp() {}
void tearDown() {}

// A clip's header, then `blocks` as given.
static Bytes clipOf(uint32_t rate, uint32_t samples, const Bytes& blocks) {
  Bytes b = {'I', 'M', 'A', '1'};
  for (uint32_t v : {rate, samples})
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> 8 * i));
  b.insert(b.end(), blocks.begin(), blocks.end());
  return b;
}

// Every sample of a clip, block by block, each into a buffer exactly one block long.
static Samples decodeAll(const Clip& clip) {
  Samples out;
  for (uint32_t b = 0; b < clipBlockCount(clip); ++b) {
    Samples block(ADPCM_BLOCK_SAMPLES);
    out.insert(out.end(), block.begin(), block.begin() + clipDecodeBlock(clip, b, block.data()));
  }
  return out;
}

static Samples decodeBytes(const Bytes& bytes) {
  const std::optional<Clip> clip = parseClip(bytes.data(), bytes.size());
  TEST_ASSERT_TRUE(clip.has_value());
  return decodeAll(*clip);
}

static void assertSamples(const Samples& want, const Samples& got) {
  TEST_ASSERT_EQUAL(want.size(), got.size());
  TEST_ASSERT_EQUAL_INT16_ARRAY(want.data(), got.data(), want.size());
}

// Worked by hand from the IMA tables: from step 7, nibble 7 adds 7/8 + 7 + 7/2 + 7/4 = 11 and
// moves the index up 8 (step 16), then 2 + 16 + 8 + 4 = 30 (step 34), then 4 + 34 + 17 + 8 = 63
// (step 73), then 9 + 73 + 36 + 18 = 136.
void test_nibbles_of_7_climb_as_the_ima_tables_say() {
  assertSamples({0, 11, 41, 104, 240}, decodeBytes(clipOf(8000, 5, {0x00, 0x00, 0, 0, 0x77, 0x77})));
}

// At index 88 (step 32767) nibble 7 adds 4095 + 32767 + 16383 + 8191 = 61436, which clips at
// 32767, and the index stays 88. Nibble 15 takes it off: -28669, then -32768. Nibble 0 adds 4095
// and lowers the index to 87.
void test_samples_clip_at_16_bits_and_the_index_at_88() {
  // 32700 is 0x7FBC. Nibbles 7, 15, then 15, 0.
  assertSamples({32700, 32767, -28669, -32768, -28673}, decodeBytes(clipOf(8000, 5, {0xBC, 0x7F, 88, 0, 0xF7, 0x0F})));
}

// At index 0 (step 7) nibble 0 adds 7 >> 3 = 0, and the index stays 0. Nibble 8 is -0, and nibble 1
// adds 0 + 7 >> 2 = 1. The 4th nibble is padding.
void test_the_index_stays_at_0_below_the_table() {
  assertSamples({-5, -5, -5, -4}, decodeBytes(clipOf(8000, 4, {0xFB, 0xFF, 0, 0, 0x80, 0x01})));
}

// A damaged block's step index over 88 plays as 88: nibble 0 adds 32767 >> 3 = 4095.
void test_a_step_index_over_88_plays_as_88() {
  assertSamples({100, 4195}, decodeBytes(clipOf(8000, 2, {100, 0, 200, 0, 0x00})));
}

void test_clip_bytes_counts_whole_blocks_and_the_last() {
  TEST_ASSERT_EQUAL_UINT64(12 + 4, clipBytes(1));
  TEST_ASSERT_EQUAL_UINT64(12 + 5, clipBytes(2));
  TEST_ASSERT_EQUAL_UINT64(12 + 256, clipBytes(505));
  TEST_ASSERT_EQUAL_UINT64(12 + 256 + 4, clipBytes(506));
  TEST_ASSERT_EQUAL_UINT64(12 + 512, clipBytes(1010));
  TEST_ASSERT_EQUAL_UINT64(sizeof CLIP, clipBytes(sizeof INPUT / sizeof INPUT[0]));
}

// The clip from tools/voice_encode.py decodes to exactly what its own decoder says, so what the
// encoder predicted is what the Stick plays.
void test_the_python_encoders_clip_decodes_as_it_predicted() {
  const std::optional<Clip> clip = parseClip(CLIP, sizeof CLIP);
  TEST_ASSERT_TRUE(clip.has_value());
  TEST_ASSERT_EQUAL_UINT32(16000, clip->rate);
  TEST_ASSERT_EQUAL_UINT32(3, clipBlockCount(*clip));
  assertSamples(Samples(DECODED, DECODED + sizeof DECODED / sizeof DECODED[0]), decodeAll(*clip));
}

// And it sounds like what went in: noise at least 15 dB under the signal (the encoder gives 19.5).
void test_the_decoded_clip_is_close_to_its_input() {
  const Samples got = decodeBytes(Bytes(CLIP, CLIP + sizeof CLIP));
  double signal = 0, noise = 0;
  for (size_t i = 0; i < got.size(); ++i) {
    signal += double(INPUT[i]) * INPUT[i];
    noise += double(INPUT[i] - got[i]) * (INPUT[i] - got[i]);
  }
  TEST_ASSERT_GREATER_THAN(15, int(10 * log10(signal / noise)));
}

void test_blocks_decode_in_any_order() {
  const std::optional<Clip> clip = parseClip(CLIP, sizeof CLIP);
  TEST_ASSERT_TRUE(clip.has_value());
  const Samples inOrder = decodeAll(*clip);
  Samples block(ADPCM_BLOCK_SAMPLES);
  for (uint32_t b : {2u, 0u, 1u}) {
    const size_t n = clipDecodeBlock(*clip, b, block.data());
    TEST_ASSERT_EQUAL_INT16_ARRAY(inOrder.data() + b * ADPCM_BLOCK_SAMPLES, block.data(), n);
  }
}

void test_rates_8000_to_16000_are_taken() {
  for (uint32_t rate : {8000u, 12000u, 16000u})
    TEST_ASSERT_TRUE(parseClip(clipOf(rate, 1, {0, 0, 0, 0}).data(), 16).has_value());
}

void test_anything_but_a_whole_clip_is_refused() {
  const Bytes good(CLIP, CLIP + sizeof CLIP);
  TEST_ASSERT_TRUE(parseClip(good.data(), good.size()).has_value());

  Bytes b = good;
  b[3] = '2';  // "IMA2"
  TEST_ASSERT_FALSE(parseClip(b.data(), b.size()).has_value());
  TEST_ASSERT_FALSE(parseClip(good.data(), good.size() - 1).has_value());
  b = good;
  b.push_back(0);
  TEST_ASSERT_FALSE(parseClip(b.data(), b.size()).has_value());
  TEST_ASSERT_FALSE(parseClip(good.data(), CLIP_HEADER - 1).has_value());
  TEST_ASSERT_FALSE(parseClip(good.data(), 0).has_value());

  for (uint32_t rate : {0u, 7999u, 16001u, 44100u})
    TEST_ASSERT_FALSE(parseClip(clipOf(rate, 1, {0, 0, 0, 0}).data(), 16).has_value());
  TEST_ASSERT_FALSE(parseClip(clipOf(8000, 0, {}).data(), 12).has_value());
  // A sample count far past the bytes, whose size would wrap 32 bits.
  b = clipOf(8000, 0xFFFFFFFF, {0, 0, 0, 0});
  TEST_ASSERT_FALSE(parseClip(b.data(), b.size()).has_value());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nibbles_of_7_climb_as_the_ima_tables_say);
  RUN_TEST(test_samples_clip_at_16_bits_and_the_index_at_88);
  RUN_TEST(test_the_index_stays_at_0_below_the_table);
  RUN_TEST(test_a_step_index_over_88_plays_as_88);
  RUN_TEST(test_clip_bytes_counts_whole_blocks_and_the_last);
  RUN_TEST(test_the_python_encoders_clip_decodes_as_it_predicted);
  RUN_TEST(test_the_decoded_clip_is_close_to_its_input);
  RUN_TEST(test_blocks_decode_in_any_order);
  RUN_TEST(test_rates_8000_to_16000_are_taken);
  RUN_TEST(test_anything_but_a_whole_clip_is_refused);
  return UNITY_END();
}
