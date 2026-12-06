#pragma once
// Wire types passed between pipeline stages.
//
// Every message is trivially copyable and padded to exactly one 64-byte cache
// line, so a ring slot never straddles two lines and adjacent slots being
// written/read by different cores never false-share.
// Prices are integer ticks (1 tick = $0.01), as on real venues: no floating-point
// rounding in fills or realized P&L.

#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "llt/core/clock.hpp"
#include "llt/core/cpu.hpp"

namespace llt {

using Price = std::int64_t;  // ticks of $0.01
using Qty = std::int32_t;
using Symbol = std::array<char, 8>;

inline constexpr double kTickSize = 0.01;

constexpr Symbol make_symbol(std::string_view s) noexcept {
    Symbol out{};
    for (std::size_t i = 0; i < out.size() - 1 && i < s.size(); ++i) out[i] = s[i];
    return out;
}

enum class Side : std::int8_t { None = 0, Buy = 1, Sell = -1 };

// Stage 1 -> 2: normalized top-of-book quote.
struct alignas(kCacheLine) MarketEvent {
    std::uint64_t seq;      // gap / reordering detection
    Ticks origin;           // when the event entered the system (latency start)
    Price bid;
    Price ask;
    Price last;
    Qty bid_size;
    Qty ask_size;
    Symbol symbol;
};

// Stage 2 -> 3: strategy decision for this tick.
struct alignas(kCacheLine) Signal {
    std::uint64_t seq;
    Ticks origin;
    Price bid;
    Price ask;
    double fast_ma;
    double slow_ma;
    Side side;
};

// Stage 3 -> 4: what the (simulated) venue did.
struct alignas(kCacheLine) Fill {
    std::uint64_t seq;
    Ticks origin;
    Price mark;        // mid price, used for mark-to-market
    Price fill_price;  // 0 when no fill
    Qty fill_qty;      // signed: +buy / -sell / 0 none
    Side requested;    // what the strategy asked for
    bool risk_rejected;
};

static_assert(sizeof(MarketEvent) == kCacheLine);
static_assert(sizeof(Signal) == kCacheLine);
static_assert(sizeof(Fill) == kCacheLine);

}  // namespace llt
