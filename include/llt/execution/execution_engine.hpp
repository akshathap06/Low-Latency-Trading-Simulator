#pragma once
// Stage 3: pre-trade risk check + simulated fills.
//
// Each signal becomes a marketable order for `order_qty`, crossing the spread
// (buys lift the ask, sells hit the bid). A hard position limit is enforced
// before the order is "sent": orders that would breach it are rejected, never
// partially trusted. The strategy flips between long and short, so a signal in
// the opposite direction first flattens and then opens the new position.

#include <cstdlib>

#include "llt/market/types.hpp"

namespace llt {

struct ExecutionConfig {
    Qty order_qty = 100;
    Qty max_position = 500;  // absolute shares, long or short
};

class ExecutionEngine {
public:
    explicit ExecutionEngine(const ExecutionConfig& cfg = {}) noexcept : cfg_(cfg) {}

    Fill on_signal(const Signal& s) noexcept {
        Fill f;
        f.seq = s.seq;
        f.origin = s.origin;
        f.mark = (s.bid + s.ask) / 2;
        f.fill_price = 0;
        f.fill_qty = 0;
        f.requested = s.side;
        f.risk_rejected = false;

        if (s.side == Side::None) return f;

        // Target: flatten any opposite position, then add one clip in the signal direction.
        const Qty dir = static_cast<Qty>(s.side);
        Qty qty = cfg_.order_qty;
        if (position_ != 0 && (position_ > 0) != (dir > 0)) qty += std::abs(position_);

        const Qty new_pos = position_ + dir * qty;
        if (std::abs(new_pos) > cfg_.max_position) {
            f.risk_rejected = true;
            ++rejects_;
            return f;
        }

        position_ = new_pos;
        f.fill_qty = dir * qty;
        f.fill_price = dir > 0 ? s.ask : s.bid;
        ++orders_;
        return f;
    }

    [[nodiscard]] Qty position() const noexcept { return position_; }
    [[nodiscard]] std::uint64_t orders() const noexcept { return orders_; }
    [[nodiscard]] std::uint64_t rejects() const noexcept { return rejects_; }

private:
    ExecutionConfig cfg_;
    Qty position_{0};
    std::uint64_t orders_{0};
    std::uint64_t rejects_{0};
};

}  // namespace llt
