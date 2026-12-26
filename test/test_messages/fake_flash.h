// The fake NOR flash under test_messages and test_voices: 64 KB, the notes' part or the voice's.
#pragma once
#include <string.h>
#include <unity.h>
#include <vector>
#include "messages.h"

using Bytes = std::vector<uint8_t>;
static_assert(VOICE_BYTES == NOTES_BYTES, "one fake flash holds either part");

static uint32_t xorshift(uint32_t& x) {
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}

// NOR flash over an array: an erase sets whole sectors to 0xFF, and a write can only clear bits.
// A write that needs a 0 bit to become 1 is a write into a sector not erased, and fails the test.
// It starts full of old bytes, as the spiffs partition may be after M8.
struct FakeFlash : NoteFlash {
  Bytes mem = Bytes(NOTES_BYTES);
  long ops = 0;
  long cutAt = -1;           // the power goes off during this op: it lands part way, and every later op fails
  bool tornAllButLast = false;  // a cut write lands all but its last byte, else its first half
  long failAt = -1;          // this op fails and changes nothing, and later ones work
  long rotAt = -1;           // this write reports success with a bit of it wrong
  int erases = 0, writes = 0;
  std::vector<int> sectorErases = std::vector<int>(NOTES_BYTES / SECTOR);
  bool off = false;

  FakeFlash() {
    uint32_t x = 0xC0FFEE;
    for (uint8_t& b : mem) b = static_cast<uint8_t>(xorshift(x) >> 24);
  }

  void powerBack() {
    off = false;
    cutAt = failAt = rotAt = -1;
  }

  static void inBounds(uint32_t at, size_t n) {
    if (at > NOTES_BYTES || n > NOTES_BYTES - at) TEST_FAIL_MESSAGE("flash access outside the 64 KB");
  }

  bool read(uint32_t at, void* out, size_t n) override {
    inBounds(at, n);
    const long op = ops++;
    if (off || op == failAt) return false;
    if (op == cutAt) {
      off = true;
      return false;
    }
    memcpy(out, &mem[at], n);
    return true;
  }

  bool write(uint32_t at, const void* in, size_t n) override {
    inBounds(at, n);
    const long op = ops++;
    if (off || op == failAt) return false;
    const uint8_t* p = static_cast<const uint8_t*>(in);
    for (size_t i = 0; i < n; ++i) {
      if ((mem[at + i] & p[i]) != p[i]) {
        TEST_FAIL_MESSAGE("a write needs a 0 bit to become 1: its sector was not erased");
      }
    }
    ++writes;
    size_t lands = n;
    if (op == cutAt) {
      off = true;
      lands = tornAllButLast ? n - 1 : n / 2;
      if (lands < n) mem[at + lands] &= p[lands] | 0x0F;  // the next byte half programmed
    }
    for (size_t i = 0; i < lands; ++i) mem[at + i] &= p[i];
    if (op == rotAt) mem[at] ^= 0x01;
    return op != cutAt;
  }

  bool erase(uint32_t at, size_t n) override {
    if (at % SECTOR != 0 || n % SECTOR != 0 || n == 0) TEST_FAIL_MESSAGE("erase of part of a sector");
    inBounds(at, n);
    const long op = ops++;
    if (off || op == failAt) return false;
    ++erases;
    for (size_t sec = at / SECTOR; sec < (at + n) / SECTOR; ++sec) ++sectorErases[sec];
    memset(&mem[at], 0xFF, op == cutAt ? n / 2 : n);
    if (op == cutAt) off = true;
    return op != cutAt;
  }
};
