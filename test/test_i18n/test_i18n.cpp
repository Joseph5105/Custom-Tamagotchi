// Native unit tests for the Chinese text (include/strings.def, src/font_zh.cpp): pio test -e native
// Every character the table draws is in both fonts, so no row draws a box. The lookup is M5GFX's
// U8g2font::getGlyph() (lgfx_fonts.cpp), since the fonts are read on the Stick through it.
#include <stdint.h>
#include <stdio.h>
#include <initializer_list>
#include <unity.h>
#include "font_zh.h"
#include "i18n.h"
#include "settings.h"
#include "u8g2_font.h"

void setUp() {}
void tearDown() {}

static const uint8_t* const FONTS[] = {FONT_ZH_12_DATA, FONT_ZH_16_DATA};
static constexpr Lang LANGS[] = {Lang::En, Lang::ZhHant};

static void test_every_table_character_is_in_both_fonts() {
  for (const uint8_t* font : FONTS) {
    for (uint16_t i = 0; i < NUM_STR; i++) {
      for (Lang lang : LANGS) {
        const char* s = tr(static_cast<Str>(i), lang);
        while (*s) {
          const uint16_t cp = nextCodePoint(s);
          char msg[48];
          snprintf(msg, sizeof(msg), "row %u, U+%04X", i, cp);
          TEST_ASSERT_NOT_NULL_MESSAGE(getGlyph(font, cp), msg);
        }
      }
    }
  }
}

static void test_printable_ascii_is_in_both_fonts() {
  for (const uint8_t* font : FONTS) {
    for (uint16_t c = 0x20; c < 0x7F; c++) TEST_ASSERT_NOT_NULL(getGlyph(font, c));
  }
}

// A character outside the table isn't found, so M5GFX draws its empty box (drawCharDummy) instead.
static void test_a_character_outside_the_table_is_not_found() {
  for (const uint8_t* font : FONTS) {
    TEST_ASSERT_NULL(getGlyph(font, 0x9F98));  // 龘
    TEST_ASSERT_NULL(getGlyph(font, 0xFFFF));
    TEST_ASSERT_NULL(getGlyph(font, 0x00E9));  // é
  }
}

static void test_each_language_has_its_column() {
  TEST_ASSERT_EQUAL_STRING("Feed", tr(Str::BarFeed, Lang::En));
  TEST_ASSERT_EQUAL_STRING("餵食", tr(Str::BarFeed, Lang::ZhHant));
  TEST_ASSERT_EQUAL_STRING("English", tr(Str::LangName, Lang::En));
  TEST_ASSERT_EQUAL_STRING("繁體中文", tr(Str::LangName, Lang::ZhHant));
}

static void test_every_string_has_both_columns() {
  for (uint16_t i = 0; i < NUM_STR; i++) {
    for (Lang lang : LANGS) {
      char msg[32];
      snprintf(msg, sizeof(msg), "row %u, lang %s", i, LANG_NAMES[static_cast<uint8_t>(lang)]);
      TEST_ASSERT_NOT_NULL_MESSAGE(tr(static_cast<Str>(i), lang), msg);
      TEST_ASSERT_TRUE_MESSAGE(tr(static_cast<Str>(i), lang)[0] != '\0', msg);
    }
  }
}

// Every string draws at least Small, from x = 6 to 6 px from the right edge (or centred, with more)
static void test_every_chinese_string_fits_a_small_line() {
  for (uint16_t i = 0; i < NUM_STR; i++) {
    const char* zh = tr(static_cast<Str>(i), Lang::ZhHant);
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(123, textWidth(FONT_ZH_12_DATA, zh), zh);
  }
}

// The Large strings off the Settings screen (test_settings_menu has its own): the setup question,
// the Updating screen and the Stats title
static void test_the_large_chinese_strings_fit_a_large_line() {
  for (Str s : {Str::AskSave1, Str::AskSave2, Str::AskYes, Str::AskNo, Str::UpdRestarting, Str::UpdChecking,
                Str::UpdUpdating, Str::StatsTitle}) {
    const char* zh = tr(s, Lang::ZhHant);
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(123, textWidth(FONT_ZH_16_DATA, zh), zh);
  }
}

// The NVS key "lang" (storage.cpp's loadSettings())
static void test_a_stick_with_no_language_saved_reads_english() {
  TEST_ASSERT_TRUE(savedLang(std::nullopt) == Lang::En);
  TEST_ASSERT_TRUE(DEFAULT_SETTINGS.lang == Lang::En);
}

static void test_a_saved_language_reads_back() {
  TEST_ASSERT_TRUE(savedLang(static_cast<uint8_t>(Lang::En)) == Lang::En);
  TEST_ASSERT_TRUE(savedLang(static_cast<uint8_t>(Lang::ZhHant)) == Lang::ZhHant);
}

static void test_a_language_no_lang_has_reads_english() {
  TEST_ASSERT_TRUE(savedLang(NUM_LANGS) == Lang::En);
  TEST_ASSERT_TRUE(savedLang(0xFF) == Lang::En);
}

static void test_a_switches_between_the_two_and_back() {
  TEST_ASSERT_TRUE(nextLang(Lang::En) == Lang::ZhHant);
  TEST_ASSERT_TRUE(nextLang(Lang::ZhHant) == Lang::En);
  TEST_ASSERT_EQUAL_STRING("en", LANG_NAMES[static_cast<uint8_t>(Lang::En)]);
  TEST_ASSERT_EQUAL_STRING("zh", LANG_NAMES[static_cast<uint8_t>(Lang::ZhHant)]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_table_character_is_in_both_fonts);
  RUN_TEST(test_printable_ascii_is_in_both_fonts);
  RUN_TEST(test_a_character_outside_the_table_is_not_found);
  RUN_TEST(test_each_language_has_its_column);
  RUN_TEST(test_every_string_has_both_columns);
  RUN_TEST(test_every_chinese_string_fits_a_small_line);
  RUN_TEST(test_the_large_chinese_strings_fit_a_large_line);
  RUN_TEST(test_a_stick_with_no_language_saved_reads_english);
  RUN_TEST(test_a_saved_language_reads_back);
  RUN_TEST(test_a_language_no_lang_has_reads_english);
  RUN_TEST(test_a_switches_between_the_two_and_back);
  return UNITY_END();
}
