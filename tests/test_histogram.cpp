#include "check.hpp"
#include "llt/core/histogram.hpp"

using llt::LatencyHistogram;

static void small_values_are_exact() {
    LatencyHistogram h;
    for (std::uint64_t v = 1; v <= 100; ++v) h.record(v);
    CHECK_EQ(h.count(), 100u);
    CHECK_EQ(h.min(), 1u);
    CHECK_EQ(h.max(), 100u);
    CHECK_EQ(h.percentile(0.5), 50u);
    CHECK_EQ(h.percentile(0.99), 99u);
    CHECK_NEAR(h.mean(), 50.5, 1e-9);
}

static void bucket_bounds_are_contiguous_and_contain_value() {
    for (std::size_t i = 1; i < 3000; ++i)
        CHECK_EQ(LatencyHistogram::lower_bound(i), LatencyHistogram::upper_bound(i - 1) + 1);
    for (std::uint64_t v : {0ull, 1ull, 127ull, 128ull, 129ull, 1000ull, 123456ull, 1ull << 40}) {
        const auto i = LatencyHistogram::index_of(v);
        CHECK(LatencyHistogram::lower_bound(i) <= v && v <= LatencyHistogram::upper_bound(i));
    }
}

static void percentiles_within_two_percent() {
    LatencyHistogram h;
    for (std::uint64_t v = 1; v <= 1'000'000; ++v) h.record(v);
    for (double q : {0.5, 0.9, 0.99, 0.999}) {
        const double exact = q * 1'000'000.0;
        CHECK_NEAR(static_cast<double>(h.percentile(q)), exact, exact * 0.02);
    }
}

static void merge_adds_up() {
    LatencyHistogram a, b;
    for (int i = 0; i < 1000; ++i) a.record(200);
    for (int i = 0; i < 1000; ++i) b.record(5000);
    a.merge(b);
    CHECK_EQ(a.count(), 2000u);
    CHECK_EQ(a.min(), 200u);
    CHECK_EQ(a.max(), 5000u);
}

int main() {
    std::puts("test_histogram");
    RUN(small_values_are_exact);
    RUN(bucket_bounds_are_contiguous_and_contain_value);
    RUN(percentiles_within_two_percent);
    RUN(merge_adds_up);
    return test_summary();
}
