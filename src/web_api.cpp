#include "web_api.h"
#include <stdarg.h>
#include <stddef.h>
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

struct SetupField {
  const char* key;
  size_t offset;
  size_t maxDecoded;
  bool required;
  size_t leastIfSet;
};
constexpr SetupField SETUP_FIELDS[] = {
  {"ssid", offsetof(HomeSetup, ssid),       SSID_MAX,        true,  1},
  {"pass", offsetof(HomeSetup, pass),       WIFI_PASS_MAX,   false, WIFI_PASS_MIN},
  {"host", offsetof(HomeSetup, brokerHost), BROKER_HOST_MAX, false, 1},
  {"user", offsetof(HomeSetup, brokerUser), BROKER_USER_MAX, false, 1},
  {"key",  offsetof(HomeSetup, brokerPass), BROKER_PASS_MAX, false, 1},
  {"tz",   offsetof(HomeSetup, tz),         TZ_MAX,          true,  1},
};

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

const char* decode(const char* at, const char* end, char* out, size_t max, size_t& len) {
  len = 0;
  while (at < end) {
    char c = *at++;
    if (c == '+') {
      c = ' ';
    } else if (c == '%') {
      const int hi = end - at >= 2 ? hexDigit(at[0]) : -1;
      const int lo = hi >= 0 ? hexDigit(at[1]) : -1;
      if (lo < 0) return "bad encoding";
      c = static_cast<char>(hi * 16 + lo);
      at += 2;
    }
    if (c == '\0') return "bad encoding";
    if (len == max) return "too long";
    out[len++] = c;
  }
  out[len] = '\0';
  return nullptr;
}

bool isLetter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

bool looksLikePosixTz(const char* tz) {
  if (!isLetter(tz[0]) && tz[0] != '<') return false;
  bool digit = false;
  for (const char* c = tz; *c; c++) {
    if (*c >= '0' && *c <= '9') {
      digit = true;
    } else if (!isLetter(*c) && !strchr("+-,.:/<>", *c)) {
      return false;
    }
  }
  return digit;
}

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

Topics topicsFor(const char* id) {
  Topics t;
  snprintf(t.state, sizeof(t.state), "tama/%s/state", id);
  snprintf(t.action, sizeof(t.action), "tama/%s/action", id);
  snprintf(t.online, sizeof(t.online), "tama/%s/online", id);
  return t;
}

size_t stateJson(const PetState& s, uint32_t at, char* out, size_t cap) {
  const size_t pet = petJson(s, out, cap);
  if (pet == 0) return 0;
  Writer w{out, cap, pet - 1};  // over petJson's closing brace
  w.add(",\"at\":%lu}", (unsigned long)at);
  return w.fits ? w.used : 0;
}

Posted mqttAction(ActionQueue& queue, const Topics& topics, const char* topic, const uint8_t* payload,
                  size_t size) {
  if (strcmp(topic, topics.action) != 0) return {404, std::nullopt};
  return postAction(queue, reinterpret_cast<const char*>(payload), size);
}

SetupPosted postSetup(const char* body, size_t size) {
  SetupPosted p{200, "", nullptr, {}};
  auto refuse = [&p](int status, const char* field, const char* error) {
    p = SetupPosted{status, field, error, {}};
    return p;
  };
  if (size > SETUP_BODY_MAX) return refuse(413, "", "too long");
  const char* const end = body + size;
  unsigned seen = 0;
  for (const char* at = body; at < end;) {
    const char* amp = static_cast<const char*>(memchr(at, '&', end - at));
    if (!amp) amp = end;
    const char* eq = static_cast<const char*>(memchr(at, '=', amp - at));
    const SetupField* field = nullptr;
    for (const SetupField& f : SETUP_FIELDS) {
      if (eq && strlen(f.key) == size_t(eq - at) && memcmp(f.key, at, eq - at) == 0) field = &f;
    }
    if (!field) return refuse(400, "", "unknown");
    const unsigned bit = 1u << (field - SETUP_FIELDS);
    if (seen & bit) return refuse(400, field->key, "twice");
    seen |= bit;
    size_t len = 0;
    char* out = reinterpret_cast<char*>(&p.setup) + field->offset;
    if (const char* error = decode(eq + 1, amp, out, field->maxDecoded, len)) return refuse(400, field->key, error);
    if (len == 0 && field->required) return refuse(400, field->key, "empty");
    if (len > 0 && len < field->leastIfSet) return refuse(400, field->key, "too short");
    at = amp == end ? end : amp + 1;
  }
  for (const SetupField& f : SETUP_FIELDS) {
    if (!(seen & (1u << (&f - SETUP_FIELDS)))) return refuse(400, f.key, "missing");
  }
  if (!looksLikePosixTz(p.setup.tz)) return refuse(400, "tz", "not a time zone");
  return p;
}
