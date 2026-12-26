// Just enough of M5Unified for src/voice.cpp to run on this computer (test_voice only).
#pragma once
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

inline uint32_t fakeNowMs = 0;
inline uint32_t millis() { return fakeNowMs; }

struct FakeSerial {
  std::vector<std::string> lines;
  void printf(const char* format, ...) {
    char line[200];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    lines.push_back(line);
  }
  void println(const char* line) { lines.push_back(std::string(line) + "\n"); }
};
inline FakeSerial Serial;

// M5.Speaker's queue for one channel, as Speaker_Class.inl runs it: a slot for the request playing
// and one for the next. isPlaying() counts the slots in use. A request with stop_current takes the
// next slot and cuts the one playing. Any other request into a full queue would make the caller
// wait, which the voice must never do: here it counts in `waits`. Each request's samples are copied
// when queued, and the test fails if its buffer changes before the speaker has read it.
// The speaker's I2S buffers (43 ms) aren't modelled, so the queue runs dry 43 ms sooner than on the
// Stick.
struct FakeSpeaker {
  struct Request {
    const int16_t* data;
    std::vector<int16_t> copy;
    uint32_t rate;
    bool cut;
  };
  std::vector<Request> slots;  // [0] plays, [1] is next
  size_t at = 0;               // samples of slots[0] played
  double owed = 0;             // part of a sample the clock has moved past
  std::vector<int16_t> played;
  int waits = 0;
  bool rewritten = false;      // a buffer changed while the speaker held it

  size_t isPlaying(uint8_t) const { return slots.size(); }
  void stop(uint8_t) {
    slots.clear();
    at = 0;
    owed = 0;
  }
  uint8_t getVolume() const { return 64; }
  bool playRaw(const int16_t* data, size_t n, uint32_t rate, bool, uint32_t, int, bool stop_current) {
    Request r{data, std::vector<int16_t>(data, data + n), rate, stop_current};
    if (stop_current && slots.size() == 2) slots.pop_back();
    if (slots.size() == 2) ++waits;
    else slots.push_back(r);
    return true;
  }

  // The speaker plays for ms: it reads samples at each request's rate, and takes the next request
  // when one runs out, or at once when the next cuts it. The speaker's task reads a little more of
  // a request it cuts, so that sample is read here too: a glitch if the buffer was rewritten, but a
  // use after free if it was freed.
  void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; ++i) {
      if (slots.size() == 2 && slots[1].cut) {
        volatile int16_t last = slots[0].data[at];
        (void)last;
        slots.erase(slots.begin());
        slots[0].cut = false;
        at = 0;
      }
      if (slots.empty()) {
        owed = 0;
        continue;
      }
      owed += slots[0].rate / 1000.0;
      while (owed >= 1 && !slots.empty()) {
        Request& r = slots[0];
        if (r.data[at] != r.copy[at]) rewritten = true;
        played.push_back(r.copy[at++]);
        owed -= 1;
        if (at == r.copy.size()) {
          slots.erase(slots.begin());
          at = 0;
        }
      }
    }
  }
};

struct FakeM5 {
  FakeSpeaker Speaker;
};
inline FakeM5 M5;
