#pragma once
#include <stddef.h>
#include <stdint.h>

// Signed firmware manifests (ARCHITECTURE.md section 16). Plain C++, so it is tested on the Mac.
// manifest.json comes from the internet, so every byte is untrusted until the signature checks
// out. The signature covers one line, "tama-fw <version> <size> <sha256>\n", which is rebuilt
// from the parsed fields. The parser accepts exactly one spelling of each signed field, so a
// manifest and its line match one to one. The signature has two valid forms, (r, s) and
// (r, n - s), which is harmless: both sign the same line. Unknown keys are not signed, so
// nothing may act on one.

constexpr size_t   UPDATE_MANIFEST_MAX = 512;       // manifest.json is about 230 bytes
constexpr uint32_t UPDATE_IMAGE_MAX = 0x1E0000;     // one app slot of min_spiffs.csv
constexpr uint32_t UPDATE_VERSION_MAX = 999999;     // 99.99.99
constexpr size_t   UPDATE_LINE_MAX = 96;            // "tama-fw 999999 1966080 <64 hex>\n" is 87

struct Manifest {
  uint32_t version;     // major * 10000 + minor * 100 + patch
  uint32_t size;        // bytes in firmware.bin, 1 to UPDATE_IMAGE_MAX
  uint8_t  sha256[32];  // of firmware.bin
  uint8_t  sig[64];     // ECDSA P-256 r then s, big-endian, from the DER in "sig"
};

// What a check found. 12b's Failed(reason) shows it.
enum class UpdateCheck : uint8_t {
  Ok,
  Malformed,     // not a manifest this firmware accepts
  BadSignature,  // the signature does not match the line and the built-in key
  NotNewer,      // at or below the running version or the floor (anti-rollback)
  SizeMismatch,  // the downloaded image's length differs from the manifest's
  HashMismatch,  // the downloaded image's SHA-256 differs from the manifest's
};

const char* updateCheckName(UpdateCheck c);

// Parses manifest.json: one JSON object with "version", "size", "name", "sha256", and "sig",
// each once. "name" must spell "version" (10300 is "1.3.0"), since it is not signed. Other keys
// are allowed if their value is a string or a number, so later manifests can add fields. Strings
// have no escapes. Only whitespace may follow the object. Checks no signature.
UpdateCheck updateParseManifest(const char* text, size_t len, Manifest& out);

// Writes the signed line for m into buf with a closing NUL. Returns its length without the NUL.
size_t updateSignedLine(const Manifest& m, char* buf, size_t cap);

// Parses, checks the signature against publicKey (an uncompressed P-256 point: 0x04, X, Y),
// then requires a version above both running and floor. out is valid only on Ok.
UpdateCheck updateVerifyManifest(const char* text, size_t len, const uint8_t publicKey[65],
                                 uint32_t running, uint32_t floor, Manifest& out);

// Compares a downloaded image's length and SHA-256 with a verified manifest's.
UpdateCheck updateCheckImage(const Manifest& m, uint32_t size, const uint8_t sha256[32]);

// Why an install command is refused before the Stick restarts for it, or nullptr to go ahead.
// `available`: what the last check found, 0 for none. `failed`: "fwfail", a version that was installed
// and didn't start. `sinceInstallMs`: since the last install failed, at boot or before the
// restart, UINT32_MAX for none. `pending`: this image hasn't marked itself valid, so the other slot is its
// way back and must not be written. `retry`: the command asked to install `failed` again, as the
// page's Try again does. Every other refusal still holds.
constexpr uint32_t UPDATE_INSTALL_EVERY_MS = 60000;
const char* updateInstallRefusal(uint32_t want, uint32_t available, uint32_t failed, uint32_t sinceInstallMs,
                                 bool pending, bool retry);

// An install restarts the Stick, which drops a note or a voice coming in, so it waits while one is
// (`arriving`), up to UPDATE_INSTALL_HOLD_MS after its command. Then it goes ahead, and that message is
// lost. NOTE_IDLE_MS (include/messages.h) drops a message idle that long, so the bound only cuts off one
// whose chunks keep coming.
constexpr uint32_t UPDATE_INSTALL_HOLD_MS = 120000;
bool updateInstallHolds(bool arriving, uint32_t sinceCommandMs);

// A new image marks itself valid once MQTT is up and has been for UPDATE_HEALTHY_AFTER_MS, with the
// loop still running to ask, so a hang in its first minute online rolls it back as well. Each loop
// tells it whether MQTT is up now. A link that drops and comes back keeps the first time it came up.
constexpr uint32_t UPDATE_HEALTHY_AFTER_MS = 60000;
struct HealthClock {
  bool seen = false;
  uint32_t upAtMs = 0;
  bool healthy(bool mqttUp, uint32_t nowMs);
};

// The crypto, one backend per build: mbedTLS PSA on the Stick (update_crypto_psa.cpp),
// OpenSSL's libcrypto on the Mac and in CI (update_crypto_native.cpp).
bool updateEcdsaVerify(const uint8_t publicKey[65], const uint8_t* msg, size_t len, const uint8_t sig[64]);
