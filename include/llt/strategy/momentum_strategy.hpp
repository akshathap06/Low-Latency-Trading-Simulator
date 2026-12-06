#pragma once
// Stage 2: dual moving-average momentum strategy.
//
// Fast/slow simple moving averages over fixed-size circular windows: O(1) per
// tick, no allocation after construction (the old std::deque version allocated
// as it grew). Prices are integer ticks, so the running sums are exact.
// Emits Buy when the fast MA crosses above slow + threshold, Sell when it
// crosses below slow - threshold, otherwise None. Signals fire on the *cross*
// (state change), not on every tick the condition holds.

#include <cstddef>
#include <cstdint>
#include <memory>

#include "llt/market/types.hpp"

namespace llt {

class RollingMean {
public:
    explicit RollingMean(std::size_t window)
        : window_(window == 0 ? 1 : window), values_(std::make_unique<Price[]>(window_)) {}

    void push(Price v) noexcept {
        if (filled_ == window_) sum_ -= values_[pos_];
        else ++filled_;
        values_[pos_] = v;
        sum_ += v;
        if (++pos_ == window_) pos_ = 0;
    }
    [[nodiscard]] bool ready() const noexcept { return filled_ == window_; }
    [[nodiscard]] double mean() const noexcept {
        return filled_ ? static_cast<double>(sum_) / static_cast<double>(filled_) : 0.0;
    }
    [[nodiscard]] std::size_t window() const noexcept { return window_; }

private:
    std::size_t window_;
    std::unique_ptr<Price[]> values_;
    std::size_t pos_{0};
    std::size_t filled_{0};
    std::int64_t sum_{0};
};

struct StrategyConfig {
    std::size_t fast_window = 20;
    std::size_t slow_window = 100;
    double threshold_ticks = 1.0;  // hysteresis band around the slow MA
};

class MomentumStrategy {
public:
    explicit MomentumStrategy(const StrategyConfig& cfg = {})
        : fast_(cfg.fast_window), slow_(cfg.slow_window), threshold_(cfg.threshold_ticks) {}

    Signal on_event(const MarketEvent& ev) noexcept {
        fast_.push(ev.last);
        slow_.push(ev.last);

        Signal s;
        s.seq = ev.seq;
        s.origin = ev.origin;
        s.bid = ev.bid;
        s.ask = ev.ask;
        s.fast_ma = fast_.mean();
        s.slow_ma = slow_.mean();
        s.side = Side::None;

        if (slow_.ready()) {
            Side regime = regime_;
            if (s.fast_ma > s.slow_ma + threshold_) regime = Side::Buy;
            else if (s.fast_ma < s.slow_ma - threshold_) regime = Side::Sell;
            if (regime != regime_) {
                s.side = regime;  // fire only on the cross
                regime_ = regime;
            }
        }
        return s;
    }

private:
    RollingMean fast_;
    RollingMean slow_;
    double threshold_;
    Side regime_{Side::None};
};

}  // namespace llt
