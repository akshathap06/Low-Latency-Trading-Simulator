#include "check.hpp"
#include "llt/strategy/momentum_strategy.hpp"

using namespace llt;

static MarketEvent quote(std::uint64_t seq, Price px) {
    MarketEvent ev{};
    ev.seq = seq;
    ev.bid = px - 1;
    ev.ask = px + 1;
    ev.last = px;
    return ev;
}

static void rolling_mean_is_exact() {
    RollingMean m(3);
    m.push(10);
    CHECK(!m.ready());
    CHECK_NEAR(m.mean(), 10.0, 1e-12);
    m.push(20);
    m.push(30);
    CHECK(m.ready());
    CHECK_NEAR(m.mean(), 20.0, 1e-12);
    m.push(40);  // evicts 10
    CHECK_NEAR(m.mean(), 30.0, 1e-12);
}

static void no_signal_until_slow_window_full() {
    MomentumStrategy s({.fast_window = 2, .slow_window = 5, .threshold_ticks = 0.5});
    for (std::uint64_t i = 1; i <= 4; ++i) CHECK(s.on_event(quote(i, 100 + Price(i) * 10)).side == Side::None);
}

static void fires_once_per_cross() {
    MomentumStrategy s({.fast_window = 2, .slow_window = 5, .threshold_ticks = 0.5});
    std::uint64_t seq = 0;
    int buys = 0, sells = 0;
    auto feed = [&](Price px) {
        const Side side = s.on_event(quote(++seq, px)).side;
        buys += side == Side::Buy;
        sells += side == Side::Sell;
    };
    for (int i = 0; i < 5; ++i) feed(1000);        // flat, ready
    for (int i = 0; i < 20; ++i) feed(1000 + i * 5);  // rally: one buy
    CHECK_EQ(buys, 1);
    CHECK_EQ(sells, 0);
    for (int i = 0; i < 40; ++i) feed(1100 - i * 5);  // sell-off: one sell
    CHECK_EQ(buys, 1);
    CHECK_EQ(sells, 1);
}

static void signal_carries_origin_and_quote() {
    MomentumStrategy s;
    MarketEvent ev = quote(7, 500);
    ev.origin = 12345;
    const Signal sig = s.on_event(ev);
    CHECK_EQ(sig.seq, 7u);
    CHECK_EQ(sig.origin, 12345u);
    CHECK_EQ(sig.bid, 499);
    CHECK_EQ(sig.ask, 501);
}

int main() {
    std::puts("test_strategy");
    RUN(rolling_mean_is_exact);
    RUN(no_signal_until_slow_window_full);
    RUN(fires_once_per_cross);
    RUN(signal_carries_origin_and_quote);
    return test_summary();
}
