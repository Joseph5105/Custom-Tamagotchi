#include <M5Unified.h>
#include <algorithm>
#include <new>
#include <optional>
#include "adpcm.h"
#include "voice.h"

// M5.Speaker's channel for voice. tone() takes a free channel counting down from 7, so the jingles
// play beside it. A jingle's rest calls M5.Speaker.stop(), which cuts every channel: the voice
// then runs dry for a moment and goes on.
constexpr uint8_t CHANNEL = 0;

// A buffer holds 3 blocks: 1,515 samples, 95 ms at 16 kHz. The speaker holds two buffers, the one
// playing and the next. The loop refills the first when the speaker lets it go, so a loop may take
// the next one's 95 ms, plus the speaker's own I2S buffers (8 of 256 samples at 48 kHz, 43 ms),
// before the voice runs dry. Loops take 34 to 70 ms (Notes from 13b).
constexpr size_t BUF_BLOCKS = 3;
constexpr size_t BUF_SAMPLES = BUF_BLOCKS * ADPCM_BLOCK_SAMPLES;

// The two buffers, 6,060 B, on the heap only while a clip plays. They are freed only once the channel
// is idle, since the speaker's task reads them: a clip cut off by the next keeps them.
static int16_t* bufs = nullptr;
static std::optional<Clip> clip;  // the clip playing
static uint32_t nextBlock;        // the next block to decode
static uint8_t nextBuf;           // the buffer it goes into
static uint32_t startMs, lastMs;  // when it started, and when voiceUpdate() last ran
static uint32_t loopMaxMs;        // the longest time between two voiceUpdate() calls while it plays
static uint32_t dry;              // times the speaker had played every buffer queued, mid-clip
static bool stopped;              // voiceStop() cut it off
static uint32_t stoppedMs;        // when
// The speaker's task may still read the buffer it played when stop() cut it, after isPlaying() says
// 0 (Speaker_Class.hpp), so the buffers outlive a stop by this long.
constexpr uint32_t STOP_GRACE_MS = 100;
// The loudness of the blocks decoded last, by block number: the one the speaker plays and the
// buffers queued after it, 2 x BUF_BLOCKS at most, so the speaker never gets past the ring.
constexpr uint32_t LEVELS = 8;
static_assert(LEVELS > 2 * BUF_BLOCKS, "the ring holds every block the speaker holds");
static uint16_t levels[LEVELS];

bool voicePlay(const uint8_t* bytes, size_t n) {
  const std::optional<Clip> parsed = parseClip(bytes, n);
  if (!parsed) {
    Serial.printf("Voice: not a clip, %u B\n", (unsigned)n);
    return false;
  }
  if (!bufs) bufs = new (std::nothrow) int16_t[2 * BUF_SAMPLES];
  if (!bufs) {
    Serial.println("Voice: no memory for its buffers");
    return false;
  }
  clip = parsed;
  nextBlock = nextBuf = loopMaxMs = dry = 0;
  stopped = false;
  startMs = lastMs = millis();
  Serial.printf("Voice: play %lu Hz, %lu samples, %lu ms, %u B, vol %u\n", (unsigned long)clip->rate,
                (unsigned long)clip->samples, (unsigned long)(uint64_t(clip->samples) * 1000 / clip->rate),
                (unsigned)n, M5.Speaker.getVolume());
  voiceUpdate();
  return true;
}

void voiceUpdate() {
  if (!clip) return;
  const uint32_t now = millis();
  loopMaxMs = std::max(loopMaxMs, now - lastMs);
  lastMs = now;
  const uint32_t blocks = clipBlockCount(*clip);
  // A slot comes free once the speaker has read its buffer, and only then is that buffer refilled.
  // The clip's first buffer takes the place of whatever the channel plays.
  while (nextBlock < blocks && (nextBlock == 0 || M5.Speaker.isPlaying(CHANNEL) < 2)) {
    const bool first = nextBlock == 0;
    if (!first && M5.Speaker.isPlaying(CHANNEL) == 0) ++dry;
    int16_t* buf = bufs + nextBuf * BUF_SAMPLES;
    size_t n = 0;
    for (size_t b = 0; b < BUF_BLOCKS && nextBlock < blocks; ++b) {
      const size_t got = clipDecodeBlock(*clip, nextBlock, buf + n);
      levels[nextBlock++ % LEVELS] = blockLevel(buf + n, got);
      n += got;
    }
    if (!M5.Speaker.playRaw(buf, n, clip->rate, false, 1, CHANNEL, first)) {
      Serial.println("Voice: the speaker refused a buffer");
      nextBlock = blocks;  // what is queued plays out, then it ends as usual
      break;
    }
    nextBuf ^= 1;
  }
  if (nextBlock == blocks && M5.Speaker.isPlaying(CHANNEL) == 0 && (!stopped || now - stoppedMs >= STOP_GRACE_MS)) {
    Serial.printf("Voice: done %lu Hz, %lu ms after play, loop_max %lu ms, dry %lu%s\n", (unsigned long)clip->rate,
                  (unsigned long)(now - startMs), (unsigned long)loopMaxMs, (unsigned long)dry,
                  stopped ? ", stopped" : "");
    clip.reset();
    delete[] bufs;
    bufs = nullptr;
  }
}

bool voicePlaying() { return clip.has_value(); }

uint16_t voiceLevel() {
  if (!clip || stopped) return 0;
  // The block the clock says the speaker is at. A loop that ran dry leaves the speaker behind it,
  // and the ring then holds only blocks after it: the level is 0 until the speaker catches up.
  const uint32_t block = uint64_t(millis() - startMs) * clip->rate / 1000 / ADPCM_BLOCK_SAMPLES;
  if (block >= nextBlock || nextBlock - block > LEVELS) return 0;
  return levels[block % LEVELS];
}

bool voicePlays(const uint8_t* from, const uint8_t* to) {
  if (!clip || stopped) return false;
  const uint8_t* start = clip->blocks - CLIP_HEADER;
  return start < to && from < start + clipBytes(clip->samples);
}

void voiceStop() {
  if (!clip || stopped) return;
  stopped = true;
  stoppedMs = millis();
  nextBlock = clipBlockCount(*clip);  // nothing more is decoded
  M5.Speaker.stop(CHANNEL);
  Serial.println("Voice: stopped");
}
