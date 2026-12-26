// Native unit tests for voice playback (src/voice.cpp) on a model of M5.Speaker's queue
// (M5Unified.h here): pio test -e native. Under AddressSanitizer, a buffer used after it is freed
// fails the run.
#include <string.h>
#include <unity.h>
#include <vector>
#include "../../src/voice.cpp"
#include "anim.h"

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

// A clip of blocks that are silent (all 0) or loud (pinned near full scale), by hand: a silent block
// starts at 0 with the smallest step, so every nibble 0 adds 7 >> 3 = 0. A loud one starts at 20,000
// with the largest step, so nibble 0 adds 4,095 and the sample clamps at 32,767.
static Bytes talkClip(const std::vector<bool>& loud) {
  const uint32_t samples = loud.size() * ADPCM_BLOCK_SAMPLES;
  Bytes b = {'I', 'M', 'A', '1'};
  for (uint32_t v : {12000u, samples})
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> 8 * i));
  for (bool l : loud) {
    const uint8_t head[4] = {static_cast<uint8_t>(l ? 20000 & 0xFF : 0), static_cast<uint8_t>(l ? 20000 >> 8 : 0),
                             static_cast<uint8_t>(l ? 88 : 0), 0};
    b.insert(b.end(), head, head + 4);
    b.insert(b.end(), ADPCM_BLOCK_BYTES - 4, 0);
  }
  return b;
}

// The Talk beat: while the speaker plays a loud block the mouth is open, and while it plays a silent
// one it is shut. Checked against what the speaker has played, away from the blocks' edges.
void test_the_mouth_opens_while_the_speaker_plays_a_loud_block() {
  const std::vector<bool> loud = {false, false, true, true, true, false, false, false, true, false};
  const Bytes clip = talkClip(loud);
  voicePlay(clip.data(), clip.size());
  int open = 0, shut = 0;
  while (voicePlaying()) {
    loopFor(1, 1);
    const size_t at = M5.Speaker.played.size();
    if (at == 0 || at % ADPCM_BLOCK_SAMPLES < 50 || at % ADPCM_BLOCK_SAMPLES > 455) continue;
    const size_t block = at / ADPCM_BLOCK_SAMPLES;
    if (block >= loud.size()) break;
    const Face face = talkFace(voiceLevel());
    TEST_ASSERT_EQUAL_MESSAGE(loud[block] ? Face::MouthOpen : Face::Normal, face, "the face for the block playing");
    (loud[block] ? open : shut)++;
  }
  TEST_ASSERT_TRUE(open > 100 && shut > 100);
  loopFor(200, 10);
  TEST_ASSERT_FALSE(voicePlaying());
  TEST_ASSERT_EQUAL(0, voiceLevel());
}

void test_block_levels_are_mean_magnitudes() {
  const int16_t s[] = {-32768, 32767, 0, -2};
  TEST_ASSERT_EQUAL(16384, blockLevel(s, 4));
  TEST_ASSERT_EQUAL(0, blockLevel(s, 0));
  TEST_ASSERT_EQUAL(32768, blockLevel(s, 1));
}

// voicePlays() says whether flash under the clip may change, and voiceStop() ends it at once: no
// more samples are queued, it ends with ", stopped", and the next clip plays whole.
void test_a_stop_queues_no_more_and_the_next_clip_plays_whole() {
  const Bytes clip = makeClip(12000, 20, 7), next = makeClip(12000, 4, 8);
  const uint8_t* p = clip.data();
  TEST_ASSERT_FALSE(voicePlays(p, p + clip.size()));
  voicePlay(p, clip.size());
  TEST_ASSERT_TRUE(voicePlays(p + clip.size() - 1, p + clip.size() + 100));
  TEST_ASSERT_TRUE(voicePlays(p - 100, p + 1));
  TEST_ASSERT_FALSE(voicePlays(p + clip.size(), p + clip.size() + 100));
  TEST_ASSERT_FALSE(voicePlays(p - 100, p));
  loopFor(100, 20);
  voiceStop();
  TEST_ASSERT_EQUAL(1, linesWith("Voice: stopped"));
  TEST_ASSERT_FALSE(voicePlays(p, p + clip.size()));
  TEST_ASSERT_EQUAL(0, voiceLevel());
  const size_t played = M5.Speaker.played.size();
  loopFor(50, 10);
  TEST_ASSERT_EQUAL(played, M5.Speaker.played.size());
  TEST_ASSERT_TRUE(voicePlaying());  // its buffers outlive the stop a moment
  loopFor(100, 10);
  TEST_ASSERT_FALSE(voicePlaying());
  TEST_ASSERT_EQUAL(1, linesWith(", stopped\n"));
  M5.Speaker.played.clear();
  voicePlay(next.data(), next.size());
  loopFor(1000, 20);
  assertPlayed(decoded(next));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_clip_plays_every_sample_once_in_order);
  RUN_TEST(test_a_slow_loop_runs_dry_and_says_so);
  RUN_TEST(test_each_rate_plays_whole);
  RUN_TEST(test_a_new_clip_cuts_off_the_one_playing);
  RUN_TEST(test_bytes_that_are_not_a_clip_leave_the_clip_playing);
  RUN_TEST(test_nothing_plays_after_done);
  RUN_TEST(test_the_mouth_opens_while_the_speaker_plays_a_loud_block);
  RUN_TEST(test_block_levels_are_mean_magnitudes);
  RUN_TEST(test_a_stop_queues_no_more_and_the_next_clip_plays_whole);
  return UNITY_END();
}
