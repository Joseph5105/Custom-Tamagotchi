#pragma once
#include <stddef.h>
#include <stdint.h>
#include <optional>
#include "pet.h"

// The web app's rules (ARCHITECTURE.md section 12): plain C++ with no M5 or Arduino include, so
// pio test -e native tests them. src/net.cpp is the HTTP shell around them.

// Web actions wait here, oldest first, until main applies them one a loop, as a button press is.
class ActionQueue {
 public:
  static constexpr uint8_t CAPACITY = 4;

  bool push(Action a) {  // false: full, and nothing changes
    if (count_ == CAPACITY) return false;
    items_[(head_ + count_++) % CAPACITY] = a;
    return true;
  }

  bool empty() const { return count_ == 0; }

  std::optional<Action> pop() {
    if (count_ == 0) return std::nullopt;
    const Action a = items_[head_];
    head_ = (head_ + 1) % CAPACITY;
    count_--;
    return a;
  }

 private:
  Action items_[CAPACITY]{};
  uint8_t head_ = 0;
  uint8_t count_ = 0;
};

// POST /api/action takes {"action":"feed"}, with any action's key in place of feed.
constexpr size_t ACTION_BODY_MAX = 64;  // a longer body is refused unread
const char* actionKey(Action a);        // "feed", "snack", "play", "clean", "sleep", "wake", "medicine"
// Exactly one "action" whose value is a key above, with spaces allowed between the tokens.
// Empty for anything else.
std::optional<Action> parseAction(const char* body, size_t size);

// What POST /api/action answers. `size` is the body's whole length. `body` holds its first
// min(size, ACTION_BODY_MAX) bytes. 202: queued. 400: not an action. 413: too long. 503: queue full.
// A firmware command on tama/<id>/action (ARCHITECTURE.md section 16): {"cmd":"check"} fetches the
// signed manifest, {"cmd":"install","version":10300} installs that version. Only the version comes
// from the message, and an install goes ahead only if the signed manifest names the same one.
// {"cmd":"install","version":10300,"retry":true} installs it even though it rolled back before.
struct UpdateCommand {
  enum Kind : uint8_t { Check, Install } kind;
  uint32_t version;  // 1 to 999999 for Install, 0 for Check
  bool retry;        // Install only: a version that didn't start may install again
};
// Exactly {"cmd":"check"}, or {"cmd":"install","version":<decimal, no leading zero>} with
// ,"retry":true or nothing after the version, with spaces allowed between the tokens. Empty for
// anything else.
std::optional<UpdateCommand> parseUpdateCommand(const char* body, size_t size);

struct Posted {
  int status;
  std::optional<Action> action;  // the action queued (202) or refused for a full queue (503)
  std::optional<UpdateCommand> command = std::nullopt;  // MQTT only: a firmware command (202)
};
Posted postAction(ActionQueue& queue, const char* body, size_t size);

// GET /api/pet: the pet fields of the [state] line under the same names, and "can", the keys of
// the actions petApply() takes now. Returns the length written, or 0 if it didn't fit in `cap`.
constexpr size_t PET_JSON_MAX = 320;  // fits every pet, with room to spare
size_t petJson(const PetState& s, char* out, size_t cap);

// The MQTT link (ARCHITECTURE.md sections 14 and 17). Each Stick picks an id of DEVICE_ID_LEN
// characters once, and its topics are named after it.
constexpr size_t DEVICE_ID_LEN = 8;
constexpr size_t TOPIC_MAX = sizeof("tama/") - 1 + DEVICE_ID_LEN + sizeof("/action");  // with its NUL
struct Topics {
  char state[TOPIC_MAX];   // tama/<id>/state: stateJson(), retained
  char action[TOPIC_MAX];  // tama/<id>/action: the page's actions, QoS 1
  char online[TOPIC_MAX];  // tama/<id>/online: "1", or "0" from the Stick or its Last Will, retained
  char msg[TOPIC_MAX];     // tama/<id>/msg: the chunks of a note from the page, QoS 1 (messages.h)
};
Topics topicsFor(const char* id);

// The firmware in the state (ARCHITECTURE.md section 16): the version running, a newer signed one
// a check found, and one that was installed but didn't start. 0 for none.
struct Firmware {
  uint32_t running, available, failed;
  bool operator==(const Firmware&) const = default;
};

// What the phone sent and what became of it (ARCHITECTURE.md section 17), for the state. Ids are the
// page's, 0 for none.
struct Inbox {
  uint8_t notes;   // unread notes kept
  uint32_t read;   // the newest read note's id
  uint32_t voice;  // the kept voice's id
  uint32_t heard;  // the kept voice's id once she listened to it
  bool operator==(const Inbox&) const = default;
};

// What the Stick publishes on tama/<id>/state: petJson() with "fw", then "fwnew" and "fwfail" when
// set, then "at", the Stick's clock, then the inbox: "notes", "read", "voice" and "heard", added at
// the end (sections 16 and 17). Returns the length written, or 0 if it didn't fit in `cap`.
constexpr size_t STATE_JSON_MAX = PET_JSON_MAX + 136;
size_t stateJson(const PetState& s, const Firmware& fw, uint32_t at, const Inbox& inbox, char* out, size_t cap);

// A message from the broker. Only tama/<id>/action carries actions and firmware commands. A
// payload over ACTION_BODY_MAX gets 413, a firmware command 202 with `command`, and anything else
// goes through postAction(), the parser POST /api/action uses. Another topic gets 404 and queues
// nothing. Notes on tama/<id>/msg go to notesTake() in net, not here.
Posted mqttAction(ActionQueue& queue, const Topics& topics, const char* topic, const uint8_t* payload,
                  size_t size);

// What Online needs (ARCHITECTURE.md section 14), from the local page's setup form. Each field is
// a C string, its limit counted in bytes.
constexpr size_t SSID_MAX = 32, WIFI_PASS_MIN = 8, WIFI_PASS_MAX = 63;
constexpr size_t BROKER_HOST_MAX = 63, BROKER_USER_MAX = 32, BROKER_PASS_MAX = 64, TZ_MAX = 47;
struct HomeSetup {
  char ssid[SSID_MAX + 1];       // never empty
  char pass[WIFI_PASS_MAX + 1];  // empty for an open network, else 8 to 63 bytes
  char brokerHost[BROKER_HOST_MAX + 1];
  char brokerUser[BROKER_USER_MAX + 1];
  char brokerPass[BROKER_PASS_MAX + 1];
  char tz[TZ_MAX + 1];           // a POSIX time zone, such as PST8PDT,M3.2.0,M11.1.0. Never empty
};

// POST /api/setup takes the form a browser sends (application/x-www-form-urlencoded) with the
// fields ssid, pass, host, user, key and tz, each exactly once, in any order.
// The longest body a browser sends: each field at its limit with every byte as %XX, its key, and
// the five &s.
constexpr size_t SETUP_BODY_MAX =
  3 * (SSID_MAX + WIFI_PASS_MAX + BROKER_HOST_MAX + BROKER_USER_MAX + BROKER_PASS_MAX + TZ_MAX) +
  sizeof("ssid=&pass=&host=&user=&key=&tz=") - 1;  // 935. A longer body is refused unread
// `size` is the body's whole length. `body` holds its first min(size, SETUP_BODY_MAX) bytes.
// 200: `setup` holds the fields, decoded. 400: `field` and `error` say what is wrong. 413: too long.
// 409 comes only from SetupPrompt::offer(): a setup already waits.
struct SetupPosted {
  int status;
  const char* field;  // the field at fault, or "" when it is the whole body
  const char* error;  // "missing", "twice", "unknown", "bad encoding", "empty", "too short",
                      // "too long", "not a time zone", or "waiting" (409)
  HomeSetup setup;
};
SetupPosted postSetup(const char* body, size_t size);

// A setup that parses waits for A on the Stick (ARCHITECTURE.md section 15), in RAM only, one at a
// time. A saves it, B or WAIT_MS throws it away, and either way it is wiped.
class SetupPrompt {
 public:
  static constexpr uint32_t WAIT_MS = 60000;

  // 202: it waits from `nowMs`. 409: one waits already, and nothing is read. Else postSetup()'s 400
  // or 413. Only a 202 leaves the fields in the reply.
  SetupPosted offer(const char* body, size_t size, uint32_t nowMs);
  bool waiting() const { return waiting_; }
  uint32_t leftMs(uint32_t nowMs) const;  // 0 when nothing waits
  // The Stick drew the question. Until then answer() does nothing: a press in the loop a setup
  // arrives came before anyone could read it. Each new setup starts unshown.
  void show() { shown_ = waiting_; }
  bool shown() const { return shown_; }
  // A or B: the setup to save on A, nothing on B. Nothing, and no change, when none waits or it
  // hasn't shown.
  std::optional<HomeSetup> answer(bool save);
  bool expire(uint32_t nowMs);  // true once, when a setup's wait runs out and it is wiped

 private:
  void wipe();
  HomeSetup setup_{};
  bool waiting_ = false;
  bool shown_ = false;
  uint32_t sinceMs_ = 0;
};

// The web server (ARCHITECTURE.md section 15). net.cpp reads a request without waiting and writes
// the reply. What it decides is here.
constexpr char STICK_HOST[] = "192.168.4.1";
constexpr char STICK_ORIGIN[] = "http://192.168.4.1";
constexpr size_t HEAD_MAX = 1536;      // the request line and the headers, with the blank line
constexpr uint32_t REQUEST_MS = 2000;  // a whole request, from its connection to the reply's last byte

enum class Method : uint8_t { Get, Post, Other };
enum class Path : uint8_t { Page, Script, Pet, Action, Setup, Unknown };
enum class Origin : uint8_t { None, Ours, Other };
constexpr long LENGTH_NONE = -1;  // no Content-Length
constexpr long LENGTH_BAD = -2;   // not digits, more than 9 of them, sent twice, or a Transfer-Encoding

struct RequestHead {
  Method method;
  Path path;      // the query string is dropped
  bool hostOk;    // one Host, 192.168.4.1 (or with :80), so DNS rebinding can't read the pet
  Origin origin;  // a POST from another page's script carries its Origin
  bool json;      // Content-Type: application/json, parameters allowed
  bool tama;      // X-Tama: 1. Another page can't send it without asking first, and the Stick never agrees
  long length;    // Content-Length, LENGTH_NONE or LENGTH_BAD
};
// `head` is the request line and the headers, each ending in CRLF, without the blank line. Empty
// when the request line isn't "<method> /<path> HTTP/1.x".
std::optional<RequestHead> parseHead(const char* head, size_t size);

// A reply. Json: `json` is the body. Page and Script: the page's files.
enum class Body : uint8_t { Json, Page, Script };
struct Reply {
  int status;
  Body body;
  const char* allow;  // the Allow header of a 405, else nullptr
  char json[PET_JSON_MAX];
  char note[40];      // for serial, after the status: the action, or what is wrong
};
// The refusal the head alone decides, or nothing when every check passes. A POST that passes has
// a Content-Length that fits its route. Nothing carries a CORS header, so a browser never lets
// another page's script past its preflight.
std::optional<Reply> checkHead(const RequestHead& h);
// A request that passed checkHead(), with its whole body: `size` is h.length, or 0 for a GET.
struct Stick {
  ActionQueue& queue;
  SetupPrompt& prompt;
  const PetState& pet;
  uint32_t nowMs;
};
Reply answer(const RequestHead& h, const char* body, size_t size, Stick& stick);
// A refusal before any head: 400 for a request line that isn't HTTP, 431 for a head over HEAD_MAX.
Reply refusal(int status, const char* error);
const char* reasonPhrase(int status);
// The status line and headers of `r` for a body of `bodySize` bytes. Returns the length written,
// or 0 if it didn't fit in `cap`.
constexpr size_t REPLY_HEAD_MAX = 192;
size_t replyHead(const Reply& r, size_t bodySize, char* out, size_t cap);
