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

bool sameText(const char* a, size_t n, const char* b) { return strlen(b) == n && memcmp(a, b, n) == 0; }

bool sameName(const char* a, size_t n, const char* b) {
  if (strlen(b) != n) return false;
  for (size_t i = 0; i < n; i++) {
    const char x = a[i] >= 'A' && a[i] <= 'Z' ? a[i] + 32 : a[i];
    const char y = b[i] >= 'A' && b[i] <= 'Z' ? b[i] + 32 : b[i];
    if (x != y) return false;
  }
  return true;
}

void trim(const char*& at, const char*& end) {
  while (at < end && (*at == ' ' || *at == '\t')) at++;
  while (end > at && (end[-1] == ' ' || end[-1] == '\t')) end--;
}

struct Route {
  const char* path;
  Path id;
  Method method;
  const char* allow;
  size_t bodyMax;
};
constexpr Route ROUTES[] = {
  {"/",           Path::Page,   Method::Get,  "GET",  0},
  {"/app.js",     Path::Script, Method::Get,  "GET",  0},
  {"/api/pet",    Path::Pet,    Method::Get,  "GET",  0},
  {"/api/action", Path::Action, Method::Post, "POST", ACTION_BODY_MAX},
  {"/api/setup",  Path::Setup,  Method::Post, "POST", SETUP_BODY_MAX},
};

Reply reply(int status, const char* note, const char* format, ...) {
  Reply r{status, Body::Json, nullptr, {}, {}};
  snprintf(r.note, sizeof(r.note), "%s", note);
  va_list args;
  va_start(args, format);
  vsnprintf(r.json, sizeof(r.json), format, args);
  va_end(args);
  return r;
}

Reply error(int status, const char* what) { return reply(status, what, "{\"error\":\"%s\"}", what); }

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

std::optional<UpdateCommand> parseUpdateCommand(const char* body, size_t size) {
  Reader r{body, body + size};
  if (!r.take("{") || !r.take("\"cmd\"") || !r.take(":")) return std::nullopt;
  UpdateCommand c{UpdateCommand::Check, 0, false};
  if (r.take("\"install\"")) {
    if (!r.take(",") || !r.take("\"version\"") || !r.take(":")) return std::nullopt;
    r.spaces();
    const char* digits = r.at;
    while (r.at < r.end && *r.at >= '0' && *r.at <= '9' && r.at - digits < 6) {
      c.version = c.version * 10 + uint32_t(*r.at - '0');
      r.at++;
    }
    if (r.at == digits || *digits == '0' || (r.at < r.end && *r.at >= '0' && *r.at <= '9')) return std::nullopt;
    c.kind = UpdateCommand::Install;
    if (r.take(",")) {
      if (!r.take("\"retry\"") || !r.take(":") || !r.take("true")) return std::nullopt;
      c.retry = true;
    }
  } else if (!r.take("\"check\"")) {
    return std::nullopt;
  }
  if (!r.take("}")) return std::nullopt;
  r.spaces();
  if (r.at != r.end) return std::nullopt;
  return c;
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
  snprintf(t.msg, sizeof(t.msg), "tama/%s/msg", id);
  return t;
}

size_t stateJson(const PetState& s, const Firmware& fw, uint32_t at, const Inbox& inbox, char* out, size_t cap) {
  const size_t pet = petJson(s, out, cap);
  if (pet == 0) return 0;
  Writer w{out, cap, pet - 1};  // over petJson's closing brace
  w.add(",\"fw\":%lu", (unsigned long)fw.running);
  if (fw.available) w.add(",\"fwnew\":%lu", (unsigned long)fw.available);
  if (fw.failed) w.add(",\"fwfail\":%lu", (unsigned long)fw.failed);
  w.add(",\"at\":%lu,\"notes\":%u,\"read\":%lu,\"voice\":%lu,\"heard\":%lu}", (unsigned long)at, inbox.notes,
        (unsigned long)inbox.read, (unsigned long)inbox.voice, (unsigned long)inbox.heard);
  return w.fits ? w.used : 0;
}

Posted mqttAction(ActionQueue& queue, const Topics& topics, const char* topic, const uint8_t* payload,
                  size_t size) {
  if (strcmp(topic, topics.action) != 0) return {404, std::nullopt};
  if (size > ACTION_BODY_MAX) return {413, std::nullopt};
  const char* body = reinterpret_cast<const char*>(payload);
  if (const std::optional<UpdateCommand> c = parseUpdateCommand(body, size)) return {202, std::nullopt, c};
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

SetupPosted SetupPrompt::offer(const char* body, size_t size, uint32_t nowMs) {
  if (waiting_) return {409, "", "waiting", {}};
  SetupPosted p = postSetup(body, size);
  if (p.status != 200) return p;
  setup_ = p.setup;
  p.setup = {};
  waiting_ = true;
  sinceMs_ = nowMs;
  p.status = 202;
  return p;
}

uint32_t SetupPrompt::leftMs(uint32_t nowMs) const {
  if (!waiting_) return 0;
  const uint32_t waited = nowMs - sinceMs_;
  return waited >= WAIT_MS ? 0 : WAIT_MS - waited;
}

std::optional<HomeSetup> SetupPrompt::answer(bool save) {
  if (!shown_) return std::nullopt;
  const std::optional<HomeSetup> saved = save ? std::optional<HomeSetup>(setup_) : std::nullopt;
  wipe();
  return saved;
}

bool SetupPrompt::expire(uint32_t nowMs) {
  if (!waiting_ || nowMs - sinceMs_ < WAIT_MS) return false;
  wipe();
  return true;
}

void SetupPrompt::wipe() {
  memset(&setup_, 0, sizeof(setup_));
  waiting_ = shown_ = false;
}

std::optional<RequestHead> parseHead(const char* head, size_t size) {
  const char* const end = head + size;
  const char* eol = static_cast<const char*>(memmem(head, size, "\r\n", 2));
  if (!eol) eol = end;

  // The request line: <method> <target> HTTP/1.x
  const char* sp1 = static_cast<const char*>(memchr(head, ' ', eol - head));
  if (!sp1 || sp1 == head) return std::nullopt;
  for (const char* c = head; c < sp1; c++) {
    if (*c < 'A' || *c > 'Z') return std::nullopt;
  }
  const char* target = sp1 + 1;
  const char* sp2 = static_cast<const char*>(memchr(target, ' ', eol - target));
  if (!sp2 || *target != '/') return std::nullopt;
  if (!sameText(sp2 + 1, eol - sp2 - 1, "HTTP/1.1") && !sameText(sp2 + 1, eol - sp2 - 1, "HTTP/1.0")) {
    return std::nullopt;
  }
  RequestHead h{Method::Other, Path::Unknown, false, Origin::None, false, false, LENGTH_NONE};
  if (sameText(head, sp1 - head, "GET")) h.method = Method::Get;
  if (sameText(head, sp1 - head, "POST")) h.method = Method::Post;
  const char* query = static_cast<const char*>(memchr(target, '?', sp2 - target));
  const char* pathEnd = query ? query : sp2;
  for (const Route& route : ROUTES) {
    if (sameText(target, pathEnd - target, route.path)) h.path = route.id;
  }

  unsigned hosts = 0, origins = 0, types = 0, tamas = 0, lengths = 0;
  bool chunked = false;
  for (const char* at = eol; at < end;) {
    at += 2;  // over the CRLF
    const char* lineEnd = static_cast<const char*>(memmem(at, end - at, "\r\n", 2));
    if (!lineEnd) lineEnd = end;
    const char* colon = static_cast<const char*>(memchr(at, ':', lineEnd - at));
    if (!colon || colon == at || *at == ' ' || *at == '\t') return std::nullopt;
    const char* value = colon + 1;
    const char* valueEnd = lineEnd;
    if (memchr(value, '\r', valueEnd - value) || memchr(value, '\n', valueEnd - value)) return std::nullopt;
    trim(value, valueEnd);
    const size_t n = valueEnd - value;
    if (sameName(at, colon - at, "Host")) {
      hosts++;
      h.hostOk = sameText(value, n, STICK_HOST) || (n > 3 && sameText(value, n - 3, STICK_HOST) &&
                                                    sameText(valueEnd - 3, 3, ":80"));
    } else if (sameName(at, colon - at, "Origin")) {
      origins++;
      h.origin = sameText(value, n, STICK_ORIGIN) ? Origin::Ours : Origin::Other;
    } else if (sameName(at, colon - at, "Content-Type")) {
      types++;
      const char* semi = static_cast<const char*>(memchr(value, ';', n));
      const char* typeEnd = semi ? semi : valueEnd;
      trim(value, typeEnd);
      h.json = sameName(value, typeEnd - value, "application/json");
    } else if (sameName(at, colon - at, "X-Tama")) {
      tamas++;
      h.tama = sameText(value, n, "1");
    } else if (sameName(at, colon - at, "Content-Length")) {
      lengths++;
      long length = n == 0 || n > 9 ? LENGTH_BAD : 0;
      for (const char* c = value; length >= 0 && c < valueEnd; c++) {
        length = *c >= '0' && *c <= '9' ? length * 10 + (*c - '0') : LENGTH_BAD;
      }
      h.length = length;
    } else if (sameName(at, colon - at, "Transfer-Encoding")) {
      chunked = true;
    }
    at = lineEnd;
  }
  if (hosts != 1) h.hostOk = false;
  if (origins > 1) h.origin = Origin::Other;
  if (types > 1) h.json = false;
  if (tamas > 1) h.tama = false;
  if (lengths > 1 || chunked) h.length = LENGTH_BAD;
  return h;
}

std::optional<Reply> checkHead(const RequestHead& h) {
  if (!h.hostOk) return error(421, "wrong host");
  const Route* route = nullptr;
  for (const Route& r : ROUTES) {
    if (r.id == h.path) route = &r;
  }
  if (!route) return error(404, "not found");
  if (h.method != route->method) {
    Reply r = error(405, "method not allowed");
    r.allow = route->allow;
    return r;
  }
  if (h.method != Method::Post) return std::nullopt;
  if (h.origin == Origin::Other) return error(403, "other origin");
  if (h.path == Path::Action && !h.json) return error(415, "not json");
  if (h.path == Path::Setup && !h.tama) return error(403, "no X-Tama");
  if (h.length == LENGTH_NONE) return error(411, "no length");
  if (h.length == LENGTH_BAD) return error(400, "bad length");
  if (size_t(h.length) > route->bodyMax) return error(413, "too long");
  return std::nullopt;
}

Reply answer(const RequestHead& h, const char* body, size_t size, Stick& stick) {
  switch (h.path) {
    case Path::Page:   return {200, Body::Page, nullptr, {}, {}};
    case Path::Script: return {200, Body::Script, nullptr, {}, {}};
    case Path::Pet: {
      Reply r{200, Body::Json, nullptr, {}, {}};
      petJson(stick.pet, r.json, sizeof(r.json));  // PET_JSON_MAX fits every pet
      return r;
    }
    case Path::Action: {
      const Posted p = postAction(stick.queue, body, size);
      const char* key = p.action ? actionKey(*p.action) : "-";
      if (p.status == 202) return reply(202, key, "{\"queued\":\"%s\"}", key);
      return reply(p.status, key, "{\"error\":\"%s\"}", p.status == 503 ? "busy" : "unknown action");
    }
    case Path::Setup: {
      const SetupPosted p = stick.prompt.offer(body, size, stick.nowMs);
      if (p.status == 202) return reply(202, "waiting for A", "{\"ok\":true,\"confirm\":\"on the Stick\"}");
      char note[sizeof(Reply::note)];
      snprintf(note, sizeof(note), "%s%s%s", p.field, p.field[0] ? " " : "", p.error);
      return reply(p.status, note, "{\"error\":\"%s\",\"field\":\"%s\"}", p.error, p.field);
    }
    case Path::Unknown: break;
  }
  return error(404, "not found");
}

Reply refusal(int status, const char* what) { return error(status, what); }

const char* reasonPhrase(int status) {
  switch (status) {
    case 200: return "OK";
    case 202: return "Accepted";
    case 400: return "Bad Request";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 411: return "Length Required";
    case 413: return "Content Too Large";
    case 415: return "Unsupported Media Type";
    case 421: return "Misdirected Request";
    case 431: return "Request Header Fields Too Large";
    case 503: return "Service Unavailable";
    default:  return "Error";
  }
}

size_t replyHead(const Reply& r, size_t bodySize, char* out, size_t cap) {
  static constexpr const char* TYPES[] = {"application/json", "text/html; charset=utf-8",
                                          "text/javascript; charset=utf-8"};  // in Body order
  Writer w{out, cap};
  w.add("HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\n"
        "Connection: close\r\n", r.status, reasonPhrase(r.status), TYPES[static_cast<uint8_t>(r.body)],
        unsigned(bodySize));
  if (r.allow) w.add("Allow: %s\r\n", r.allow);
  w.add("\r\n");
  return w.fits ? w.used : 0;
}
