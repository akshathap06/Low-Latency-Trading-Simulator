// ring_bench: micro-benchmark of a single SpscRing hop between two cores.
//
// 1. Throughput: producer pushes N cache-line-sized messages as fast as it can.
// 2. Hop latency: ping-pong over two rings; each round trip is two hops, so
//    one-way hop latency = RTT / 2. Ping-pong measures pure hand-off latency
//    (no queueing), which is the number that matters for the ring itself.
//
//   ./ring_bench --pin                 # producer on CPU 0, consumer on CPU 1
//   ./ring_bench --pin --peer 2        # choose the consumer CPU (e.g. another physical core)

#include <cstdio>
#include <string>
#include <thread>

#include "common.hpp"
#include "llt/core/clock.hpp"
#include "llt/core/cpu.hpp"
#include "llt/core/histogram.hpp"
#include "llt/core/spsc_ring.hpp"
#include "llt/market/types.hpp"

namespace {

using llt::MarketEvent;
using llt::SpscRing;

double run_throughput(std::uint64_t n, std::size_t cap, bool pin, int peer) {
    SpscRing<MarketEvent> ring(cap);
    std::atomic<bool> go{false};
    std::thread consumer([&] {
        if (pin) llt::pin_current_thread(peer);
        while (!go.load(std::memory_order_acquire)) llt::cpu_relax();
        MarketEvent ev;
        std::uint64_t expected = 1;
        while (expected <= n) {
            if (ring.try_pop(ev)) {
                if (ev.seq != expected) std::abort();
                ++expected;
            } else {
                llt::cpu_relax();
            }
        }
    });
    if (pin) llt::pin_current_thread(0);
    MarketEvent ev{};
    const auto t0 = llt::steady_ns();
    go.store(true, std::memory_order_release);
    for (std::uint64_t i = 1; i <= n; ++i) {
        ev.seq = i;
        while (!ring.try_push(ev)) llt::cpu_relax();
    }
    consumer.join();
    const auto t1 = llt::steady_ns();
    return static_cast<double>(n) * 1e9 / static_cast<double>(t1 - t0);
}

llt::LatencyHistogram run_pingpong(std::uint64_t rounds, bool pin, int peer, const llt::TickClock& clock) {
    SpscRing<std::uint64_t> ping(64), pong(64);
    std::thread echo([&] {
        if (pin) llt::pin_current_thread(peer);
        std::uint64_t v;
        for (std::uint64_t i = 0; i < rounds; ++i) {
            while (!ping.try_pop(v)) llt::cpu_relax();
            while (!pong.try_push(v)) llt::cpu_relax();
        }
    });
    if (pin) llt::pin_current_thread(0);
    llt::LatencyHistogram hop;
    std::uint64_t v;
    const std::uint64_t warm = rounds / 10;
    for (std::uint64_t i = 0; i < rounds; ++i) {
        const llt::Ticks t0 = llt::read_ticks();
        while (!ping.try_push(i)) llt::cpu_relax();
        while (!pong.try_pop(v)) llt::cpu_relax();
        const llt::Ticks t1 = llt::read_ticks();
        if (i >= warm) hop.record(clock.to_ns(t1 - t0) / 2);
    }
    echo.join();
    return hop;
}

}  // namespace

int main(int argc, char** argv) {
    const app::Args args(argc, argv);
    const bool pin = args.has("--pin");
    const auto n = static_cast<std::uint64_t>(args.number("--events", 20e6));
    const auto rounds = static_cast<std::uint64_t>(args.number("--rounds", 2e6));
    const auto cap = static_cast<std::size_t>(args.number("--ring", 4096));
    const int peer = static_cast<int>(args.number("--peer", 1));
    const auto clock = llt::TickClock::calibrate();

    std::printf("ring_bench | 64-byte messages | ring %zu | pin %s | %u hw threads\n", cap,
                pin ? ("cpu 0 -> cpu " + std::to_string(peer)).c_str() : "off", llt::hardware_threads());

    double best = 0;
    for (int i = 0; i < 3; ++i) best = std::max(best, run_throughput(n, cap, pin, peer));
    std::printf("  throughput   %s msgs/s (best of 3, %s msgs each)\n", app::human_rate(best).c_str(),
                app::human_rate(static_cast<double>(n)).c_str());

    const auto hop = run_pingpong(rounds, pin, peer, clock);
    std::printf("  hop latency  p50 %s | p90 %s | p99 %s | p99.9 %s  (one-way, ping-pong RTT/2)\n",
                app::human_ns(static_cast<double>(hop.percentile(0.5))).c_str(),
                app::human_ns(static_cast<double>(hop.percentile(0.9))).c_str(),
                app::human_ns(static_cast<double>(hop.percentile(0.99))).c_str(),
                app::human_ns(static_cast<double>(hop.percentile(0.999))).c_str());

    if (const char* path = args.value("--json")) {
        if (std::FILE* f = std::fopen(path, "w")) {
            std::fprintf(f,
                         "{\"ring_capacity\": %zu, \"pinned\": %s, \"peer_cpu\": %d, \"throughput\": %.1f, "
                         "\"hop_ns\": {\"p50\": %llu, \"p90\": %llu, \"p99\": %llu, \"p999\": %llu}}\n",
                         cap, pin ? "true" : "false", peer, best, (unsigned long long)hop.percentile(0.5),
                         (unsigned long long)hop.percentile(0.9), (unsigned long long)hop.percentile(0.99),
                         (unsigned long long)hop.percentile(0.999));
            std::fclose(f);
        }
    }
    return 0;
}
