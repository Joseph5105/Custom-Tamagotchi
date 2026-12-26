// The pinned roots (ARCHITECTURE.md section 19, risk 16): every certificate in each bundle parses,
// and each bundle trusts more than one CA, so one CA change can't cut the Stick off.
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <set>
#include <cstring>
#include <string>
#include <unity.h>
#include "broker_ca.h"
#include "pages_ca.h"

void setUp() {}
void tearDown() {}

// The organization of each certificate in `pem`, or an empty set if any part fails to parse
static std::multiset<std::string> organizations(const char* pem) {
  std::multiset<std::string> orgs;
  BIO* bio = BIO_new_mem_buf(pem, -1);
  while (X509* cert = PEM_read_bio_X509(bio, nullptr, nullptr, nullptr)) {
    char org[128] = "";
    X509_NAME_get_text_by_NID(X509_get_subject_name(cert), NID_organizationName, org, sizeof(org));
    orgs.insert(org);
    X509_free(cert);
  }
  BIO_free(bio);
  size_t begins = 0;
  for (const char* at = pem; (at = strstr(at, "-----BEGIN CERTIFICATE-----")); at++) begins++;
  return begins == orgs.size() ? orgs : std::multiset<std::string>{};
}

static size_t distinctCas(const std::multiset<std::string>& orgs) {
  std::set<std::string> cas;
  for (const std::string& o : orgs) cas.insert(o == "ISRG" ? "Internet Security Research Group" : o);
  return cas.size();
}

static void test_the_broker_bundle_trusts_two_cas() {
  const auto orgs = organizations(BROKER_CA);
  TEST_ASSERT_EQUAL(2, orgs.size());
  TEST_ASSERT_EQUAL(2, distinctCas(orgs));
}

static void test_the_pages_bundle_trusts_two_cas() {
  const auto orgs = organizations(PAGES_CA);
  TEST_ASSERT_EQUAL(3, orgs.size());
  TEST_ASSERT_EQUAL(2, distinctCas(orgs));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_broker_bundle_trusts_two_cas);
  RUN_TEST(test_the_pages_bundle_trusts_two_cas);
  return UNITY_END();
}
