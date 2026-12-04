#include "check.hpp"
#include "llt/execution/execution_engine.hpp"
#include "llt/pnl/pnl_tracker.hpp"

using namespace llt;

static Fill fill(Price px, Qty qty, Price mark) {
    Fill f{};
    f.fill_price = px;
    f.fill_qty = qty;
    f.mark = mark;
    return f;
}

static void long_round_trip() {
    PnlTracker p;
    p.on_fill(fill(10'000, 100, 10'000));
    CHECK_EQ(p.position(), 100);
    p.on_fill(fill(0, 0, 10'050));  // mark only
    CHECK_NEAR(p.unrealized_usd(), 50.0, 1e-9);  // 50 ticks * 100 sh * $0.01
    p.on_fill(fill(10'050, -100, 10'050));
    CHECK_EQ(p.position(), 0);
    CHECK_NEAR(p.realized_usd(), 50.0, 1e-9);
    CHECK_NEAR(p.unrealized_usd(), 0.0, 1e-9);
}

static void short_round_trip() {
    PnlTracker p;
    p.on_fill(fill(10'000, -200, 10'000));
    p.on_fill(fill(9'900, 200, 9'900));
    CHECK_NEAR(p.realized_usd(), 200.0, 1e-9);  // 100 ticks * 200 sh
}

static void flip_long_to_short() {
    PnlTracker p;
    p.on_fill(fill(10'000, 100, 10'000));
    p.on_fill(fill(10'010, -200, 10'010));  // close 100 (+$10), open short 100 @ 10'010
    CHECK_EQ(p.position(), -100);
    CHECK_NEAR(p.realized_usd(), 10.0, 1e-9);
    CHECK_NEAR(p.avg_price(), 10'010.0, 1e-9);
    p.on_fill(fill(0, 0, 10'000));
    CHECK_NEAR(p.unrealized_usd(), 10.0, 1e-9);
}

static void average_cost_and_partial_close() {
    PnlTracker p;
    p.on_fill(fill(100, 100, 100));
    p.on_fill(fill(110, 100, 110));
    CHECK_NEAR(p.avg_price(), 105.0, 1e-9);
    p.on_fill(fill(120, -50, 120));
    CHECK_EQ(p.position(), 150);
    CHECK_NEAR(p.realized_usd(), 7.5, 1e-9);  // 50 * 15 ticks
}

static void drawdown_tracks_peak_to_trough() {
    PnlTracker p;
    p.on_fill(fill(1000, 100, 1000));
    p.on_fill(fill(0, 0, 1010));  // +$10 peak
    p.on_fill(fill(0, 0, 990));   // -$10 -> drawdown $20
    p.on_fill(fill(0, 0, 1005));
    CHECK_NEAR(p.max_drawdown_usd(), 20.0, 1e-9);
}

static Signal sig(Side side) {
    Signal s{};
    s.side = side;
    s.bid = 999;
    s.ask = 1001;
    return s;
}

static void execution_crosses_spread_and_flattens() {
    ExecutionEngine e({.order_qty = 100, .max_position = 500});
    Fill f = e.on_signal(sig(Side::Buy));
    CHECK_EQ(f.fill_qty, 100);
    CHECK_EQ(f.fill_price, 1001);  // lift the ask
    f = e.on_signal(sig(Side::Sell));
    CHECK_EQ(f.fill_qty, -200);    // flatten 100 + open 100 short
    CHECK_EQ(f.fill_price, 999);   // hit the bid
    CHECK_EQ(e.position(), -100);
    f = e.on_signal(sig(Side::None));
    CHECK_EQ(f.fill_qty, 0);
}

static void risk_limit_rejects_orders() {
    ExecutionEngine e({.order_qty = 100, .max_position = 250});
    CHECK_EQ(e.on_signal(sig(Side::Buy)).fill_qty, 100);
    CHECK_EQ(e.on_signal(sig(Side::Buy)).fill_qty, 100);
    const Fill f = e.on_signal(sig(Side::Buy));  // would be 300 > 250
    CHECK(f.risk_rejected);
    CHECK_EQ(f.fill_qty, 0);
    CHECK_EQ(e.position(), 200);
    CHECK_EQ(e.rejects(), 1u);
}

int main() {
    std::puts("test_pnl");
    RUN(long_round_trip);
    RUN(short_round_trip);
    RUN(flip_long_to_short);
    RUN(average_cost_and_partial_close);
    RUN(drawdown_tracks_peak_to_trough);
    RUN(execution_crosses_spread_and_flattens);
    RUN(risk_limit_rejects_orders);
    return test_summary();
}
