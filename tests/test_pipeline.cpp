// End-to-end: the threaded pipeline must produce *exactly* the same trading
// results as the single-threaded reference run. Any lost, duplicated, reordered
// or torn message would change the P&L, so this is a strong check that the
// lock-free hand-offs are correct.
#include "check.hpp"
#include "llt/engine/pipeline.hpp"

using namespace llt;

static PipelineConfig config(std::uint64_t events, std::size_t ring) {
    PipelineConfig c;
    c.events = events;
    c.ring_capacity = ring;
    return c;
}

static PipelineStats run_cooperative(const PipelineConfig& c) {
    Pipeline<> p(c, TickClock(1.0));
    while (p.step_all()) {}
    return p.stats();
}

static void cooperative_run_books_every_event() {
    const auto s = run_cooperative(config(100'000, 64));
    CHECK_EQ(s.events, 100'000u);
    CHECK_EQ(s.sequence_errors, 0u);
    CHECK(s.buy_signals > 0);
    CHECK(s.sell_signals > 0);
}

static void deterministic_for_a_seed() {
    const auto a = run_cooperative(config(200'000, 256));
    const auto b = run_cooperative(config(200'000, 256));
    CHECK_EQ(a.realized_usd, b.realized_usd);
    CHECK_EQ(a.orders, b.orders);
}

static void threaded_matches_single_threaded() {
    for (std::size_t ring : {2u, 64u, 4096u}) {
        const auto c = config(1'000'000, ring);
        const auto ref = run_cooperative(c);
        Pipeline<> p(c);
        const auto s = p.run_threaded();
        CHECK_EQ(s.events, c.events);
        CHECK_EQ(s.sequence_errors, 0u);
        CHECK_EQ(s.buy_signals, ref.buy_signals);
        CHECK_EQ(s.sell_signals, ref.sell_signals);
        CHECK_EQ(s.orders, ref.orders);
        CHECK_EQ(s.final_position, ref.final_position);
        CHECK_EQ(s.realized_usd, ref.realized_usd);
        CHECK_EQ(s.max_drawdown_usd, ref.max_drawdown_usd);
        CHECK_EQ(s.e2e.count(), c.events);
    }
}

static void paced_run_hits_target_rate() {
    auto c = config(200'000, 4096);
    c.rate = 1e6;
    Pipeline<> p(c);
    const auto s = p.run_threaded();
    CHECK_EQ(s.events, c.events);
    // Paced at 1M/s the run must never go faster than the schedule (~200 ms).
    // (No lower bound: sanitizer builds legitimately run far slower.)
    CHECK(s.throughput < 1.02e6);
    CHECK(s.elapsed_ns >= 195'000'000u);
}

int main() {
    std::puts("test_pipeline");
    RUN(cooperative_run_books_every_event);
    RUN(deterministic_for_a_seed);
    RUN(threaded_matches_single_threaded);
    RUN(paced_run_hits_target_rate);
    return test_summary();
}
