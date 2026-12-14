#pragma once
#include <stdint.h>

// When the screen dims, turns off, and the Stick deep sleeps (ARCHITECTURE.md section 11).
// Plain C++ with no M5 include, so pio test -e native tests it. src/power.cpp drives the
// hardware from these states.

enum class PowerState : uint8_t { Awake, Dim, Off, Sleep };  // in the order idle time reaches them
constexpr const char* POWER_NAMES[] = {"awake", "dim", "off", "sleep"};

struct IdleTimes { uint32_t dimMs, offMs, sleepMs; };  // time without a press before each state
constexpr IdleTimes IDLE_TIMES = {30 * 1000, 60 * 1000, 5 * 60 * 1000};

struct Idle {
  IdleTimes times;
  uint32_t lastPressMs;
  PowerState state;
  bool waking;  // the press that woke the Stick or its screen is still down: it does nothing else
};

// Awake now. `dark`: as if idle for the whole sleep time already, so a timer wake that finds
// nothing to do sleeps again at once. `waking`: the button that woke the Stick may still be down.
inline Idle idleBegin(const IdleTimes& times, uint32_t nowMs, bool dark, bool waking) {
  return {times, nowMs - (dark ? times.sleepMs : 0), dark ? PowerState::Off : PowerState::Awake,
          waking};
}

// One loop. `events`: a button event this loop. `held`: a button is down now. `sleepAllowed`:
// false on USB power, where the screen still turns off but the Stick stays awake.
// Returns true when this loop's button events belong to a press that woke the screen, so the
// caller drops them. millis() wrapping does no harm: only differences are used.
inline bool idleStep(Idle& s, uint32_t nowMs, bool events, bool held, bool sleepAllowed) {
  if (events || held) {
    if (s.state != PowerState::Awake) s.waking = true;
    s.lastPressMs = nowMs;
  }
  const bool drop = s.waking;
  if (!held) s.waking = false;
  const uint32_t idle = nowMs - s.lastPressMs;
  s.state = sleepAllowed && idle >= s.times.sleepMs ? PowerState::Sleep
          : idle >= s.times.offMs                   ? PowerState::Off
          : idle >= s.times.dimMs                   ? PowerState::Dim
                                                    : PowerState::Awake;
  return drop;
}
