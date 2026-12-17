#include "web_api.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr const char* ACTION_KEYS[] = {"feed", "snack", "play", "clean", "sleep", "wake", "medicine"};
constexpr int NUM_ACTIONS = sizeof(ACTION_KEYS) / sizeof(ACTION_KEYS[0]);
static_assert(NUM_ACTIONS == static_cast<int>(Action::Medicine) + 1, "one key per Action");

// Reads a body token by token. Each take() skips spaces, then consumes `token` or fails.
struct Reader {
  const char* at;
  const char* end;

  void spaces() {
    while (at < end && (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n')) at++;
  }

  bool take(const char* token) {
    spaces();
    const size_t n = strlen(token);
    if (size_t(end - at) < n || memcmp(at, token, n) != 0) return false;
    at += n;
    return true;
  }
};

// Appends to a fixed buffer, and remembers if anything didn't fit.
struct Writer {
  char* out;
  size_t cap;
  size_t used = 0;
  bool fits = true;

  void add(const char* format, ...) {
    if (!fits) return;
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(out + used, cap - used, format, args);
    va_end(args);
    if (n < 0 || size_t(n) >= cap - used) {
      fits = false;
      return;
    }
    used += n;
  }
};

}  // namespace

const char* actionKey(Action a) { return ACTION_KEYS[static_cast<uint8_t>(a)]; }

std::optional<Action> parseAction(const char* body, size_t size) {
  Reader r{body, body + size};
  if (!r.take("{") || !r.take("\"action\"") || !r.take(":") || !r.take("\"")) return std::nullopt;
  const char* key = r.at;
  while (r.at < r.end && *r.at != '"') r.at++;
  const size_t keySize = r.at - key;
  if (!r.take("\"") || !r.take("}")) return std::nullopt;
  r.spaces();
  if (r.at != r.end) return std::nullopt;
  for (int i = 0; i < NUM_ACTIONS; i++) {
    if (strlen(ACTION_KEYS[i]) == keySize && memcmp(ACTION_KEYS[i], key, keySize) == 0) {
      return static_cast<Action>(i);
    }
  }
  return std::nullopt;
}

Posted postAction(ActionQueue& queue, const char* body, size_t size) {
  if (size > ACTION_BODY_MAX) return {413, std::nullopt};
  const std::optional<Action> action = parseAction(body, size);
  if (!action) return {400, std::nullopt};
  return {queue.push(*action) ? 202 : 503, action};
}

size_t petJson(const PetState& s, char* out, size_t cap) {
  Writer w{out, cap};
  w.add("{\"stage\":\"%s\",\"form\":\"%s\",\"full\":%u,\"happy\":%u,\"hyg\":%u,\"energy\":%u,"
        "\"poops\":%u,\"asleep\":%s,\"sick\":%s,\"age\":%lu,\"mistakes\":%u,\"last\":%lu,\"can\":[",
        stageName(s.stage), formName(s.form), s.fullness, s.happiness, s.hygiene, s.energy, s.poops,
        s.asleep ? "true" : "false", s.sick ? "true" : "false", (unsigned long)s.ageMinutes,
        s.careMistakes, (unsigned long)s.lastTickEpoch);
  const char* comma = "";
  for (int i = 0; i < NUM_ACTIONS; i++) {
    PetState tried = s;
    if (!petApply(tried, static_cast<Action>(i))) continue;
    w.add("%s\"%s\"", comma, ACTION_KEYS[i]);
    comma = ",";
  }
  w.add("]}");
  return w.fits ? w.used : 0;
}
