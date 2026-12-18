// The Stick's signature check, through mbedTLS 4's PSA API (ESP-IDF 6.1 has no other ECDSA API).
#ifdef ARDUINO
#include <psa/crypto.h>
#include "update.h"

bool updateEcdsaVerify(const uint8_t publicKey[65], const uint8_t* msg, size_t len, const uint8_t sig[64]) {
  constexpr psa_algorithm_t ALG = PSA_ALG_ECDSA(PSA_ALG_SHA_256);
  if (psa_crypto_init() != PSA_SUCCESS) return false;
  psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_type(&attr, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
  psa_set_key_bits(&attr, 256);
  psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_VERIFY_MESSAGE);
  psa_set_key_algorithm(&attr, ALG);
  psa_key_id_t key;
  if (psa_import_key(&attr, publicKey, 65, &key) != PSA_SUCCESS) return false;
  const psa_status_t status = psa_verify_message(key, ALG, msg, len, sig, 64);
  psa_destroy_key(key);
  return status == PSA_SUCCESS;
}
#endif
