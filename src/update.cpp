#include "update.h"
#include <stdio.h>
#include <string.h>

namespace {

// Reads manifest.json left to right. Every read checks the end first.
struct Cursor {
  const char* p;
  const char* end;

  void skipSpace() {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p;
  }
  bool take(char c) {
    skipSpace();
    if (p == end || *p != c) return false;
    ++p;
    return true;
  }
  bool atQuote() {
    skipSpace();
    return p < end && *p == '"';
  }

  // A string of printable ASCII with no escapes.
  bool string(const char*& s, size_t& n) {
    if (!take('"')) return false;
    s = p;
    while (p < end && *p != '"') {
      if (*p < 0x20 || *p > 0x7E || *p == '\\') return false;
      ++p;
    }
    if (p == end) return false;
    n = static_cast<size_t>(p - s);
    ++p;
    return true;
  }

  // An unsigned decimal with no sign, fraction, exponent, or leading zero, at most max.
  bool number(uint32_t& v, uint32_t max) {
    skipSpace();
    if (p == end || *p < '0' || *p > '9') return false;
    if (*p == '0' && p + 1 < end && p[1] >= '0' && p[1] <= '9') return false;
    uint64_t n = 0;
    while (p < end && *p >= '0' && *p <= '9') {
      n = n * 10 + static_cast<uint64_t>(*p - '0');
      if (n > max) return false;
      ++p;
    }
    v = static_cast<uint32_t>(n);
    return true;
  }
};

bool equals(const char* s, size_t n, const char* word) {
  return n == strlen(word) && memcmp(s, word, n) == 0;
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;  // upper case too: one spelling per hash
}

bool parseSha256(const char* s, size_t n, uint8_t out[32]) {
  if (n != 64) return false;
  for (size_t i = 0; i < 32; ++i) {
    const int hi = hexDigit(s[2 * i]), lo = hexDigit(s[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = static_cast<uint8_t>(hi << 4 | lo);
  }
  return true;
}

int base64Digit(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// Standard base64 with padding. Rejects a bit set past the last byte, so each DER has one spelling.
bool parseBase64(const char* s, size_t n, uint8_t* out, size_t cap, size_t& outLen) {
  if (n == 0 || n % 4 != 0) return false;
  size_t pad = 0;
  while (pad < 2 && s[n - 1 - pad] == '=') ++pad;
  const size_t len = n / 4 * 3 - pad;
  if (len > cap) return false;
  uint32_t acc = 0;
  size_t bits = 0, o = 0;
  for (size_t i = 0; i < n - pad; ++i) {
    const int d = base64Digit(s[i]);
    if (d < 0) return false;
    acc = (acc << 6 | static_cast<uint32_t>(d)) & 0xFFFFFF;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out[o++] = static_cast<uint8_t>(acc >> bits);
    }
  }
  if ((acc & ((1u << bits) - 1)) != 0) return false;
  outLen = o;
  return o == len;
}

// One DER INTEGER of an ECDSA signature: positive, minimal, nonzero, at most 32 bytes.
// Writes it right-aligned into out[32].
bool derInteger(const uint8_t*& p, const uint8_t* end, uint8_t out[32]) {
  if (end - p < 2 || p[0] != 0x02) return false;
  size_t n = p[1];
  p += 2;
  if (n == 0 || n > static_cast<size_t>(end - p)) return false;
  if (p[0] & 0x80) return false;                        // negative
  if (p[0] == 0 && (n == 1 || !(p[1] & 0x80))) return false;  // zero or not minimal
  if (p[0] == 0) {
    ++p;
    --n;
  }
  if (n > 32) return false;
  memset(out, 0, 32);
  memcpy(out + 32 - n, p, n);
  p += n;
  return true;
}

// ECDSA-Sig-Value ::= SEQUENCE { r INTEGER, s INTEGER }, with nothing after it.
bool parseDerSignature(const uint8_t* der, size_t n, uint8_t out[64]) {
  if (n < 2 || der[0] != 0x30 || der[1] >= 0x80 || der[1] != n - 2) return false;
  const uint8_t* p = der + 2;
  const uint8_t* end = der + n;
  return derInteger(p, end, out) && derInteger(p, end, out + 32) && p == end;
}

enum Field : uint8_t { VERSION = 1, SIZE = 2, NAME = 4, SHA256 = 8, SIG = 16, ALL = 31 };

}  // namespace

const char* updateCheckName(UpdateCheck c) {
  switch (c) {
    case UpdateCheck::Ok:           return "ok";
    case UpdateCheck::Malformed:    return "malformed";
    case UpdateCheck::BadSignature: return "bad signature";
    case UpdateCheck::NotNewer:     return "not newer";
    case UpdateCheck::SizeMismatch: return "size mismatch";
    case UpdateCheck::HashMismatch: return "sha256 mismatch";
  }
  return "?";
}

UpdateCheck updateParseManifest(const char* text, size_t len, Manifest& out) {
  if (text == nullptr || len > UPDATE_MANIFEST_MAX) return UpdateCheck::Malformed;
  Cursor c{text, text + len};
  Manifest m{};
  const char* name = nullptr;
  size_t nameLen = 0;
  uint8_t seen = 0;

  if (!c.take('{')) return UpdateCheck::Malformed;
  do {
    const char* key;
    size_t keyLen;
    if (!c.string(key, keyLen) || !c.take(':')) return UpdateCheck::Malformed;
    const char* s;
    size_t n;
    uint8_t field = 0;
    bool ok;
    if (equals(key, keyLen, "version")) {
      field = VERSION;
      ok = c.number(m.version, UPDATE_VERSION_MAX) && m.version > 0;
    } else if (equals(key, keyLen, "size")) {
      field = SIZE;
      ok = c.number(m.size, UPDATE_IMAGE_MAX) && m.size > 0;
    } else if (equals(key, keyLen, "name")) {
      field = NAME;
      ok = c.string(name, nameLen);
    } else if (equals(key, keyLen, "sha256")) {
      field = SHA256;
      ok = c.string(s, n) && parseSha256(s, n, m.sha256);
    } else if (equals(key, keyLen, "sig")) {
      field = SIG;
      uint8_t der[72];
      size_t derLen;
      ok = c.string(s, n) && parseBase64(s, n, der, sizeof der, derLen) && parseDerSignature(der, derLen, m.sig);
    } else {
      uint32_t ignored;
      ok = c.atQuote() ? c.string(s, n) : c.number(ignored, UINT32_MAX);
    }
    if (!ok || (seen & field)) return UpdateCheck::Malformed;
    seen |= field;
  } while (c.take(','));
  if (!c.take('}')) return UpdateCheck::Malformed;
  c.skipSpace();
  if (c.p != c.end || seen != ALL) return UpdateCheck::Malformed;

  char expected[12];
  const int e = snprintf(expected, sizeof expected, "%u.%u.%u", static_cast<unsigned>(m.version / 10000),
                         static_cast<unsigned>(m.version / 100 % 100), static_cast<unsigned>(m.version % 100));
  if (static_cast<size_t>(e) != nameLen || memcmp(expected, name, nameLen) != 0) return UpdateCheck::Malformed;

  out = m;
  return UpdateCheck::Ok;
}

size_t updateSignedLine(const Manifest& m, char* buf, size_t cap) {
  static const char HEX[] = "0123456789abcdef";
  const int head = snprintf(buf, cap, "tama-fw %u %u ", static_cast<unsigned>(m.version),
                            static_cast<unsigned>(m.size));
  if (head < 0 || static_cast<size_t>(head) + 64 + 2 > cap) {
    if (cap > 0) buf[0] = '\0';
    return 0;
  }
  char* p = buf + head;
  for (uint8_t b : m.sha256) {
    *p++ = HEX[b >> 4];
    *p++ = HEX[b & 15];
  }
  *p++ = '\n';
  *p = '\0';
  return static_cast<size_t>(p - buf);
}

UpdateCheck updateVerifyManifest(const char* text, size_t len, const uint8_t publicKey[65],
                                 uint32_t running, uint32_t floor, Manifest& out) {
  Manifest m;
  const UpdateCheck parsed = updateParseManifest(text, len, m);
  if (parsed != UpdateCheck::Ok) return parsed;
  char line[UPDATE_LINE_MAX];
  const size_t n = updateSignedLine(m, line, sizeof line);
  if (n == 0 || !updateEcdsaVerify(publicKey, reinterpret_cast<const uint8_t*>(line), n, m.sig)) {
    return UpdateCheck::BadSignature;
  }
  if (m.version <= running || m.version <= floor) return UpdateCheck::NotNewer;
  out = m;
  return UpdateCheck::Ok;
}

UpdateCheck updateCheckImage(const Manifest& m, uint32_t size, const uint8_t sha256[32]) {
  if (size != m.size) return UpdateCheck::SizeMismatch;
  uint8_t diff = 0;
  for (size_t i = 0; i < 32; ++i) diff |= static_cast<uint8_t>(m.sha256[i] ^ sha256[i]);
  return diff == 0 ? UpdateCheck::Ok : UpdateCheck::HashMismatch;
}

bool HealthClock::healthy(bool mqttUp, uint32_t nowMs) {
  if (!mqttUp) return false;
  if (!seen) {
    seen = true;
    upAtMs = nowMs;
  }
  return nowMs - upAtMs >= UPDATE_HEALTHY_AFTER_MS;
}

const char* updateInstallRefusal(uint32_t want, uint32_t available, uint32_t failed, uint32_t sinceInstallMs,
                                 bool pending, bool retry) {
  if (pending) return "not marked valid yet";
  if (sinceInstallMs < UPDATE_INSTALL_EVERY_MS) return "one install a minute";
  if (want == failed && !retry) return "already failed";
  if (want != available) return "not the version checked";
  return nullptr;
}

bool updateInstallHolds(bool arriving, uint32_t sinceCommandMs) {
  return arriving && sinceCommandMs < UPDATE_INSTALL_HOLD_MS;
}
