// Native unit tests for the Settings menu and its yes/no question: pio test -e native
#include <unity.h>
#include <string.h>
#include <algorithm>
#include "settings.h"
#include "settings_menu.h"

void setUp() {}
void tearDown() {}

static const char* pageName(MenuCursor c) { return PAGE_NAMES[static_cast<uint8_t>(c.page)]; }

// A on the entry under the cursor, which must open a page
static MenuCursor open(MenuCursor c) {
  const Entry* e = selectedEntry(c);
  TEST_ASSERT_NOT_NULL(e);
  TEST_ASSERT_TRUE(e->kind == Kind::Open);
  return menuOpen(e->opens);
}

// B until the cursor is on `name`, at most once around the page
static MenuCursor moveTo(MenuCursor c, const char* name) {
  for (uint8_t i = 0; i <= entryCount(c.page); i++, c = menuNext(c))
    if (strcmp(menuSelName(c), name) == 0) return c;
  TEST_FAIL_MESSAGE(name);
  return c;
}

static void assertWalk(MenuCursor c, const char* const* names, int n) {
  for (int i = 0; i < n; i++, c = menuNext(c)) TEST_ASSERT_EQUAL_STRING(names[i], menuSelName(c));
  TEST_ASSERT_EQUAL_STRING(names[0], menuSelName(c));  // and back to the first
}

static void test_settings_opens_on_the_menu_at_bright() {
  TEST_ASSERT_EQUAL_STRING("menu", pageName(menuStart()));
  TEST_ASSERT_EQUAL_STRING("bright", menuSelName(menuStart()));
}

static void test_b_walks_the_menu_in_order_and_wraps() {
  const char* names[] = {"bright", "volume", "network", "clock", "pet", "controls", "about"};
  assertWalk(menuStart(), names, 7);
}

static void test_the_menu_shows_no_live_info_only_two_values_and_sections() {
  for (uint8_t at = 0; at < entryCount(Page::Menu); at++) {
    const Entry& e = *selectedEntry({Page::Menu, at});
    if (e.kind == Kind::Value) {
      TEST_ASSERT_TRUE(e.item == Item::Bright || e.item == Item::Volume);
    } else {
      TEST_ASSERT_TRUE(e.kind == Kind::Open);
    }
  }
}

static void test_network_lists_net_and_new_pass() {
  const MenuCursor net = open(moveTo(menuStart(), "network"));
  TEST_ASSERT_EQUAL_STRING("network", pageName(net));
  const char* names[] = {"wifi", "newpass"};
  assertWalk(net, names, 2);
  TEST_ASSERT_TRUE(selectedEntry(menuNext(net))->kind == Kind::Confirm);
}

static void test_pet_lists_new_egg_behind_the_question() {
  const MenuCursor pet = open(moveTo(menuStart(), "pet"));
  TEST_ASSERT_EQUAL_STRING("pet", pageName(pet));
  TEST_ASSERT_EQUAL_STRING("newegg", menuSelName(pet));
  TEST_ASSERT_TRUE(selectedEntry(pet)->kind == Kind::Confirm);
  TEST_ASSERT_TRUE(menuNext(pet) == pet);
}

static void test_back_from_a_page_lands_on_the_entry_that_opened_it() {
  for (uint8_t at = 0; at < entryCount(Page::Menu); at++) {
    const MenuCursor entry = {Page::Menu, at};
    if (selectedEntry(entry)->kind != Kind::Open) continue;
    MenuCursor page = open(entry);
    if (entryCount(page.page) > 1) page = menuNext(page);  // from any entry on the page
    const std::optional<MenuCursor> back = menuBack(page);
    TEST_ASSERT_TRUE(back.has_value());
    TEST_ASSERT_TRUE(*back == entry);
  }
}

static void test_back_from_the_menu_leaves_settings() {
  TEST_ASSERT_FALSE(menuBack(menuStart()).has_value());
  TEST_ASSERT_FALSE(menuBack(moveTo(menuStart(), "about")).has_value());
}

static void test_a_page_with_no_entries_has_nothing_under_the_cursor_and_b_stays() {
  for (Page p : {Page::Clock, Page::Controls, Page::About}) {
    const MenuCursor c = menuOpen(p);
    TEST_ASSERT_NULL(selectedEntry(c));
    TEST_ASSERT_EQUAL_STRING("none", menuSelName(c));
    TEST_ASSERT_TRUE(menuNext(c) == c);
  }
}

// What each value row shows at its widest (settings_screen.cpp's valueText())
static uint8_t widest(const char* const* values, int n) {
  size_t w = 0;
  for (int i = 0; i < n; i++) w = std::max(w, strlen(values[i]));
  return static_cast<uint8_t>(w);
}

static void test_every_label_fits_beside_its_widest_value() {
  for (const Entry& e : ENTRIES) {
    uint8_t value = 0;
    switch (e.item) {
      case Item::Bright: value = strlen("100%"); break;
      case Item::Volume: value = widest(VOLUME_NAMES, NUM_VOLUME); break;
      case Item::Net:    value = widest(WIFI_MODE_LABELS, NUM_WIFI_MODES); break;
      default:           value = e.kind == Kind::Open ? 1 : 0; break;
    }
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(ROW_CHARS, strlen(e.label) + value, e.label);
  }
}

static void test_every_control_card_fits_the_screen() {
  for (const ControlCard& card : CONTROL_CARDS) {
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(ROW_CHARS, strlen(card.title), card.title);  // at text size 2
    for (const Control& c : card.rows) {
      TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(KEYS_CHARS, strlen(c.keys), c.keys);
      TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(DOES_CHARS, strlen(c.does), c.does);
    }
  }
}

static InputEvents press(char c) {
  InputEvents in = {};
  in.aClick = c == 'a';
  in.aHold = c == 'A';
  in.bPress = c == 'b';
  in.pwrClick = c == 'p';
  return in;
}

// The answer after the presses in `keys`, as the test hook sends them
static Answer answer(const char* keys) {
  Confirm c = confirmStart();
  Answer a = Answer::Waiting;
  for (const char* k = keys; *k && a == Answer::Waiting; k++) a = confirmStep(c, press(*k));
  return a;
}

static void test_the_question_starts_on_no() {
  TEST_ASSERT_FALSE(confirmStart().onYes);
  TEST_ASSERT_TRUE(answer("a") == Answer::No);
}

static void test_b_then_a_says_yes() { TEST_ASSERT_TRUE(answer("ba") == Answer::Yes); }

static void test_b_twice_then_a_says_no() { TEST_ASSERT_TRUE(answer("bba") == Answer::No); }

static void test_the_hold_that_leaves_settings_never_says_yes() {
  TEST_ASSERT_TRUE(answer("A") == Answer::No);
  TEST_ASSERT_TRUE(answer("bA") == Answer::No);
  TEST_ASSERT_TRUE(answer("AA") == Answer::No);
}

static void test_pwr_says_no_even_on_yes() { TEST_ASSERT_TRUE(answer("bp") == Answer::No); }

static void test_b_alone_answers_nothing() { TEST_ASSERT_TRUE(answer("bbb") == Answer::Waiting); }

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_settings_opens_on_the_menu_at_bright);
  RUN_TEST(test_b_walks_the_menu_in_order_and_wraps);
  RUN_TEST(test_the_menu_shows_no_live_info_only_two_values_and_sections);
  RUN_TEST(test_network_lists_net_and_new_pass);
  RUN_TEST(test_pet_lists_new_egg_behind_the_question);
  RUN_TEST(test_back_from_a_page_lands_on_the_entry_that_opened_it);
  RUN_TEST(test_back_from_the_menu_leaves_settings);
  RUN_TEST(test_a_page_with_no_entries_has_nothing_under_the_cursor_and_b_stays);
  RUN_TEST(test_every_label_fits_beside_its_widest_value);
  RUN_TEST(test_every_control_card_fits_the_screen);
  RUN_TEST(test_the_question_starts_on_no);
  RUN_TEST(test_b_then_a_says_yes);
  RUN_TEST(test_b_twice_then_a_says_no);
  RUN_TEST(test_the_hold_that_leaves_settings_never_says_yes);
  RUN_TEST(test_pwr_says_no_even_on_yes);
  RUN_TEST(test_b_alone_answers_nothing);
  return UNITY_END();
}
