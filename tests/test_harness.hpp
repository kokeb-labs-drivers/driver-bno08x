// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_harness.hpp
 * @brief A dependency-free test registry and check macros for the host tests.
 *
 * Built with -fno-exceptions -fno-rtti like the firmware, so it uses plain function pointers and a
 * fixed table.
 */
#ifndef BNO08X_TEST_HARNESS_HPP
#define BNO08X_TEST_HARNESS_HPP

#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <string>

namespace ut {

using TestFn = void (*)();

struct TestCase {
  const char* name;
  TestFn fn;
};

inline constexpr int32_t kMaxTests = 512;

struct Registry {
  TestCase tests[kMaxTests]{};
  int32_t count = 0;
  int32_t failures = 0;
};

inline Registry& GetRegistry() {
  static Registry registry{};
  return registry;
}

struct Registrar {
  Registrar(const char* name, TestFn fn) {
    Registry& r = GetRegistry();
    if (r.count < kMaxTests) {
      r.tests[r.count++] = {name, fn};
    }
  }
};

inline void ReportFailure(const char* file, int32_t line, const char* what) {
  ++GetRegistry().failures;
  std::printf("    FAIL %s:%" PRId32 ": %s\n", file, line, what);
}

inline void ReportFailureValues(const char* file, int32_t line, const char* what, int64_t a,
                                int64_t b) {
  ++GetRegistry().failures;
  // long long, not PRId64: newlib hides the 64-bit PRI macros under the strict dialect on Arm.
  std::printf("    FAIL %s:%" PRId32 ": %s (%lld vs %lld)\n", file, line, what,
              static_cast<long long>(a), static_cast<long long>(b));
}

/// Reports the failure of `CHECK_STR` with both strings.
inline void CheckString(const char* file, int32_t line, const char* what, const std::string& a,
                        const std::string& b) {
  if (a != b) {
    std::string message = what;
    message += ": '";
    message += a;
    message += "' vs '";
    message += b;
    message += "'";
    ReportFailure(file, line, message.c_str());
  }
}

} // namespace ut

#define UT_CONCAT2(a, b) a##b
#define UT_CONCAT(a, b) UT_CONCAT2(a, b)

/// Define a test case.
#define TEST_CASE(name)                                                                            \
  static void UT_CONCAT(ut_fn_, __LINE__)();                                                       \
  static const ::ut::Registrar UT_CONCAT(ut_reg_, __LINE__)(name, &UT_CONCAT(ut_fn_, __LINE__));   \
  static void UT_CONCAT(ut_fn_, __LINE__)()

/// Non-fatal check.
#define CHECK(cond)                                                                                \
  do {                                                                                             \
    const bool ut_ok = static_cast<bool>(cond); /* one name, so `a || b` is not rewritten */       \
    if (!ut_ok) {                                                                                  \
      ::ut::ReportFailure(__FILE__, __LINE__, #cond);                                              \
    }                                                                                              \
  } while (0)

/// Non-fatal equality check of two integral or enum values.
#define CHECK_EQ(a, b)                                                                             \
  do {                                                                                             \
    const auto ut_a = (a);                                                                         \
    const auto ut_b = (b);                                                                         \
    if (!(ut_a == ut_b)) {                                                                         \
      ::ut::ReportFailureValues(__FILE__, __LINE__, #a " == " #b, static_cast<int64_t>(ut_a),      \
                                static_cast<int64_t>(ut_b));                                       \
    }                                                                                              \
  } while (0)

/// Non-fatal equality check of two strings.
#define CHECK_STR(a, b) ::ut::CheckString(__FILE__, __LINE__, #a " == " #b, (a), (b))

/// Fatal check: stop the current test case.
#define REQUIRE(cond)                                                                              \
  do {                                                                                             \
    if (!(cond)) {                                                                                 \
      ::ut::ReportFailure(__FILE__, __LINE__, #cond);                                              \
      return;                                                                                      \
    }                                                                                              \
  } while (0)

#endif // BNO08X_TEST_HARNESS_HPP
