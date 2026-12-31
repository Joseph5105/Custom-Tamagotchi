// Reading the Chinese fonts (src/font_zh.cpp) as the Stick does: M5GFX's U8g2font::getGlyph() and
// updateFontMetric() (lgfx_fonts.cpp), and its UTF-8 decoding. test_i18n and test_settings_menu.
#pragma once
#include <stdint.h>

// The glyph's bits after its encoding and size, or nullptr when the font lacks it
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

// The glyph's x advance: the fifth of its bit fields, read from the lowest bit up
static int advance(const uint8_t* data, const uint8_t* glyph) {
  uint64_t bits = 0;
  for (int i = 0; i < 8; i++) bits |= uint64_t(glyph[i]) << (8 * i);
  const int skip = data[4] + data[5] + data[6] + data[7];
  const int n = data[8];
  return int(bits >> skip & ((1u << n) - 1)) - (1 << (n - 1));
}

// How wide `s` draws in the font: M5GFX adds up the advances (a missing glyph's box counts as 0 here,
// and test_i18n fails on it first)
static int textWidth(const uint8_t* data, const char* s) {
  int w = 0;
  while (*s) {
    const uint8_t* g = getGlyph(data, nextCodePoint(s));
    if (g) w += advance(data, g);
  }
  return w;
}
