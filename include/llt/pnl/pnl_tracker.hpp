#pragma once
// Stage 4: position keeping, P&L and drawdown.
//
// Average-cost accounting on integer-tick prices. Handles
// fills that reduce, close, or flip a position. Every event (filled or not)
// marks the open position to the current mid, so equity and max drawdown are
// tracked tick by tick.

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "llt/market/types.hpp"

namespace llt {

class PnlTracker {
public:
    void on_fill(const Fill& f) noexcept {
        last_mark_ = f.mark;
        if (f.fill_qty != 0) apply_fill(f.fill_price, f.fill_qty);

        const double eq = equity_ticks();
        peak_ = std::max(peak_, eq);
        max_drawdown_ = std::max(max_drawdown_, peak_ - eq);
    }

    [[nodiscard]] Qty position() const noexcept { return position_; }
    [[nodiscard]] std::uint64_t fills() const noexcept { return fills_; }
    [[nodiscard]] double realized_ticks() const noexcept { return realized_; }
    [[nodiscard]] double unrealized_ticks() const noexcept {
        if (position_ == 0) return 0.0;
        return (static_cast<double>(last_mark_) - avg_price_) * static_cast<double>(position_);
    }
    [[nodiscard]] double equity_ticks() const noexcept {
        return realized_ + unrealized_ticks();
    }
    [[nodiscard]] double max_drawdown_ticks() const noexcept { return max_drawdown_; }
    [[nodiscard]] double avg_price() const noexcept { return avg_price_; }

    // Dollar helpers (1 tick = $0.01 per share).
    [[nodiscard]] double realized_usd() const noexcept { return realized_ * kTickSize; }
    [[nodiscard]] double unrealized_usd() const noexcept { return unrealized_ticks() * kTickSize; }
    [[nodiscard]] double equity_usd() const noexcept { return equity_ticks() * kTickSize; }
    [[nodiscard]] double max_drawdown_usd() const noexcept { return max_drawdown_ * kTickSize; }

private:
    void apply_fill(Price px, Qty qty) noexcept {
        ++fills_;
        const bool same_dir = position_ == 0 || (position_ > 0) == (qty > 0);
        if (same_dir) {
            const double total = avg_price_ * std::abs(position_) + static_cast<double>(px) * std::abs(qty);
            position_ += qty;
            avg_price_ = total / std::abs(position_);
            return;
        }
        // Reducing / closing / flipping.
        const Qty closing = std::min(std::abs(qty), std::abs(position_));
        const Qty pos_sign = position_ > 0 ? 1 : -1;
        realized_ += static_cast<double>(closing) * (static_cast<double>(px) - avg_price_) * pos_sign;
        position_ += qty;
        if (position_ == 0) avg_price_ = 0.0;
        else if ((position_ > 0) != (pos_sign > 0)) avg_price_ = static_cast<double>(px);  // flipped
    }

    Qty position_{0};
    double avg_price_{0.0};
    double realized_{0.0};
    Price last_mark_{0};
    double peak_{0.0};
    double max_drawdown_{0.0};
    std::uint64_t fills_{0};
};

}  // namespace llt
