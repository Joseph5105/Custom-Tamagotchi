#pragma once
#include <stdint.h>

// The languages the Stick draws its text in, and every string it draws (include/strings.def).
// ARCHITECTURE.md section 9, "Language".
enum class Lang : uint8_t { En, ZhHant };
constexpr const char* LANG_NAMES[] = {"en", "zh"};  // [state] lang=
constexpr uint8_t NUM_LANGS = sizeof(LANG_NAMES) / sizeof(LANG_NAMES[0]);
static_assert(NUM_LANGS == static_cast<uint8_t>(Lang::ZhHant) + 1, "one name per Lang");

constexpr Lang nextLang(Lang l) { return static_cast<Lang>((static_cast<uint8_t>(l) + 1) % NUM_LANGS); }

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

// The string in that language. A string drawn in ZhHant needs a font from font_zh.h (display.h's
// useFont()). settings.h's tr(Str) gives it in the language the Settings hold.
const char* tr(Str s, Lang lang);
