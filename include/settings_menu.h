#pragma once
#include <stdint.h>
#include <optional>
#include "input.h"

// Settings is a short menu of entries, and some entries open a page of their own
// (ARCHITECTURE.md section 3, "Settings"). This table is the whole shape: what each page lists,
// in order, and what A does on each entry. Plain C++ with no M5 include, so pio test -e native
// tests it (test_settings_menu). src/screens/settings_screen.cpp draws it and acts on it.

enum class Page : uint8_t { Menu, Network, Clock, Pet, Controls, About };
constexpr const char* PAGE_NAMES[] = {"menu", "network", "clock", "pet", "controls", "about"};  // [state] page=
constexpr const char* PAGE_TITLES[] = {"SETTINGS", "NETWORK", "SET CLOCK", "PET", "CONTROLS", "ABOUT"};  // title bar

enum class Item : uint8_t { Bright, Volume, Network, Clock, Pet, Controls, About, Net, NewPass, NewEgg };

enum class Kind : uint8_t {
  Value,    // A steps the value in place
  Open,     // A opens the page `opens`
  Confirm,  // A asks a question that starts on No (confirmStep() below)
};

struct Entry {
  Page on;            // the page that lists it
  Item item;
  Kind kind;
  Page opens;         // for Open, the page A opens
  const char* label;  // drawn at text size 2
  const char* name;   // [state] sel=
};

// In the order each page lists them
constexpr Entry ENTRIES[] = {
    {Page::Menu, Item::Bright, Kind::Value, Page::Menu, "Bright", "bright"},
    {Page::Menu, Item::Volume, Kind::Value, Page::Menu, "Volume", "volume"},
    {Page::Menu, Item::Network, Kind::Open, Page::Network, "Network", "network"},
    {Page::Menu, Item::Clock, Kind::Open, Page::Clock, "Clock", "clock"},
    {Page::Menu, Item::Pet, Kind::Open, Page::Pet, "Pet", "pet"},
    {Page::Menu, Item::Controls, Kind::Open, Page::Controls, "Controls", "controls"},
    {Page::Menu, Item::About, Kind::Open, Page::About, "About", "about"},
    {Page::Network, Item::Net, Kind::Value, Page::Network, "Net", "wifi"},
    {Page::Network, Item::NewPass, Kind::Confirm, Page::Network, "New pass", "newpass"},
    {Page::Pet, Item::NewEgg, Kind::Confirm, Page::Pet, "New egg", "newegg"},
};
constexpr uint8_t NUM_ENTRIES = sizeof(ENTRIES) / sizeof(ENTRIES[0]);

// A row at text size 2 is 12 px a character, from x = 6 to 6 px from the right edge of the 135 px
// screen: 10 characters for the label and the value together. test_settings_menu checks each
// entry against its longest value.
constexpr uint8_t ROW_CHARS = 10;

// The Controls page: a card per place on the Stick, B for the next. The title is at text size 2
// (ROW_CHARS). Each row is the buttons, then what they do, indented under them, at text size 1,
// 6 px a character: `keys` from x = 6 has room for 20, `does` from x = 12 for 19.
// test_settings_menu checks all three.
struct Control {
  const char* keys;
  const char* does;
};
struct ControlCard {
  const char* title;
  Control rows[4];
};
constexpr uint8_t KEYS_CHARS = 20, DOES_CHARS = 19;
constexpr ControlCard CONTROL_CARDS[] = {
    {"On the pet",
     {{"A", "Hop / play a voice"}, {"B", "Show the care bar"}, {"Hold A", "Open Settings"}, {"PWR", "Squeak"}}},
    {"Care bar",
     {{"B", "Next icon"}, {"A", "Do it"}, {"PWR", "Hide the bar"}, {"On Stats: A or PWR", "Back to the pet"}}},
    {"Settings",
     {{"B", "Next entry"}, {"A", "Change or open it"}, {"Hold A or PWR", "Back"},
      {"A question", "B to Yes, then A"}}},
    {"Any time",
     {{"Any button", "Lights the screen"}, {"A", "Wakes it from sleep"}, {"Hold PWR 6 s", "Turns it off"},
      {"Save Wi-Fi setup?", "A: yes   B: no"}}},
};
constexpr uint8_t NUM_CONTROL_CARDS = sizeof(CONTROL_CARDS) / sizeof(CONTROL_CARDS[0]);

// Where the cursor is: on `page`, the entry `at` in that page's list. A page with no entries
// (Clock, About) draws its own content, and `at` is 0.
struct MenuCursor {
  Page page;
  uint8_t at;
};
constexpr bool operator==(MenuCursor a, MenuCursor b) { return a.page == b.page && a.at == b.at; }

constexpr uint8_t entryCount(Page p) {
  uint8_t n = 0;
  for (const Entry& e : ENTRIES) n += e.on == p;
  return n;
}

// The entry under the cursor, or nullptr on a page with no entries
constexpr const Entry* selectedEntry(MenuCursor c) {
  uint8_t n = 0;
  for (const Entry& e : ENTRIES) {
    if (e.on != c.page) continue;
    if (n++ == c.at) return &e;
  }
  return nullptr;
}

constexpr MenuCursor menuStart() { return {Page::Menu, 0}; }

// B: the next entry on the page, back to the first after the last
constexpr MenuCursor menuNext(MenuCursor c) {
  const uint8_t n = entryCount(c.page);
  return {c.page, n ? static_cast<uint8_t>((c.at + 1) % n) : uint8_t(0)};
}

// A on an Open entry: its page, on the first entry
constexpr MenuCursor menuOpen(Page p) { return {p, 0}; }

// Hold A or PWR: from a page, back to the menu on the entry that opened it. From the menu,
// nothing: Settings closes.
constexpr std::optional<MenuCursor> menuBack(MenuCursor c) {
  if (c.page == Page::Menu) return std::nullopt;
  uint8_t at = 0;
  for (const Entry& e : ENTRIES) {
    if (e.on != Page::Menu) continue;
    if (e.kind == Kind::Open && e.opens == c.page) return MenuCursor{Page::Menu, at};
    ++at;
  }
  return menuStart();
}

// [state] sel=: the entry's name, or "none" on a page with no entries
constexpr const char* menuSelName(MenuCursor c) {
  const Entry* e = selectedEntry(c);
  return e ? e->name : "none";
}

// A yes/no question for a step that can't be undone. It starts on No. B moves between No and
// Yes, A picks the one shown, and hold A or PWR answer No, so the hold that leaves Settings never
// says yes, and neither does a single stray press.
enum class Answer : uint8_t { Waiting, No, Yes };

struct Confirm {
  bool onYes;  // the cursor is on Yes
};

constexpr Confirm confirmStart() { return {false}; }

constexpr Answer confirmStep(Confirm& c, const InputEvents& in) {
  if (in.aHold || in.pwrClick) return Answer::No;
  if (in.aClick) return c.onYes ? Answer::Yes : Answer::No;
  if (in.bPress) c.onYes = !c.onYes;
  return Answer::Waiting;
}
