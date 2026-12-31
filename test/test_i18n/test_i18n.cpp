// Native unit tests for the Chinese text (include/strings.def, src/font_zh.cpp): pio test -e native
// Every character the table draws is in both fonts, so no row draws a box. The lookup is M5GFX's
// U8g2font::getGlyph() (lgfx_fonts.cpp), since the fonts are read on the Stick through it.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>
#include "font_zh.h"
#include "i18n.h"

void setUp() {}
void tearDown() {}

static const uint8_t* getGlyph(const uint8_t* data, uint16_t encoding) {
  const uint8_t* font = data + 23;
  if (encoding <= 255) {
    if (encoding >= 'a') font += data[19] << 8 | data[20];
    else if (encoding >= 'A') font += data[17] << 8 | data[18];
    for (; font[1]; font += font[1]) {
      if (font[0] == encoding) return font + 2;
    }
    return nullptr;
  }
  font += data[21] << 8 | data[22];
  const uint8_t* lut = font;
  uint16_t e;
  do {
    font += lut[0] << 8 | lut[1];
    e = lut[2] << 8 | lut[3];
    lut += 4;
  } while (e < encoding);
  for (; (e = font[0] << 8 | font[1]) != 0; font += font[2]) {
    if (e == encoding) return font + 3;
  }
  return nullptr;
}

// The next code point of UTF-8 `s`, as M5GFX decodes it (the table is all 1- to 3-byte characters)
static uint16_t nextCodePoint(const char*& s) {
  const uint8_t c = *s++;
  if (c < 0x80) return c;
  if (c < 0xE0) return (c & 0x1F) << 6 | (*s++ & 0x3F);
  uint16_t cp = (c & 0x0F) << 12;
  cp |= (*s++ & 0x3F) << 6;
  return cp | (*s++ & 0x3F);
}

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
  TEST_ASSERT_EQUAL_STRING("繁體中文", tr(Str::LangName, Lang::ZhHant));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_table_character_is_in_both_fonts);
  RUN_TEST(test_printable_ascii_is_in_both_fonts);
  RUN_TEST(test_a_character_outside_the_table_is_not_found);
  RUN_TEST(test_each_language_has_its_column);
  return UNITY_END();
}
