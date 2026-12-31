#pragma once
#include <stdint.h>
#include <optional>
#include "i18n.h"
#include "input.h"

// Settings is a short menu of entries, and some entries open a page of their own
// (ARCHITECTURE.md section 9, "Settings"). This table is the whole shape: what each page lists,
// in order, and what A does on each entry. Plain C++ with no M5 include, so pio test -e native
// tests it (test_settings_menu). src/screens/settings_screen.cpp draws it and acts on it.

enum class Page : uint8_t { Menu, Network, Clock, Pet, Controls, About };
constexpr const char* PAGE_NAMES[] = {"menu", "network", "clock", "pet", "controls", "about"};  // [state] page=
constexpr Str PAGE_TITLES[] = {Str::TitleSettings, Str::TitleNetwork, Str::TitleClock,  // title bar
                               Str::TitlePet, Str::TitleControls, Str::TitleAbout};

enum class Item : uint8_t { Bright, Volume, Network, Clock, Pet, Controls, About, Language, Net, NewPass, NewEgg };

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
  Str label;          // drawn Large (display.h)
  const char* name;   // [state] sel=
};

// In the order each page lists them. Language is last on the menu, a value A switches at once, and
// its row is drawn its own way (settings_screen.cpp's entryRows()): the language's own name, and the
// word for "language" in the other language, so a reader of either finds it in either.
constexpr Entry ENTRIES[] = {
    {Page::Menu, Item::Bright, Kind::Value, Page::Menu, Str::MenuBright, "bright"},
    {Page::Menu, Item::Volume, Kind::Value, Page::Menu, Str::MenuVolume, "volume"},
    {Page::Menu, Item::Network, Kind::Open, Page::Network, Str::MenuNetwork, "network"},
    {Page::Menu, Item::Clock, Kind::Open, Page::Clock, Str::MenuClock, "clock"},
    {Page::Menu, Item::Pet, Kind::Open, Page::Pet, Str::MenuPet, "pet"},
    {Page::Menu, Item::Controls, Kind::Open, Page::Controls, Str::MenuControls, "controls"},
    {Page::Menu, Item::About, Kind::Open, Page::About, Str::MenuAbout, "about"},
    {Page::Menu, Item::Language, Kind::Value, Page::Menu, Str::LangWord, "language"},
    {Page::Network, Item::Net, Kind::Value, Page::Network, Str::MenuNet, "wifi"},
    {Page::Network, Item::NewPass, Kind::Confirm, Page::Network, Str::MenuNewPass, "newpass"},
    {Page::Pet, Item::NewEgg, Kind::Confirm, Page::Pet, Str::MenuNewEgg, "newegg"},
};
constexpr uint8_t NUM_ENTRIES = sizeof(ENTRIES) / sizeof(ENTRIES[0]);

// Text runs from x = 6 to 6 px from the right edge of the 135 px screen: 123 px. A row's label and
// its widest value share it, with a gap. test_settings_menu measures each in both languages.
constexpr uint8_t ROW_PX = 123, ROW_GAP_PX = 3;

// The Controls page: a card per place on the Stick, B for the next. The title is Large. Each row is
// the buttons, then what they do, indented under them, Small: `keys` from x = 6 has ROW_PX,
// `does` from x = 12 has DOES_PX. test_settings_menu checks all three in both languages.
struct Control {
  Str keys;
  Str does;
};
struct ControlCard {
  Str title;
  Control rows[4];
};
constexpr uint8_t DOES_PX = ROW_PX - 6;
constexpr ControlCard CONTROL_CARDS[] = {
    {Str::CardPet,
     {{Str::KeyA, Str::DoHop}, {Str::KeyB, Str::DoShowBar}, {Str::KeyHoldA, Str::DoOpenSettings},
      {Str::KeyPwr, Str::DoSqueak}}},
    {Str::CardBar,
     {{Str::KeyB, Str::DoNextIcon}, {Str::KeyA, Str::DoDoIt}, {Str::KeyPwr, Str::DoHideBar},
      {Str::KeyOnStats, Str::DoBackToPet}}},
    {Str::CardSettings,
     {{Str::KeyB, Str::DoNextEntry}, {Str::KeyA, Str::DoChangeOpen}, {Str::KeyHoldAPwr, Str::DoBack},
      {Str::KeyQuestion, Str::DoYesThenA}}},
    {Str::CardAnyTime,
     {{Str::KeyAnyButton, Str::DoLights}, {Str::KeyA, Str::DoWakes}, {Str::KeyHoldPwr, Str::DoTurnsOff},
      {Str::KeySaveSetup, Str::DoYesNo}}},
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
