#include "i18n.h"

static constexpr const char* TEXT[][2] = {
#define S(id, en, zh) {en, zh},
#include "strings.def"
#undef S
};

const char* tr(Str s, Lang lang) { return TEXT[static_cast<uint16_t>(s)][static_cast<uint8_t>(lang)]; }
