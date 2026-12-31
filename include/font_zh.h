#pragma once
#include <stdint.h>

// efont's Traditional Chinese bitmaps at 12 and 16 px in u8g2 format, cut down to printable ASCII and
// the characters in include/strings.def. tools/font_subset.py makes them (src/font_zh.cpp), and draws
// with them through M5GFX's lgfx::U8g2font. A character they lack draws as an empty box.
extern const uint8_t FONT_ZH_12_DATA[];
extern const uint8_t FONT_ZH_16_DATA[];
