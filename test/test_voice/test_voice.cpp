// Native unit tests for voice playback (src/voice.cpp) on a model of M5.Speaker's queue
// (M5Unified.h here): pio test -e native. Under AddressSanitizer, a buffer used after it is freed
// fails the run.
#include <string.h>
#include <unity.h>
#include <vector>
#include "../../src/voice.cpp"

using Bytes = std::vector<uint8_t>;
using Samples = std::vector<int16_t>;

void setUp() {
  M5.Speaker = FakeSpeaker{};
  Serial.lines.clear();
  fakeNowMs = 1000;
}
void tearDown() {}

// A clip of `blocks` whole blocks at `rate`, with made-up nibbles. Every byte decodes to something.
static Bytes makeClip(uint32_t rate, uint32_t blocks, uint32_t seed) {
  const uint32_t samples = blocks * ADPCM_BLOCK_SAMPLES;
  Bytes b = {'I', 'M', 'A', '1'};
  for (uint32_t v : {rate, samples})
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> 8 * i));
  for (uint32_t i = 0; i < blocks * ADPCM_BLOCK_BYTES; ++i) {
    seed = seed * 1103515245 + 12345;
    b.push_back(static_cast<uint8_t>(seed >> 16));
  }
  for (uint32_t k = 0; k < blocks; ++k) b[CLIP_HEADER + k * ADPCM_BLOCK_BYTES + 2] %= 89;  // a step index
  return b;
}

static Samples decoded(const Bytes& bytes) {
  const Clip clip = *parseClip(bytes.data(), bytes.size());
  Samples out(clip.samples);
  for (uint32_t k = 0; k < clipBlockCount(clip); ++k) clipDecodeBlock(clip, k, out.data() + k * ADPCM_BLOCK_SAMPLES);
  return out;
}

// The loop: voiceUpdate() every loopMs, while the speaker plays, until the clip is done.
static void loopFor(uint32_t ms, uint32_t loopMs) {
  for (uint32_t t = 0; t < ms; t += loopMs) {
    M5.Speaker.run(loopMs);
    fakeNowMs += loopMs;
    voiceUpdate();
  }
}

static int linesWith(const char* text) {
  int n = 0;
  for (const std::string& line : Serial.lines) n += line.find(text) != std::string::npos;
  return n;
}

static void assertPlayed(const Samples& want) {
  TEST_ASSERT_EQUAL(want.size(), M5.Speaker.played.size());
  TEST_ASSERT_EQUAL_INT16_ARRAY(want.data(), M5.Speaker.played.data(), want.size());
  TEST_ASSERT_EQUAL(0, M5.Speaker.waits);
  TEST_ASSERT_FALSE(M5.Speaker.rewritten);
}

// 20 blocks at 16 kHz: 10,100 samples, 631 ms. Loops of 90 ms keep a buffer of 95 ms queued.
void test_a_clip_plays_every_sample_once_in_order() {
  const Bytes clip = makeClip(16000, 20, 1);
  TEST_ASSERT_TRUE(voicePlay(clip.data(), clip.size()));
  TEST_ASSERT_EQUAL(1, linesWith("Voice: play 16000 Hz, 10100 samples, 631 ms"));
  loopFor(1000, 90);
  assertPlayed(decoded(clip));
  TEST_ASSERT_EQUAL(1, linesWith("Voice: done 16000 Hz"));
  TEST_ASSERT_EQUAL(1, linesWith("loop_max 90 ms, dry 0"));
}

// A loop of 200 ms lets the queue run dry: the voice stops, the done line counts it, and the clip
// still plays every sample in order once the loop comes back.
void test_a_slow_loop_runs_dry_and_says_so() {
  const Bytes clip = makeClip(16000, 20, 2);
  voicePlay(clip.data(), clip.size());
  loopFor(2000, 200);
  assertPlayed(decoded(clip));
  TEST_ASSERT_EQUAL(1, linesWith("Voice: done"));
  TEST_ASSERT_EQUAL(0, linesWith("dry 0"));
}

void test_each_rate_plays_whole() {
  for (uint32_t rate : {8000u, 12000u, 16000u}) {
    setUp();
    const Bytes clip = makeClip(rate, 7, rate);
    voicePlay(clip.data(), clip.size());
    loopFor(1000, 40);
    assertPlayed(decoded(clip));
  }
}

// A second clip cuts off the first: the rest of the first never plays, and the second plays whole.
void test_a_new_clip_cuts_off_the_one_playing() {
  const Bytes first = makeClip(12000, 20, 3), second = makeClip(12000, 9, 4);
  voicePlay(first.data(), first.size());
  loopFor(200, 40);
  const size_t heard = M5.Speaker.played.size();
  TEST_ASSERT_TRUE(heard > 0 && heard < 20 * ADPCM_BLOCK_SAMPLES);
  voicePlay(second.data(), second.size());
  loopFor(1000, 40);
  Samples want = decoded(first);
  want.resize(heard);
  const Samples rest = decoded(second);
  want.insert(want.end(), rest.begin(), rest.end());
  assertPlayed(want);
  TEST_ASSERT_EQUAL(1, linesWith("Voice: done"));
}

// Bytes that aren't a clip change nothing: the clip playing goes on to its end.
void test_bytes_that_are_not_a_clip_leave_the_clip_playing() {
  const Bytes clip = makeClip(8000, 4, 5);
  voicePlay(clip.data(), clip.size());
  loopFor(100, 40);
  Bytes bad = clip;
  bad.pop_back();
  TEST_ASSERT_FALSE(voicePlay(bad.data(), bad.size()));
  TEST_ASSERT_EQUAL(1, linesWith("Voice: not a clip, 1035 B"));
  loopFor(1000, 40);
  assertPlayed(decoded(clip));
}

void test_nothing_plays_after_done() {
  const Bytes clip = makeClip(8000, 2, 6);
  voicePlay(clip.data(), clip.size());
  loopFor(1000, 40);
  const size_t lines = Serial.lines.size();
  loopFor(500, 40);
  TEST_ASSERT_EQUAL(lines, Serial.lines.size());
  TEST_ASSERT_EQUAL(0, M5.Speaker.isPlaying(0));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_clip_plays_every_sample_once_in_order);
  RUN_TEST(test_a_slow_loop_runs_dry_and_says_so);
  RUN_TEST(test_each_rate_plays_whole);
  RUN_TEST(test_a_new_clip_cuts_off_the_one_playing);
  RUN_TEST(test_bytes_that_are_not_a_clip_leave_the_clip_playing);
  RUN_TEST(test_nothing_plays_after_done);
  return UNITY_END();
}
