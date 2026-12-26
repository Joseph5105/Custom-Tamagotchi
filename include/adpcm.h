#pragma once
#include <stddef.h>
#include <stdint.h>
#include <optional>

// Voice clips (ARCHITECTURE.md section 17, Notes from 15a): IMA ADPCM, mono, 4 bits a sample.
// Plain C++ with no M5 or Arduino include, so pio test -e native tests it. tools/voice_encode.py
// writes clips, and 15b's page will too: both must decode to exactly what this decoder gives.
//
// A clip, little-endian: a 12-byte header, then its blocks.
//   0 magic "IMA1" | 4 rate u32 (Hz) | 8 samples u32
// Each block holds up to ADPCM_BLOCK_SAMPLES samples, and every block but the last holds that many.
// A block is Microsoft's IMA ADPCM block (WAV format 0x11) for one channel:
//   0 sample 0, i16 | 2 step index u8, 0 to 88 | 3 zero u8 | 4.. a nibble for each later sample,
//   two to a byte, the earlier in the low 4 bits. An odd last nibble leaves the top 4 bits 0.
// So a block of m samples is 4 + m / 2 bytes: 256 for a whole one.
constexpr size_t CLIP_HEADER = 12;
constexpr uint32_t CLIP_MAGIC = 0x31414D49;  // "IMA1"
constexpr size_t ADPCM_BLOCK_BYTES = 256;
constexpr size_t ADPCM_BLOCK_SAMPLES = 1 + (ADPCM_BLOCK_BYTES - 4) * 2;  // 505
constexpr uint32_t CLIP_RATE_MIN = 8000, CLIP_RATE_MAX = 16000;

// A clip whose header and size agree. Its blocks' bytes aren't checked: any bytes decode to some
// sound, never to a read outside the clip.
struct Clip {
  uint32_t rate;
  uint32_t samples;       // at least 1
  const uint8_t* blocks;  // inside the bytes parsed, right after the header
};

uint64_t clipBytes(uint32_t samples);  // a clip's whole size, header included

// The whole size a clip's header gives, clipBytes(samples), from its first n bytes. Nothing when
// they are under CLIP_HEADER, or the magic, the rate (CLIP_RATE_MIN to CLIP_RATE_MAX), or a sample
// count of 0 says it isn't a clip's header. A voice's chunk 0 carries only the clip's start.
std::optional<uint64_t> clipLength(const uint8_t* bytes, size_t n);

// A clip, or nothing when clipLength() refuses its header, or its size isn't the one its header gives.
std::optional<Clip> parseClip(const uint8_t* bytes, size_t n);

uint32_t clipBlockCount(const Clip& clip);

// Decodes block `block` (under clipBlockCount()) into `out`, which has room for
// ADPCM_BLOCK_SAMPLES. Returns how many samples it wrote. Each block starts afresh from its own
// header, so blocks decode in any order.
size_t clipDecodeBlock(const Clip& clip, uint32_t block, int16_t* out);

// How loud n samples are: the mean of their magnitudes, 0 to 32,768. The Talk beat opens the
// kitten's mouth on a loud block (anim.h, talkFace()).
uint16_t blockLevel(const int16_t* samples, size_t n);
