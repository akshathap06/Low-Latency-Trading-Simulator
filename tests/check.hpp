#pragma once
// Minimal zero-dependency test helpers: CHECK / CHECK_EQ / CHECK_NEAR + a runner.
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace test {
inline int failures = 0;
inline int checks = 0;
}  // namespace test

#define CHECK(cond)                                                                        \
    do {                                                                                   \
        ++test::checks;                                                                    \
        if (!(cond)) {                                                                     \
            ++test::failures;                                                              \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                                  \
    } while (0)

#define CHECK_EQ(a, b)                                                                              \
    do {                                                                                            \
        ++test::checks;                                                                             \
        const auto va_ = (a);                                                                       \
        const auto vb_ = (b);                                                                       \
        if (!(va_ == vb_)) {                                                                        \
            ++test::failures;                                                                       \
            std::fprintf(stderr, "%s:%d: CHECK_EQ failed: %s == %s (%.6g vs %.6g)\n", __FILE__,   \
                         __LINE__, #a, #b, static_cast<double>(va_), static_cast<double>(vb_));    \
        }                                                                                           \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                                    \
    do {                                                                                         \
        ++test::checks;                                                                          \
        const double va_ = static_cast<double>(a);                                               \
        const double vb_ = static_cast<double>(b);                                               \
        if (std::fabs(va_ - vb_) > (tol)) {                                                      \
            ++test::failures;                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK_NEAR failed: %s ~ %s (%.6g vs %.6g)\n", __FILE__, \
                         __LINE__, #a, #b, va_, vb_);                                            \
        }                                                                                        \
    } while (0)

#define RUN(fn)                                  \
    do {                                         \
        std::printf("  %-44s", #fn);             \
        const int before_ = test::failures;      \
        fn();                                    \
        std::puts(test::failures == before_ ? "ok" : "FAILED"); \
    } while (0)

inline int test_summary() {
    std::printf("%d checks, %d failures\n", test::checks, test::failures);
    return test::failures == 0 ? 0 : 1;
}
