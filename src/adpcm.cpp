#include "adpcm.h"

namespace {

// The IMA ADPCM tables, as every IMA decoder has them.
constexpr int16_t STEPS[89] = {
  7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
  31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
  130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
  544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
  2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
  9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int8_t INDEX_STEP[8] = {-1, -1, -1, -1, 2, 4, 6, 8};  // by the nibble's low 3 bits
constexpr int MAX_INDEX = 88;

uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}

// The reference decoder's adds and shifts, not a multiply: the encoders must round the same way.
int16_t nextSample(int& predictor, int& index, uint8_t nibble) {
  const int step = STEPS[index];
  int diff = step >> 3;
  if (nibble & 4) diff += step;
  if (nibble & 2) diff += step >> 1;
  if (nibble & 1) diff += step >> 2;
  predictor += nibble & 8 ? -diff : diff;
  predictor = predictor < -32768 ? -32768 : predictor > 32767 ? 32767 : predictor;
  index += INDEX_STEP[nibble & 7];
  index = index < 0 ? 0 : index > MAX_INDEX ? MAX_INDEX : index;
  return static_cast<int16_t>(predictor);
}

}  // namespace

uint64_t clipBytes(uint32_t samples) {
  const uint32_t last = samples % ADPCM_BLOCK_SAMPLES;
  return CLIP_HEADER + uint64_t(samples / ADPCM_BLOCK_SAMPLES) * ADPCM_BLOCK_BYTES + (last ? 4 + last / 2 : 0);
}

std::optional<uint64_t> clipLength(const uint8_t* bytes, size_t n) {
  if (n < CLIP_HEADER || get32(bytes) != CLIP_MAGIC) return std::nullopt;
  const uint32_t rate = get32(bytes + 4), samples = get32(bytes + 8);
  if (rate < CLIP_RATE_MIN || rate > CLIP_RATE_MAX || samples == 0) return std::nullopt;
  return clipBytes(samples);
}

std::optional<Clip> parseClip(const uint8_t* bytes, size_t n) {
  if (clipLength(bytes, n) != n) return std::nullopt;
  return Clip{get32(bytes + 4), get32(bytes + 8), bytes + CLIP_HEADER};
}

uint32_t clipBlockCount(const Clip& clip) {
  return (clip.samples + ADPCM_BLOCK_SAMPLES - 1) / ADPCM_BLOCK_SAMPLES;
}

size_t clipDecodeBlock(const Clip& clip, uint32_t block, int16_t* out) {
  const uint32_t first = block * ADPCM_BLOCK_SAMPLES;
  const size_t count = clip.samples - first < ADPCM_BLOCK_SAMPLES ? clip.samples - first : ADPCM_BLOCK_SAMPLES;
  const uint8_t* p = clip.blocks + size_t(block) * ADPCM_BLOCK_BYTES;
  int predictor = static_cast<int16_t>(p[0] | p[1] << 8);
  // A step index over 88 only comes from a damaged clip: it plays as the loudest step, not past the table.
  int index = p[2] > MAX_INDEX ? MAX_INDEX : p[2];
  out[0] = static_cast<int16_t>(predictor);
  for (size_t i = 1; i < count; ++i) {
    const uint8_t byte = p[4 + (i - 1) / 2];
    out[i] = nextSample(predictor, index, (i & 1) ? byte & 0x0F : byte >> 4);
  }
  return count;
}

uint16_t blockLevel(const int16_t* samples, size_t n) {
  if (n == 0) return 0;
  uint64_t sum = 0;
  for (size_t i = 0; i < n; ++i) sum += samples[i] < 0 ? -int32_t(samples[i]) : samples[i];
  return static_cast<uint16_t>(sum / n);
}
