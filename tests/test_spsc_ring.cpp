// SpscRing: capacity rules, FIFO semantics, wrap-around, and concurrent
// ordering/integrity under two real threads.
#include <thread>

#include "check.hpp"
#include "llt/core/spsc_ring.hpp"
#include "llt/market/types.hpp"

using llt::SpscRing;

static void capacity_rounds_up_to_power_of_two() {
    CHECK_EQ(SpscRing<int>(0).capacity(), 2u);
    CHECK_EQ(SpscRing<int>(3).capacity(), 4u);
    CHECK_EQ(SpscRing<int>(1000).capacity(), 1024u);
    CHECK_EQ(SpscRing<int>(4096).capacity(), 4096u);
}

static void full_and_empty_are_exact() {
    SpscRing<int> r(8);
    int v = 0;
    CHECK(r.empty());
    CHECK(!r.try_pop(v));
    for (int i = 0; i < 8; ++i) CHECK(r.try_push(i));  // every slot usable
    CHECK(!r.try_push(99));                              // full
    CHECK_EQ(r.size(), 8u);
    for (int i = 0; i < 8; ++i) {
        CHECK(r.try_pop(v));
        CHECK_EQ(v, i);  // FIFO
    }
    CHECK(!r.try_pop(v));
    CHECK(r.empty());
}

static void wraps_around_many_times() {
    SpscRing<std::uint64_t> r(4);
    std::uint64_t v = 0, next_in = 0, next_out = 0;
    for (int round = 0; round < 100'000; ++round) {
        const int burst = 1 + round % 4;
        for (int i = 0; i < burst; ++i) CHECK(r.try_push(next_in++));
        for (int i = 0; i < burst; ++i) {
            CHECK(r.try_pop(v));
            if (v != next_out) { CHECK_EQ(v, next_out); return; }
            ++next_out;
        }
    }
    CHECK(r.empty());
}

// The headline correctness test: 1M cache-line-sized messages between two
// threads must arrive exactly once, in order, with intact payloads.
template <std::size_t Cap>
static void concurrent_ordering(std::uint64_t n) {
    SpscRing<llt::MarketEvent> r(Cap);
    std::thread producer([&] {
        llt::MarketEvent ev{};
        for (std::uint64_t i = 1; i <= n; ++i) {
            ev.seq = i;
            ev.bid = static_cast<llt::Price>(i * 3);
            ev.ask = static_cast<llt::Price>(i * 3 + 1);
            ev.last = static_cast<llt::Price>(i ^ 0x5a5a);
            while (!r.try_push(ev)) llt::cpu_relax();
        }
    });
    std::uint64_t expected = 1, bad_order = 0, bad_payload = 0;
    llt::MarketEvent ev;
    while (expected <= n) {
        if (!r.try_pop(ev)) { llt::cpu_relax(); continue; }
        if (ev.seq != expected) ++bad_order;
        if (ev.bid != static_cast<llt::Price>(ev.seq * 3) || ev.ask != ev.bid + 1 ||
            ev.last != static_cast<llt::Price>(ev.seq ^ 0x5a5a))
            ++bad_payload;
        expected = ev.seq + 1;
    }
    producer.join();
    CHECK_EQ(bad_order, 0u);
    CHECK_EQ(bad_payload, 0u);
    CHECK(r.empty());
}

static void one_million_messages_in_order() { concurrent_ordering<1024>(1'000'000); }
static void tiny_ring_maximum_contention() { concurrent_ordering<2>(1'000'000); }

int main() {
    std::puts("test_spsc_ring");
    RUN(capacity_rounds_up_to_power_of_two);
    RUN(full_and_empty_are_exact);
    RUN(wraps_around_many_times);
    RUN(one_million_messages_in_order);
    RUN(tiny_ring_maximum_contention);
    return test_summary();
}
