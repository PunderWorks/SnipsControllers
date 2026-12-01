#include <unity.h>

#include <cctype>
#include <cstring>

#include "firmware_version.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// One semver number: digits, with no leading zero unless it's just "0".
// Advances *p past it.
bool parseNumber(const char **p) {
  const char *start = *p;
  while (std::isdigit(static_cast<unsigned char>(**p))) ++*p;
  const size_t length = static_cast<size_t>(*p - start);
  return length > 0 && !(length > 1 && start[0] == '0');
}

// MAJOR.MINOR.PATCH exactly: the release version, with no pre-release or
// build suffix (the build adds "-dev" itself when it should).
bool isReleaseSemver(const char *text) {
  const char *p = text;
  return parseNumber(&p) && *p++ == '.' && parseNumber(&p) && *p++ == '.' &&
         parseNumber(&p) && *p == '\0';
}

}  // namespace

void test_semver_checker_accepts_and_rejects() {
  TEST_ASSERT_TRUE(isReleaseSemver("1.0.0"));
  TEST_ASSERT_TRUE(isReleaseSemver("10.20.300"));
  TEST_ASSERT_FALSE(isReleaseSemver("1.0"));
  TEST_ASSERT_FALSE(isReleaseSemver("1.0.0.0"));
  TEST_ASSERT_FALSE(isReleaseSemver("01.0.0"));
  TEST_ASSERT_FALSE(isReleaseSemver("v1.0.0"));
  TEST_ASSERT_FALSE(isReleaseSemver("1.0.0-dev"));
  TEST_ASSERT_FALSE(isReleaseSemver(""));
}

// A bump in firmware_version.h must still be MAJOR.MINOR.PATCH.
void test_firmware_semver_is_valid() {
  TEST_ASSERT_TRUE_MESSAGE(isReleaseSemver(FIRMWARE_SEMVER),
                           "FIRMWARE_SEMVER must be MAJOR.MINOR.PATCH");
}

// The native build never defines FIRMWARE_DIRTY or FIRMWARE_COMMIT (only
// scripts/firmware_version.py does, for esp32s3), so the shown version is
// the plain semver and the commit is the fallback.
void test_native_build_shows_the_plain_semver() {
  TEST_ASSERT_EQUAL_STRING(FIRMWARE_SEMVER, Firmware::kVersion);
  TEST_ASSERT_EQUAL_STRING("unknown", Firmware::kCommit);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_semver_checker_accepts_and_rejects);
  RUN_TEST(test_firmware_semver_is_valid);
  RUN_TEST(test_native_build_shows_the_plain_semver);
  return UNITY_END();
}
