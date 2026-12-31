#pragma once
#include <stdint.h>

// The languages the Stick draws its text in, and every string it draws (include/strings.def).
enum class Lang : uint8_t { En, ZhHant };

enum class Str : uint16_t {
#define S(id, en, zh) id,
#include "strings.def"
#undef S
};
constexpr uint16_t NUM_STR = 0
#define S(id, en, zh) + 1
#include "strings.def"
#undef S
    ;

// The string in that language. A string drawn in ZhHant needs a font from font_zh.h.
const char* tr(Str s, Lang lang);

#ifdef TAMA_TEST_HOOK
void i18nDemoShow();  // the hook's c: draw and show the sample Chinese screen (src/i18n_demo.cpp)
#endif
