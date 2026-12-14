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
