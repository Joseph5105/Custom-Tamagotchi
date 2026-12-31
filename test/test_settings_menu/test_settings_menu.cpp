// Native unit tests for the Settings menu and its yes/no question: pio test -e native
#include <stdio.h>
#include <string.h>
#include <unity.h>
#include <algorithm>
#include "font_zh.h"
#include "settings.h"
#include "settings_menu.h"
#include "../test_i18n/u8g2_font.h"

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
  const char* names[] = {"bright", "volume", "network", "clock", "pet", "controls", "about", "language"};
  assertWalk(menuStart(), names, 8);
}

static void test_the_menu_shows_no_live_info_only_three_values_and_sections() {
  for (uint8_t at = 0; at < entryCount(Page::Menu); at++) {
    const Entry& e = *selectedEntry({Page::Menu, at});
    if (e.kind == Kind::Value) {
      TEST_ASSERT_TRUE(e.item == Item::Bright || e.item == Item::Volume || e.item == Item::Language);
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

// Language takes A at once, with no question: it's harmless and must be easy to switch back
static void test_language_is_a_value_on_the_menu() {
  const MenuCursor c = moveTo(menuStart(), "language");
  TEST_ASSERT_TRUE(c.page == Page::Menu);
  TEST_ASSERT_TRUE(selectedEntry(c)->kind == Kind::Value);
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

static constexpr Lang LANGS[] = {Lang::En, Lang::ZhHant};

// How wide a string draws (display.h's useFont()): Font0 is 6 px a character Small and 12 Large, and
// Chinese is efont's 12 and 16 px fonts, read as M5GFX reads them.
static int width(const char* s, Lang lang, bool large) {
  if (lang == Lang::En) return static_cast<int>(strlen(s)) * (large ? 12 : 6);
  return textWidth(large ? FONT_ZH_16_DATA : FONT_ZH_12_DATA, s);
}
static int width(Str s, Lang lang, bool large) { return width(tr(s, lang), lang, large); }

static int widest(const Str* values, int n, Lang lang) {
  int w = 0;
  for (int i = 0; i < n; i++) w = std::max(w, width(values[i], lang, true));
  return w;
}

static void assertFits(int w, int room, Str s, Lang lang) {
  char msg[96];
  snprintf(msg, sizeof(msg), "%s: %d px", tr(s, lang), w);
  TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(room, w, msg);
}

// What each value row shows at its widest (settings_screen.cpp's valueText())
static void test_every_label_fits_beside_its_widest_value_in_both_languages() {
  for (Lang lang : LANGS) {
    for (const Entry& e : ENTRIES) {
      if (e.item == Item::Language) continue;  // its own row, below
      int value = 0;
      switch (e.item) {
        case Item::Bright: value = width("100%", lang, true); break;
        case Item::Volume: value = widest(VOLUME_LABELS, NUM_VOLUME, lang); break;
        case Item::Net:    value = widest(WIFI_MODE_LABELS, NUM_WIFI_MODES, lang); break;
        default:           value = e.kind == Kind::Open ? width(">", lang, true) : 0; break;
      }
      assertFits(width(e.label, lang, true) + ROW_GAP_PX + value, ROW_PX, e.label, lang);
    }
  }
}

// Language's row: the language's own name, Large, and the other language's word for it, Small
static void test_the_language_row_fits_in_both_languages() {
  for (Lang lang : LANGS) {
    const Lang other = nextLang(lang);
    const int w = width(Str::LangName, lang, true) + ROW_GAP_PX + width(Str::LangWord, other, false);
    assertFits(w, ROW_PX, Str::LangName, lang);
  }
}

// The Controls page's title has its card count, "4/4", Small at the right
static void test_every_page_title_fits_the_title_bar() {
  for (Lang lang : LANGS) {
    for (Str title : PAGE_TITLES) {
      const int count = title == Str::TitleControls ? ROW_GAP_PX + width("4/4", lang, false) : 0;
      assertFits(width(title, lang, true) + count, ROW_PX, title, lang);
    }
  }
}

static void test_every_control_card_fits_the_screen_in_both_languages() {
  for (Lang lang : LANGS) {
    for (const ControlCard& card : CONTROL_CARDS) {
      assertFits(width(card.title, lang, true), ROW_PX, card.title, lang);
      for (const Control& c : card.rows) {
        assertFits(width(c.keys, lang, false), ROW_PX, c.keys, lang);
        assertFits(width(c.does, lang, false), DOES_PX, c.does, lang);
      }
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
  RUN_TEST(test_the_menu_shows_no_live_info_only_three_values_and_sections);
  RUN_TEST(test_network_lists_net_and_new_pass);
  RUN_TEST(test_pet_lists_new_egg_behind_the_question);
  RUN_TEST(test_back_from_a_page_lands_on_the_entry_that_opened_it);
  RUN_TEST(test_language_is_a_value_on_the_menu);
  RUN_TEST(test_back_from_the_menu_leaves_settings);
  RUN_TEST(test_a_page_with_no_entries_has_nothing_under_the_cursor_and_b_stays);
  RUN_TEST(test_every_label_fits_beside_its_widest_value_in_both_languages);
  RUN_TEST(test_the_language_row_fits_in_both_languages);
  RUN_TEST(test_every_page_title_fits_the_title_bar);
  RUN_TEST(test_every_control_card_fits_the_screen_in_both_languages);
  RUN_TEST(test_the_question_starts_on_no);
  RUN_TEST(test_b_then_a_says_yes);
  RUN_TEST(test_b_twice_then_a_says_no);
  RUN_TEST(test_the_hold_that_leaves_settings_never_says_yes);
  RUN_TEST(test_pwr_says_no_even_on_yes);
  RUN_TEST(test_b_alone_answers_nothing);
  return UNITY_END();
}
