#pragma once
// Fixed-size log-linear latency histogram (HdrHistogram-style, ~1.6% precision).
//
// Recording is O(1) and allocation-free, so it can sit on the hot path for 10M+
// samples without the O(n log n) sort (and 80 MB of samples) that a
// store-everything-then-sort approach needs.
//
// Bucketing: values < 128 ns get their own bucket. Above that, each power of two
// is split into 64 linear sub-buckets.

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace llt {

class LatencyHistogram {
public:
    static constexpr int kSubBits = 6;
    static constexpr std::uint64_t kSub = 1ull << kSubBits;       // 64
    static constexpr std::size_t kBuckets = (64 - kSubBits) * kSub + 2 * kSub;

    void record(std::uint64_t ns) noexcept {
        ++counts_[index_of(ns)];
        ++count_;
        sum_ += ns;
        min_ = std::min(min_, ns);
        max_ = std::max(max_, ns);
    }

    void merge(const LatencyHistogram& other) noexcept {
        for (std::size_t i = 0; i < kBuckets; ++i) counts_[i] += other.counts_[i];
        count_ += other.count_;
        sum_ += other.sum_;
        min_ = std::min(min_, other.min_);
        max_ = std::max(max_, other.max_);
    }

    void reset() noexcept { *this = LatencyHistogram{}; }

    // q in [0, 1]. Returns the midpoint of the bucket holding the q-th sample,
    // clamped to the observed [min, max].
    [[nodiscard]] std::uint64_t percentile(double q) const noexcept {
        if (count_ == 0) return 0;
        if (q <= 0.0) return min_;
        if (q >= 1.0) return max_;
        const auto rank = static_cast<std::uint64_t>(q * static_cast<double>(count_ - 1)) + 1;
        std::uint64_t seen = 0;
        for (std::size_t i = 0; i < kBuckets; ++i) {
            seen += counts_[i];
            if (seen >= rank) {
                const std::uint64_t mid = (lower_bound(i) + upper_bound(i)) / 2;
                return std::clamp(mid, min_, max_);
            }
        }
        return max_;
    }

    [[nodiscard]] std::uint64_t count() const noexcept { return count_; }
    [[nodiscard]] std::uint64_t min() const noexcept { return count_ ? min_ : 0; }
    [[nodiscard]] std::uint64_t max() const noexcept { return max_; }
    [[nodiscard]] double mean() const noexcept {
        return count_ ? static_cast<double>(sum_) / static_cast<double>(count_) : 0.0;
    }

    // Bucket access for exporting a plot-friendly distribution.
    [[nodiscard]] std::uint64_t bucket_count(std::size_t i) const noexcept { return counts_[i]; }

    static constexpr std::size_t index_of(std::uint64_t v) noexcept {
        if (v < 2 * kSub) return static_cast<std::size_t>(v);
        const int msb = 63 - std::countl_zero(v);  // >= 7
        const int shift = msb - kSubBits;           // >= 1
        return static_cast<std::size_t>(shift) * kSub + static_cast<std::size_t>(v >> shift);
    }
    static constexpr std::uint64_t lower_bound(std::size_t idx) noexcept {
        if (idx < 2 * kSub) return idx;
        const std::uint64_t shift = idx / kSub - 1;
        const std::uint64_t sub = idx - shift * kSub;
        return sub << shift;
    }
    static constexpr std::uint64_t upper_bound(std::size_t idx) noexcept {
        if (idx < 2 * kSub) return idx;
        const std::uint64_t shift = idx / kSub - 1;
        const std::uint64_t sub = idx - shift * kSub;
        return ((sub + 1) << shift) - 1;
    }

private:
    std::array<std::uint64_t, kBuckets> counts_{};
    std::uint64_t count_{0};
    std::uint64_t sum_{0};
    std::uint64_t min_{std::numeric_limits<std::uint64_t>::max()};
    std::uint64_t max_{0};
};

}  // namespace llt
