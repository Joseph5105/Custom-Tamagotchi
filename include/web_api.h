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
struct Posted {
  int status;
  std::optional<Action> action;  // the action queued (202) or refused for a full queue (503)
};
Posted postAction(ActionQueue& queue, const char* body, size_t size);

// GET /api/pet: the pet fields of the [state] line under the same names, and "can", the keys of
// the actions petApply() takes now. Returns the length written, or 0 if it didn't fit in `cap`.
constexpr size_t PET_JSON_MAX = 320;  // fits every pet, with room to spare
size_t petJson(const PetState& s, char* out, size_t cap);

// The MQTT link (ARCHITECTURE.md section 14). Each Stick picks an id of DEVICE_ID_LEN characters
// once, and its three topics are named after it.
constexpr size_t DEVICE_ID_LEN = 8;
constexpr size_t TOPIC_MAX = sizeof("tama/") - 1 + DEVICE_ID_LEN + sizeof("/action");  // with its NUL
struct Topics {
  char state[TOPIC_MAX];   // tama/<id>/state: stateJson(), retained
  char action[TOPIC_MAX];  // tama/<id>/action: the page's actions, QoS 1
  char online[TOPIC_MAX];  // tama/<id>/online: "1", or "0" from the Stick or its Last Will, retained
};
Topics topicsFor(const char* id);

// What the Stick publishes on tama/<id>/state: petJson() with "at", the Stick's clock, added at the
// end. Returns the length written, or 0 if it didn't fit in `cap`.
constexpr size_t STATE_JSON_MAX = PET_JSON_MAX + 16;
size_t stateJson(const PetState& s, uint32_t at, char* out, size_t cap);

// A message from the broker. Only tama/<id>/action carries actions, and its payload goes through
// postAction(), the parser POST /api/action uses. Another topic gets 404 and queues nothing.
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
constexpr size_t SETUP_BODY_MAX = 256;  // a longer body is refused unread
// `size` is the body's whole length. `body` holds its first min(size, SETUP_BODY_MAX) bytes.
// 200: `setup` holds the fields, decoded. 400: `field` and `error` say what is wrong. 413: too long.
struct SetupPosted {
  int status;
  const char* field;  // the field at fault, or "" when it is the whole body
  const char* error;  // "missing", "twice", "unknown", "bad encoding", "empty", "too short",
                      // "too long" or "not a time zone"
  HomeSetup setup;
};
SetupPosted postSetup(const char* body, size_t size);
