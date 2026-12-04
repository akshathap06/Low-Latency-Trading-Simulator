#pragma once
// Stage 1 (ingestion): synthetic market-data feed.
//
// Generates a deterministic (seeded) stream of top-of-book quotes from a
// regime-switching random walk: the drift flips between trending-up,
// trending-down and mean-reverting regimes, which gives the momentum strategy
// something real to react to. Integer-only arithmetic on the hot path.

#include <cstdint>

#include "llt/market/types.hpp"

namespace llt {

// xoshiro256** — fast, high-quality, deterministic PRNG.
class Rng {
public:
    explicit Rng(std::uint64_t seed) noexcept {
        for (auto& s : s_) s = splitmix(seed);
    }
    std::uint64_t next() noexcept {
        const std::uint64_t result = rotl(s_[1] * 5, 7) * 9;
        const std::uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = rotl(s_[3], 45);
        return result;
    }
    // Uniform integer in [0, n).
    std::uint32_t below(std::uint32_t n) noexcept {
        return static_cast<std::uint32_t>(((next() >> 32) * n) >> 32);
    }

private:
    static std::uint64_t rotl(std::uint64_t x, int k) noexcept { return (x << k) | (x >> (64 - k)); }
    static std::uint64_t splitmix(std::uint64_t& x) noexcept {
        std::uint64_t z = (x += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    std::uint64_t s_[4]{};
};

struct FeedConfig {
    Symbol symbol = make_symbol("AAPL");
    Price start_price = 19'000;   // $190.00
    Price spread = 2;             // 2 ticks
    std::uint64_t seed = 42;
    std::uint32_t mean_regime_len = 2'000;  // ticks per regime, on average
};

class FeedGenerator {
public:
    explicit FeedGenerator(const FeedConfig& cfg = {}) noexcept
        : cfg_(cfg), rng_(cfg.seed), mid_(cfg.start_price) {
        pick_regime();
    }

    // Fills `ev` with the next quote. `origin` is the latency start timestamp.
    void next(MarketEvent& ev, Ticks origin) noexcept {
        if (--regime_left_ == 0) pick_regime();

        // Step in {-2..+2} ticks, biased by the regime's drift (out of 1024).
        const std::int32_t r = static_cast<std::int32_t>(rng_.below(1024));
        std::int32_t step = static_cast<std::int32_t>(rng_.below(5)) - 2;
        if (r < drift_up_) step += 1;
        else if (r > 1023 - drift_down_) step -= 1;
        // Mean reversion pulls back toward the start price in the "chop" regime.
        if (reverting_ && rng_.below(8) == 0) step += (mid_ < cfg_.start_price) ? 1 : -1;

        mid_ += step;
        if (mid_ < 100) mid_ = 100;  // keep the price positive

        ev.seq = ++seq_;
        ev.origin = origin;
        ev.bid = mid_ - cfg_.spread / 2;
        ev.ask = ev.bid + cfg_.spread;
        ev.last = mid_;
        ev.bid_size = 100 + static_cast<Qty>(rng_.below(900));
        ev.ask_size = 100 + static_cast<Qty>(rng_.below(900));
        ev.symbol = cfg_.symbol;
    }

    [[nodiscard]] std::uint64_t produced() const noexcept { return seq_; }

private:
    void pick_regime() noexcept {
        regime_left_ = cfg_.mean_regime_len / 2 + rng_.below(cfg_.mean_regime_len);
        switch (rng_.below(3)) {
            case 0: drift_up_ = 176; drift_down_ = 92; reverting_ = false; break;   // trend up
            case 1: drift_up_ = 92; drift_down_ = 176; reverting_ = false; break;   // trend down
            default: drift_up_ = 120; drift_down_ = 120; reverting_ = true; break;    // chop
        }
    }

    FeedConfig cfg_;
    Rng rng_;
    Price mid_;
    std::uint64_t seq_{0};
    std::uint32_t regime_left_{1};
    std::int32_t drift_up_{0};
    std::int32_t drift_down_{0};
    bool reverting_{false};
};

}  // namespace llt
