// The signature check for native tests and the release workflow, through OpenSSL's libcrypto.
// A second ECDSA implementation, so the tests don't share a mistake with the Stick's mbedTLS.
#ifndef ARDUINO
#include <openssl/bn.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <string.h>
#include "update.h"

namespace {
// A P-256 SubjectPublicKeyInfo, up to the point's 65 bytes.
constexpr uint8_t SPKI_PREFIX[26] = {0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01,
                                     0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00};
}  // namespace

bool updateEcdsaVerify(const uint8_t publicKey[65], const uint8_t* msg, size_t len, const uint8_t sig[64]) {
  uint8_t spki[sizeof SPKI_PREFIX + 65];
  memcpy(spki, SPKI_PREFIX, sizeof SPKI_PREFIX);
  memcpy(spki + sizeof SPKI_PREFIX, publicKey, 65);
  const unsigned char* p = spki;
  EVP_PKEY* key = d2i_PUBKEY(nullptr, &p, sizeof spki);
  ECDSA_SIG* s = ECDSA_SIG_new();
  BIGNUM* r = BN_bin2bn(sig, 32, nullptr);
  BIGNUM* ss = BN_bin2bn(sig + 32, 32, nullptr);
  unsigned char* der = nullptr;
  int derLen = -1;
  if (s && r && ss && ECDSA_SIG_set0(s, r, ss) == 1) {
    r = ss = nullptr;
    derLen = i2d_ECDSA_SIG(s, &der);
  }
  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  const bool ok = key && ctx && derLen > 0 && EVP_DigestVerifyInit(ctx, nullptr, EVP_sha256(), nullptr, key) == 1 &&
                  EVP_DigestVerify(ctx, der, static_cast<size_t>(derLen), msg, len) == 1;
  EVP_MD_CTX_free(ctx);
  OPENSSL_free(der);
  BN_free(r);
  BN_free(ss);
  ECDSA_SIG_free(s);
  EVP_PKEY_free(key);
  return ok;
}
#endif
