// Native unit tests for signed firmware manifests (ARCHITECTURE.md section 16): pio test -e native
// Run under AddressSanitizer, so a read past any buffer fails the run.
#include <openssl/evp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>
#include <string>
#include <vector>
#include "update.h"
#include "update_key.h"
#include "vectors.h"

void setUp() {}
void tearDown() {}

static UpdateCheck verify(const std::string& text, const uint8_t* key = TEST_PUBLIC_KEY, uint32_t running = 10200,
                          uint32_t floor = 10200) {
  Manifest m;
  return updateVerifyManifest(text.data(), text.size(), key, running, floor, m);
}

static UpdateCheck parse(const std::string& text) {
  Manifest m;
  return updateParseManifest(text.data(), text.size(), m);
}

static void assertCheck(UpdateCheck want, UpdateCheck got, const std::string& what) {
  if (want != got) {
    char msg[600];
    snprintf(msg, sizeof msg, "want %s, got %s: %s", updateCheckName(want), updateCheckName(got), what.c_str());
    TEST_FAIL_MESSAGE(msg);
  }
}

// A manifest from parts, so a test can change one field and keep the rest as signed.
static std::string manifest(const std::string& version = "10300", const std::string& name = "\"1.3.0\"",
                            const std::string& size = "26624",
                            const std::string& sha = std::string("\"") + GOOD_SHA256_HEX + "\"",
                            const std::string& sig = std::string("\"") + GOOD_SIG_B64 + "\"",
                            const std::string& extra = "") {
  return "{\"version\": " + version + ", \"name\": " + name + ", \"size\": " + size + ", \"sha256\": " + sha +
         ", \"sig\": " + sig + extra + "}";
}

static std::string base64(const std::vector<uint8_t>& data) {
  static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  for (size_t i = 0; i < data.size(); i += 3) {
    uint32_t v = data[i] << 16;
    if (i + 1 < data.size()) v |= data[i + 1] << 8;
    if (i + 2 < data.size()) v |= data[i + 2];
    out += A[v >> 18 & 63];
    out += A[v >> 12 & 63];
    out += i + 1 < data.size() ? A[v >> 6 & 63] : '=';
    out += i + 2 < data.size() ? A[v & 63] : '=';
  }
  return out;
}

// GOOD's signature as DER bytes, decoded by a separate path from the parser's.
static std::vector<uint8_t> goodDer() {
  std::vector<uint8_t> der(80);
  const int n = EVP_DecodeBlock(der.data(), reinterpret_cast<const unsigned char*>(GOOD_SIG_B64),
                                static_cast<int>(strlen(GOOD_SIG_B64)));
  size_t pad = 0;
  for (const char* p = GOOD_SIG_B64 + strlen(GOOD_SIG_B64); p > GOOD_SIG_B64 && p[-1] == '='; --p) ++pad;
  der.resize(static_cast<size_t>(n) - pad);
  return der;
}

static std::string sigField(const std::vector<uint8_t>& der) { return "\"" + base64(der) + "\""; }

// --- the good path ---------------------------------------------------------------------------

void test_good_manifest_verifies_with_its_fields() {
  Manifest m;
  TEST_ASSERT_EQUAL(UpdateCheck::Ok, updateVerifyManifest(GOOD, strlen(GOOD), TEST_PUBLIC_KEY, 10200, 10200, m));
  TEST_ASSERT_EQUAL_UINT32(10300, m.version);
  TEST_ASSERT_EQUAL_UINT32(IMAGE_SIZE, m.size);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(IMAGE_SHA256, m.sha256, 32);
  TEST_ASSERT_EQUAL(UpdateCheck::Ok, updateCheckImage(m, IMAGE_SIZE, IMAGE_SHA256));
}

void test_signed_line_is_the_section_16_line() {
  Manifest m;
  TEST_ASSERT_EQUAL(UpdateCheck::Ok, updateParseManifest(GOOD, strlen(GOOD), m));
  char line[UPDATE_LINE_MAX];
  const size_t n = updateSignedLine(m, line, sizeof line);
  const std::string want = std::string("tama-fw 10300 26624 ") + GOOD_SHA256_HEX + "\n";
  TEST_ASSERT_EQUAL_size_t(want.size(), n);
  TEST_ASSERT_EQUAL_STRING(want.c_str(), line);
  TEST_ASSERT_EQUAL_size_t(0, updateSignedLine(m, line, want.size()));  // no room for the NUL
}

void test_layout_and_extra_fields_do_not_matter() {
  const std::string sha = std::string("\"") + GOOD_SHA256_HEX + "\"";
  const std::string sig = std::string("\"") + GOOD_SIG_B64 + "\"";
  assertCheck(UpdateCheck::Ok, verify("\n\t{ \"sig\":" + sig + ",\"sha256\" :" + sha +
                                      ", \"size\":26624,\"name\":\"1.3.0\",\"version\":10300 }\r\n"),
              "reordered, other spacing");
  assertCheck(UpdateCheck::Ok, verify(manifest("10300", "\"1.3.0\"", "26624", sha, sig,
                                               ", \"notes\": \"fixes the cat\", \"built\": 1797195600")),
              "unknown string and number fields");
}

void test_top_version_verifies() {
  assertCheck(UpdateCheck::Ok, verify(TOP, TEST_PUBLIC_KEY, 10300, 10300), "99.99.99");
}

// --- signatures ------------------------------------------------------------------------------

void test_wrong_key_is_a_bad_signature() {
  assertCheck(UpdateCheck::BadSignature, verify(OTHER_KEY), "signed by the other key");
  assertCheck(UpdateCheck::BadSignature, verify(GOOD, OTHER_PUBLIC_KEY), "checked against the other key");
  assertCheck(UpdateCheck::Ok, verify(OTHER_KEY, OTHER_PUBLIC_KEY), "the other key's own manifest");
}

void test_signature_from_another_line_is_bad() {
  const char* at = strstr(OLD, "\"sig\": \"") + 8;
  const std::string oldSig = "\"" + std::string(at, strchr(at, '"') - at) + "\"";
  assertCheck(UpdateCheck::BadSignature, verify(manifest("10300", "\"1.3.0\"", "26624",
                                                         std::string("\"") + GOOD_SHA256_HEX + "\"", oldSig)),
              "1.3.0 with 1.1.0's signature");
}

void test_each_field_changed_but_still_well_formed_is_a_bad_signature() {
  std::string sha = GOOD_SHA256_HEX;
  sha[10] = sha[10] == 'a' ? 'b' : 'a';
  assertCheck(UpdateCheck::BadSignature, verify(manifest("10301", "\"1.3.1\"")), "version");
  assertCheck(UpdateCheck::BadSignature, verify(manifest("10300", "\"1.3.0\"", "26625")), "size");
  assertCheck(UpdateCheck::BadSignature,
              verify(manifest("10300", "\"1.3.0\"", "26624", "\"" + sha + "\"")), "sha256");
  std::vector<uint8_t> der = goodDer();
  der[der.size() - 1] ^= 0x01;
  assertCheck(UpdateCheck::BadSignature,
              verify(manifest("10300", "\"1.3.0\"", "26624", std::string("\"") + GOOD_SHA256_HEX + "\"",
                              sigField(der))),
              "s");
}

void test_every_flipped_byte_fails() {
  const std::string good = GOOD;
  for (size_t i = 0; i < good.size(); ++i) {
    for (uint8_t mask : {0x01, 0x20, 0x80}) {
      std::string t = good;
      t[i] = static_cast<char>(t[i] ^ mask);
      Manifest m;
      if (updateVerifyManifest(t.data(), t.size(), TEST_PUBLIC_KEY, 10200, 10200, m) == UpdateCheck::Ok) {
        char msg[80];
        snprintf(msg, sizeof msg, "byte %zu ^ 0x%02x still verifies", i, mask);
        TEST_FAIL_MESSAGE(msg);
      }
    }
  }
}

void test_public_key_off_the_curve_is_a_bad_signature() {
  uint8_t key[65] = {0x04};
  assertCheck(UpdateCheck::BadSignature, verify(GOOD, key), "the point (0, 0)");
  memcpy(key, TEST_PUBLIC_KEY, 65);
  key[64] ^= 0x01;
  assertCheck(UpdateCheck::BadSignature, verify(GOOD, key), "Y changed");
  key[64] ^= 0x01;
  key[0] = 0x02;
  assertCheck(UpdateCheck::BadSignature, verify(GOOD, key), "compressed tag");
}

// --- anti-rollback ---------------------------------------------------------------------------

void test_old_or_equal_versions_are_refused() {
  assertCheck(UpdateCheck::NotNewer, verify(OLD, TEST_PUBLIC_KEY, 10200, 0), "older than running");
  assertCheck(UpdateCheck::NotNewer, verify(GOOD, TEST_PUBLIC_KEY, 10300, 0), "equal to running");
  assertCheck(UpdateCheck::NotNewer, verify(GOOD, TEST_PUBLIC_KEY, 10200, 10300), "equal to the floor");
  assertCheck(UpdateCheck::NotNewer, verify(GOOD, TEST_PUBLIC_KEY, 10200, 10400), "below the floor");
  assertCheck(UpdateCheck::NotNewer, verify(TOP, TEST_PUBLIC_KEY, 999999, 0), "nothing is above 99.99.99");
  assertCheck(UpdateCheck::Ok, verify(GOOD, TEST_PUBLIC_KEY, 10299, 10299), "one above both");
}

void test_version_checks_only_after_the_signature() {
  assertCheck(UpdateCheck::BadSignature, verify(OTHER_KEY, TEST_PUBLIC_KEY, 10300, 0),
              "an old version with a bad signature reports the signature");
}

// --- the downloaded image --------------------------------------------------------------------

void test_image_size_and_hash_must_match() {
  Manifest m;
  TEST_ASSERT_EQUAL(UpdateCheck::Ok, updateParseManifest(GOOD, strlen(GOOD), m));
  uint8_t sha[32];
  memcpy(sha, IMAGE_SHA256, 32);
  TEST_ASSERT_EQUAL(UpdateCheck::SizeMismatch, updateCheckImage(m, IMAGE_SIZE - 1, sha));
  TEST_ASSERT_EQUAL(UpdateCheck::SizeMismatch, updateCheckImage(m, IMAGE_SIZE + 1, sha));
  for (size_t i : {size_t{0}, size_t{17}, size_t{31}}) {
    sha[i] ^= 0x80;
    TEST_ASSERT_EQUAL(UpdateCheck::HashMismatch, updateCheckImage(m, IMAGE_SIZE, sha));
    sha[i] ^= 0x80;
  }
  TEST_ASSERT_EQUAL(UpdateCheck::Ok, updateCheckImage(m, IMAGE_SIZE, sha));
}

// --- malformed, truncated, oversized ---------------------------------------------------------

void test_trailing_bytes() {
  const std::string good = GOOD;
  assertCheck(UpdateCheck::Ok, verify(good + " \n"), "whitespace after");
  for (const char* tail : {"x", "}", ",", "{}", "\x00", "\n{\"version\":1}"}) {
    const std::string t = good + std::string(tail, strlen(tail) ? strlen(tail) : 1);
    assertCheck(UpdateCheck::Malformed, verify(t), "trailing garbage");
  }
}

void test_every_truncation_is_malformed() {
  const std::string good = GOOD;
  for (size_t n = 0; n < good.size(); ++n) {
    // A heap copy of exactly n bytes, so ASan catches a read past the end.
    std::vector<char> cut(good.begin(), good.begin() + static_cast<long>(n));
    Manifest m;
    const UpdateCheck got = updateParseManifest(cut.data(), cut.size(), m);
    if (got != UpdateCheck::Malformed) {
      char msg[80];
      snprintf(msg, sizeof msg, "first %zu bytes: %s", n, updateCheckName(got));
      TEST_FAIL_MESSAGE(msg);
    }
  }
}

void test_oversized_manifests_are_malformed() {
  const std::string good = GOOD;
  const std::string at = good.substr(0, good.size() - 1) + std::string(UPDATE_MANIFEST_MAX - good.size(), ' ') + "}";
  TEST_ASSERT_EQUAL_size_t(UPDATE_MANIFEST_MAX, at.size());
  assertCheck(UpdateCheck::Ok, verify(at), "exactly the limit");
  assertCheck(UpdateCheck::Malformed, verify(at + " "), "one byte over the limit");
  std::vector<char> huge(1 << 20, ' ');
  memcpy(huge.data(), GOOD, strlen(GOOD));
  Manifest m;
  TEST_ASSERT_EQUAL(UpdateCheck::Malformed, updateParseManifest(huge.data(), huge.size(), m));
  TEST_ASSERT_EQUAL(UpdateCheck::Malformed, updateParseManifest(nullptr, 0, m));
  const std::string longName = manifest("10300", "\"" + std::string(200, '1') + "\"");
  assertCheck(UpdateCheck::Malformed, parse(longName), "a 200-byte name");
}

void test_malformed_json_and_fields() {
  const std::string sha = std::string("\"") + GOOD_SHA256_HEX + "\"";
  const std::string sig = std::string("\"") + GOOD_SIG_B64 + "\"";
  std::string upper = GOOD_SHA256_HEX;
  for (char& c : upper) c = static_cast<char>(toupper(c));
  const std::vector<std::pair<std::string, std::string>> cases = {
      {"", "empty"},
      {"{}", "empty object"},
      {"[]", "array"},
      {"null", "null"},
      {manifest() + manifest(), "two objects"},
      {"{\"version\": 10300, \"name\": \"1.3.0\", \"size\": 26624, \"sha256\": " + sha + "}", "no sig"},
      {"{\"name\": \"1.3.0\", \"size\": 26624, \"sha256\": " + sha + ", \"sig\": " + sig + "}", "no version"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"version\": 10300"), "version twice"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"sig\": " + sig), "sig twice"},
      {manifest("\"10300\""), "version as a string"},
      {manifest("010300"), "leading zero"},
      {manifest("-10300"), "negative"},
      {manifest("10300.0"), "fraction"},
      {manifest("1e4", "\"1.0.0\""), "exponent"},
      {manifest("0", "\"0.0.0\""), "version 0"},
      {manifest("1000000", "\"100.0.0\""), "version past 99.99.99"},
      {manifest("99999999999999999999"), "version overflow"},
      {manifest("18446744073709561916"), "version 2^64 + 10300, which wraps to 10300"},
      {manifest("10300", "\"1.3.0\"", "0"), "size 0"},
      {manifest("10300", "\"1.3.0\"", "1966081"), "size past the app slot"},
      {manifest("10300", "\"1.3.0\"", "4294967296"), "size overflow"},
      {manifest("10300", "\"1.3.1\""), "name that does not spell the version"},
      {manifest("10300", "\"01.3.0\""), "name with a leading zero"},
      {manifest("10300", "\"1.3.0 \""), "name with a space"},
      {manifest("10300", "\"1.3\""), "name that is a prefix, 1.3"},
      {manifest("10300", "\"1.\""), "name that is a prefix, 1."},
      {manifest("10300", "\"\""), "empty name"},
      {manifest("10300", "10300"), "name as a number"},
      {manifest("10300", "\"1.3.0\"", "26624", "\"" + upper + "\""), "upper-case sha256"},
      {manifest("10300", "\"1.3.0\"", "26624", "\"" + upper.substr(1) + "\""), "63 hex digits"},
      {manifest("10300", "\"1.3.0\"", "26624", "\"" + std::string(GOOD_SHA256_HEX) + "0\""), "65 hex digits"},
      {manifest("10300", "\"1.3.0\"", "26624", "\"" + std::string(63, '0') + "g\""), "non-hex digit"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": {}"), "unknown object value"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": [1]"), "unknown array value"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": true"), "unknown true"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": null"), "unknown null"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": \"a\\\"b\""), "escape in a string"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": \"\xc3\xa9\""), "non-ASCII byte"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", \"x\": \"a\tb\""), "control byte in a string"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ","), "trailing comma"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", x: 1"), "unquoted key"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig, ", 'x': 1"), "single quotes"},
      {"{\"version\": 10300 \"name\": \"1.3.0\", \"size\": 26624, \"sha256\": " + sha + ", \"sig\": " + sig + "}",
       "missing comma"},
      {"{\"version\" 10300, \"name\": \"1.3.0\", \"size\": 26624, \"sha256\": " + sha + ", \"sig\": " + sig + "}",
       "missing colon"},
      {"{\"version\": 10300, \"name\": \"1.3.0", "unterminated string"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, "\"not base64!\""), "sig not base64"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, "\"\""), "empty sig"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, sig.substr(0, sig.size() - 2) + "\""), "sig missing padding"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, "\"" + base64(std::vector<uint8_t>(73, 0x30)) + "\""),
       "sig longer than 72 bytes"},
      {manifest("10300", "\"1.3.0\"", "26624", sha, "\"MEUCIQ=A\""), "padding inside"},
  };
  for (const auto& [text, what] : cases) assertCheck(UpdateCheck::Malformed, verify(text), what);
}

// Base64 that decodes to the same bytes but sets an unused bit has a second spelling: refused.
void test_noncanonical_base64_is_malformed() {
  static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string sig = GOOD_SIG_B64;
  TEST_ASSERT_EQUAL_CHAR('=', sig.back());
  const size_t last = sig.find_last_not_of('=');  // its lowest bit carries no data
  sig[last] = A[(strchr(A, sig[last]) - A) ^ 1];
  assertCheck(UpdateCheck::Malformed,
              verify(manifest("10300", "\"1.3.0\"", "26624", std::string("\"") + GOOD_SHA256_HEX + "\"",
                              "\"" + sig + "\"")),
              "unused bit set");
}

void test_malformed_der_signatures() {
  const std::string sha = std::string("\"") + GOOD_SHA256_HEX + "\"";
  const std::vector<uint8_t> der = goodDer();
  const size_t rLen = der[3];
  const std::vector<uint8_t> r(der.begin() + 4, der.begin() + 4 + static_cast<long>(rLen));
  const std::vector<uint8_t> s(der.begin() + 6 + static_cast<long>(rLen), der.end());
  auto seq = [](std::vector<uint8_t> body) {
    body.insert(body.begin(), {0x30, static_cast<uint8_t>(body.size())});
    return body;
  };
  auto integer = [](std::vector<uint8_t> v) {
    v.insert(v.begin(), {0x02, static_cast<uint8_t>(v.size())});
    return v;
  };
  auto join = [](std::vector<uint8_t> a, const std::vector<uint8_t>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
  };
  auto check = [&](UpdateCheck want, const std::vector<uint8_t>& d, const char* what) {
    assertCheck(want, verify(manifest("10300", "\"1.3.0\"", "26624", sha, sigField(d))), what);
  };
  TEST_ASSERT_EQUAL(0x30, der[0]);
  check(UpdateCheck::Ok, seq(join(integer(r), integer(s))), "rebuilt from parts");

  std::vector<uint8_t> t = der;
  t[0] = 0x31;
  check(UpdateCheck::Malformed, t, "SET, not SEQUENCE");
  t = der;
  t[1] += 1;
  check(UpdateCheck::Malformed, t, "length one past the end");
  t = der;
  t.push_back(0x00);
  check(UpdateCheck::Malformed, t, "a byte after the SEQUENCE");
  t = der;
  t.insert(t.begin() + 1, 0x81);
  check(UpdateCheck::Malformed, t, "long-form length");
  t = der;
  t[2] = 0x03;
  check(UpdateCheck::Malformed, t, "r not an INTEGER");
  check(UpdateCheck::Malformed, seq(integer(r)), "no s");
  TEST_ASSERT_EQUAL_size_t(70, der.size());
  check(UpdateCheck::Malformed, seq(join(join(integer(r), integer(s)), {0x05, 0x00})), "a NULL after s");
  check(UpdateCheck::Malformed, seq(join(integer({0x00}), integer(s))), "r = 0");
  check(UpdateCheck::Malformed, seq(join(integer({}), integer(s))), "r empty");
  check(UpdateCheck::Malformed, seq(join(integer({0x80, 0x01}), integer(s))), "r negative");
  check(UpdateCheck::Malformed, seq(join(integer(join({0x00, 0x00}, r)), integer(s))), "r with an extra zero");
  check(UpdateCheck::Malformed, seq(join(integer(r), integer(join({0x00}, {0x01})))), "s not minimal");
  check(UpdateCheck::Malformed, seq(join(integer(join({0x01}, std::vector<uint8_t>(32, 0xFF))), integer(s))),
        "r of 33 bytes");
  // Well formed but out of range: the crypto refuses it, not the parser.
  check(UpdateCheck::BadSignature, seq(join(integer(join({0x00}, std::vector<uint8_t>(32, 0xFF))), integer(s))),
        "r above the group order");
  check(UpdateCheck::BadSignature, seq(join(integer({0x01}), integer({0x01}))), "r = s = 1");
}

// Random edits to GOOD. Whatever still verifies must mean exactly what was signed.
void test_random_mutations_never_change_what_is_accepted() {
  Manifest good;
  TEST_ASSERT_EQUAL(UpdateCheck::Ok, updateParseManifest(GOOD, strlen(GOOD), good));
  uint32_t seed = 12345;
  auto next = [&seed](uint32_t n) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 8) % n;
  };
  const char ALPHABET[] = " \t\n{}[]\":,0123456789abcdefABCDEF+/=xn\\\x01\x7f\xff";
  int accepted = 0;
  for (int iter = 0; iter < 20000; ++iter) {
    std::string t = GOOD;
    const uint32_t edits = 1 + next(4);
    for (uint32_t e = 0; e < edits && !t.empty(); ++e) {
      const size_t at = next(static_cast<uint32_t>(t.size()));
      const char c = ALPHABET[next(sizeof ALPHABET - 1)];
      switch (next(3)) {
        case 0: t[at] = c; break;
        case 1: t.insert(t.begin() + static_cast<long>(at), c); break;
        default: t.erase(at, 1); break;
      }
    }
    std::vector<char> buf(t.begin(), t.end());
    Manifest m;
    if (updateVerifyManifest(buf.data(), buf.size(), TEST_PUBLIC_KEY, 10200, 10200, m) == UpdateCheck::Ok) {
      ++accepted;
      TEST_ASSERT_EQUAL_UINT32(good.version, m.version);
      TEST_ASSERT_EQUAL_UINT32(good.size, m.size);
      TEST_ASSERT_EQUAL_UINT8_ARRAY(good.sha256, m.sha256, 32);
      TEST_ASSERT_EQUAL_UINT8_ARRAY(good.sig, m.sig, 64);
    }
  }
  printf("random mutations: %d of 20000 still verified (whitespace edits), all as signed\n", accepted);
}

// --- the release workflow's output -----------------------------------------------------------

static std::vector<uint8_t> readFile(const char* path) {
  std::vector<uint8_t> data;
  FILE* f = fopen(path, "rb");
  if (!f) return data;
  uint8_t chunk[4096];
  size_t n;
  while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) data.insert(data.end(), chunk, chunk + n);
  fclose(f);
  return data;
}

// release.yml sets TAMA_MANIFEST and TAMA_FIRMWARE (and, for a dry run, TAMA_PUBKEY as 130 hex
// digits). Without them this test is skipped. Otherwise it checks the files exactly as the
// Stick will: the signature against the key, then the image's size and SHA-256.
void test_release_artifacts_verify() {
  const char* manifestPath = getenv("TAMA_MANIFEST");
  const char* firmwarePath = getenv("TAMA_FIRMWARE");
  if (!manifestPath || !firmwarePath) TEST_IGNORE_MESSAGE("TAMA_MANIFEST and TAMA_FIRMWARE not set");
  uint8_t key[65];
  memcpy(key, UPDATE_PUBLIC_KEY, 65);
  if (const char* hex = getenv("TAMA_PUBKEY")) {
    TEST_ASSERT_EQUAL_size_t_MESSAGE(130, strlen(hex), "TAMA_PUBKEY must be 130 hex digits");
    for (size_t i = 0; i < 65; ++i) TEST_ASSERT_EQUAL_INT(1, sscanf(hex + 2 * i, "%2hhx", &key[i]));
  }
  const std::vector<uint8_t> text = readFile(manifestPath);
  const std::vector<uint8_t> image = readFile(firmwarePath);
  TEST_ASSERT_TRUE_MESSAGE(!text.empty() && !image.empty(), "could not read the manifest or the firmware");
  Manifest m;
  const UpdateCheck got =
      updateVerifyManifest(reinterpret_cast<const char*>(text.data()), text.size(), key, 0, 0, m);
  TEST_ASSERT_EQUAL_STRING("ok", updateCheckName(got));
  uint8_t sha[32];
  unsigned int shaLen = 0;
  TEST_ASSERT_EQUAL_INT(1, EVP_Digest(image.data(), image.size(), sha, &shaLen, EVP_sha256(), nullptr));
  TEST_ASSERT_EQUAL_STRING("ok", updateCheckName(updateCheckImage(m, static_cast<uint32_t>(image.size()), sha)));
  printf("release artifacts: version %u, %u bytes, signature and sha256 verified\n", m.version, m.size);
}

static std::string refusal(uint32_t want, uint32_t available, uint32_t failed, uint32_t sinceMs, bool pending,
                           bool retry = false) {
  const char* why = updateInstallRefusal(want, available, failed, sinceMs, pending, retry);
  return why ? why : "ok";
}

void test_install_needs_the_checked_version_once_a_minute() {
  constexpr uint32_t NONE = UINT32_MAX;
  TEST_ASSERT_EQUAL_STRING("ok", refusal(10300, 10300, 0, NONE, false).c_str());
  TEST_ASSERT_EQUAL_STRING("ok", refusal(10300, 10300, 10400, 60000, false).c_str());
  TEST_ASSERT_EQUAL_STRING("not the version checked", refusal(10300, 0, 0, NONE, false).c_str());
  TEST_ASSERT_EQUAL_STRING("not the version checked", refusal(10400, 10300, 0, NONE, false).c_str());
  TEST_ASSERT_EQUAL_STRING("not the version checked", refusal(10200, 10300, 0, NONE, false).c_str());
  TEST_ASSERT_EQUAL_STRING("already failed", refusal(10400, 10400, 10400, NONE, false).c_str());
  TEST_ASSERT_EQUAL_STRING("one install a minute", refusal(10300, 10300, 0, 0, false).c_str());
  TEST_ASSERT_EQUAL_STRING("one install a minute", refusal(10300, 10300, 0, 59999, false).c_str());
  TEST_ASSERT_EQUAL_STRING("not marked valid yet", refusal(10300, 10300, 0, NONE, true).c_str());
}

// The page's Try again: a version that rolled back may install again, and only that rule gives way.
void test_a_retry_may_install_the_version_that_failed_and_nothing_else_changes() {
  constexpr uint32_t NONE = UINT32_MAX;
  TEST_ASSERT_EQUAL_STRING("ok", refusal(10400, 10400, 10400, NONE, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("ok", refusal(10400, 10400, 10400, 60000, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("ok", refusal(10300, 10300, 0, NONE, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("not the version checked", refusal(10400, 0, 10400, NONE, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("not the version checked", refusal(10400, 10500, 10400, NONE, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("one install a minute", refusal(10400, 10400, 10400, 59999, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("not marked valid yet", refusal(10400, 10400, 10400, NONE, true, true).c_str());
}

// B4: an install restart would drop a note or a voice coming in, so it waits, but not for ever.
void test_an_install_waits_for_a_message_coming_in_up_to_two_minutes() {
  TEST_ASSERT_FALSE(updateInstallHolds(false, 0));  // nothing coming in: at once
  TEST_ASSERT_TRUE(updateInstallHolds(true, 0));
  TEST_ASSERT_TRUE(updateInstallHolds(true, UPDATE_INSTALL_HOLD_MS - 1));
  TEST_ASSERT_FALSE(updateInstallHolds(true, UPDATE_INSTALL_HOLD_MS));  // then it goes ahead
  TEST_ASSERT_EQUAL_UINT32(120000, UPDATE_INSTALL_HOLD_MS);
}

void test_healthy_a_minute_after_mqtt_first_came_up() {
  HealthClock c;
  TEST_ASSERT_FALSE(c.healthy(false, 5000));
  TEST_ASSERT_FALSE(c.healthy(false, 200000));  // no MQTT ever: never healthy
  TEST_ASSERT_FALSE(c.healthy(true, 210000));   // up: the minute starts now
  TEST_ASSERT_FALSE(c.healthy(true, 269999));
  TEST_ASSERT_TRUE(c.healthy(true, 270000));
}

void test_a_drop_keeps_the_first_up_but_needs_mqtt_up_to_mark() {
  HealthClock c;
  TEST_ASSERT_FALSE(c.healthy(true, 1000));
  TEST_ASSERT_FALSE(c.healthy(false, 30000));
  TEST_ASSERT_FALSE(c.healthy(false, 61000));   // a minute on, but down now
  TEST_ASSERT_TRUE(c.healthy(true, 90000));     // back up: counted from 1000, not 90000
}

void test_the_minute_survives_millis_wrapping() {
  HealthClock c;
  TEST_ASSERT_FALSE(c.healthy(true, UINT32_MAX - 1000));
  TEST_ASSERT_FALSE(c.healthy(true, 58998));
  TEST_ASSERT_TRUE(c.healthy(true, 58999));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_good_manifest_verifies_with_its_fields);
  RUN_TEST(test_signed_line_is_the_section_16_line);
  RUN_TEST(test_layout_and_extra_fields_do_not_matter);
  RUN_TEST(test_top_version_verifies);
  RUN_TEST(test_wrong_key_is_a_bad_signature);
  RUN_TEST(test_signature_from_another_line_is_bad);
  RUN_TEST(test_each_field_changed_but_still_well_formed_is_a_bad_signature);
  RUN_TEST(test_every_flipped_byte_fails);
  RUN_TEST(test_public_key_off_the_curve_is_a_bad_signature);
  RUN_TEST(test_old_or_equal_versions_are_refused);
  RUN_TEST(test_version_checks_only_after_the_signature);
  RUN_TEST(test_image_size_and_hash_must_match);
  RUN_TEST(test_trailing_bytes);
  RUN_TEST(test_every_truncation_is_malformed);
  RUN_TEST(test_oversized_manifests_are_malformed);
  RUN_TEST(test_malformed_json_and_fields);
  RUN_TEST(test_noncanonical_base64_is_malformed);
  RUN_TEST(test_malformed_der_signatures);
  RUN_TEST(test_random_mutations_never_change_what_is_accepted);
  RUN_TEST(test_release_artifacts_verify);
  RUN_TEST(test_install_needs_the_checked_version_once_a_minute);
  RUN_TEST(test_a_retry_may_install_the_version_that_failed_and_nothing_else_changes);
  RUN_TEST(test_an_install_waits_for_a_message_coming_in_up_to_two_minutes);
  RUN_TEST(test_healthy_a_minute_after_mqtt_first_came_up);
  RUN_TEST(test_a_drop_keeps_the_first_up_but_needs_mqtt_up_to_mark);
  RUN_TEST(test_the_minute_survives_millis_wrapping);
  return UNITY_END();
}
