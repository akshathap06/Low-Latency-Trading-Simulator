#pragma once
// The four-stage pipeline:
//
//   [1 Feed / ingestion] --ring--> [2 Momentum strategy] --ring--> [3 Risk + execution] --ring--> [4 P&L]
//
// Each stage is written as a non-blocking `step()` that does at most one unit of
// work and reports whether it made progress. That one definition runs in two
// modes:
//   * run_threaded():   one thread per stage, optional core pinning, spin-then-
//                       yield back-off when idle. This is the benchmarked mode.
//   * step_all():       all four stages interleaved on the calling thread. Used by
//                       the WebAssembly demo (browsers on static hosts can't use
//                       threads) and by deterministic tests.
//
// Latency is end-to-end: from the event's origin timestamp (stamped in stage 1)
// to the moment stage 4 has booked it. In paced mode the origin is the event's
// *scheduled* send time, not the time the producer got around to sending it, so
// any stall is charged to latency instead of silently hidden (avoids the
// "coordinated omission" benchmarking error).

#include <algorithm>
#include <atomic>
#include <cstdint>
#include "llt/core/config.hpp"
#if LLT_HAS_THREADS
#include <thread>
#endif
#include <vector>

#include "llt/core/clock.hpp"
#include "llt/core/cpu.hpp"
#include "llt/core/histogram.hpp"
#include "llt/core/spsc_ring.hpp"
#include "llt/execution/execution_engine.hpp"
#include "llt/market/feed_generator.hpp"
#include "llt/market/types.hpp"
#include "llt/pnl/pnl_tracker.hpp"
#include "llt/strategy/momentum_strategy.hpp"

namespace llt {

struct PipelineConfig {
    std::uint64_t events = 10'000'000;
    std::size_t ring_capacity = 4096;  // per ring, rounded up to a power of two
    double rate = 0.0;                 // target events/sec; 0 = as fast as possible
    std::uint64_t warmup = 0;          // first N events excluded from latency stats
    bool pin_threads = false;
    int first_cpu = 0;
    std::uint32_t spin_limit = 256;    // idle spins before yielding
    bool record_latency = true;        // false: skip timestamps (WebAssembly demo)
    FeedConfig feed{};
    StrategyConfig strategy{};
    ExecutionConfig execution{};
};

struct PipelineStats {
    std::uint64_t events = 0;
    std::uint64_t elapsed_ns = 0;
    double throughput = 0.0;  // events/sec
    LatencyHistogram e2e{};   // ns, origin -> booked in P&L
    std::uint64_t buy_signals = 0;
    std::uint64_t sell_signals = 0;
    std::uint64_t orders = 0;
    std::uint64_t risk_rejects = 0;
    std::uint64_t sequence_errors = 0;
    Qty final_position = 0;
    double realized_usd = 0.0;
    double unrealized_usd = 0.0;
    double equity_usd = 0.0;
    double max_drawdown_usd = 0.0;
    bool pinned = false;
};

struct NullObserver {
    void on_signal(const MarketEvent&, const Signal&) noexcept {}
    void on_booked(const Fill&, const PnlTracker&) noexcept {}
};

template <typename Observer = NullObserver>
class Pipeline {
public:
    explicit Pipeline(const PipelineConfig& cfg, TickClock clock = TickClock::calibrate(),
                      Observer observer = {})
        : cfg_(cfg),
          clock_(clock),
          obs_(observer),
          md_ring_(cfg.ring_capacity),
          sig_ring_(cfg.ring_capacity),
          fill_ring_(cfg.ring_capacity),
          feed_(cfg.feed),
          strategy_(cfg.strategy),
          execution_(cfg.execution) {
        period_ticks_ = cfg_.rate > 0.0 ? clock_.ticks_per_ns() * 1e9 / cfg_.rate : 0.0;
    }

#if LLT_HAS_THREADS
    // ---- threaded (benchmark) mode -----------------------------------------
    PipelineStats run_threaded() {
        std::atomic<int> ready{0};
        std::atomic<bool> go{false};
        const unsigned cores = hardware_threads();
        std::atomic<bool> all_pinned{cfg_.pin_threads};

        auto stage = [&](int idx, auto&& step_fn, std::uint64_t& done_counter, bool spin_only) {
            return std::thread([&, idx, step_fn, spin_only] {
                if (cfg_.pin_threads &&
                    !pin_current_thread(static_cast<int>((cfg_.first_cpu + idx) % static_cast<int>(cores))))
                    all_pinned.store(false);
                ready.fetch_add(1);
                while (!go.load(std::memory_order_acquire)) cpu_relax();
                Backoff backoff(spin_only ? UINT32_MAX : cfg_.spin_limit);
                while (done_counter < cfg_.events) {
                    if ((this->*step_fn)()) backoff.reset();
                    else backoff.idle();
                }
            });
        };

        std::vector<std::thread> threads;
        // The paced feed must hit its schedule, so it never yields.
        threads.push_back(stage(0, &Pipeline::feed_step, fed_, cfg_.rate > 0.0));
        threads.push_back(stage(1, &Pipeline::strategy_step, strategized_, false));
        threads.push_back(stage(2, &Pipeline::execution_step, executed_, false));
        threads.push_back(stage(3, &Pipeline::pnl_step, booked_, false));

        while (ready.load() < 4) std::this_thread::yield();
        const Ticks t0 = steady_ns();
        start_ticks_ = read_ticks();
        go.store(true, std::memory_order_release);
        for (auto& t : threads) t.join();
        const Ticks t1 = steady_ns();

        PipelineStats s = stats();
        s.elapsed_ns = t1 - t0;
        s.throughput = static_cast<double>(s.events) * 1e9 / static_cast<double>(s.elapsed_ns);
        s.pinned = all_pinned.load();
        return s;
    }
#endif

    // ---- cooperative (single-thread) mode ----------------------------------
    // Runs one step of every stage. Returns false once all events are booked.
    bool step_all() {
        if (!started_) {
            started_ = true;
            start_ticks_ = read_ticks();
        }
        feed_step();
        strategy_step();
        execution_step();
        pnl_step();
        return booked_ < cfg_.events;
    }

    [[nodiscard]] PipelineStats stats() const {
        PipelineStats s;
        s.events = booked_;
        s.e2e = e2e_;
        s.buy_signals = buys_;
        s.sell_signals = sells_;
        s.orders = execution_.orders();
        s.risk_rejects = execution_.rejects();
        s.sequence_errors = seq_errors_;
        s.final_position = pnl_.position();
        s.realized_usd = pnl_.realized_usd();
        s.unrealized_usd = pnl_.unrealized_usd();
        s.equity_usd = pnl_.equity_usd();
        s.max_drawdown_usd = pnl_.max_drawdown_usd();
        return s;
    }

    [[nodiscard]] std::uint64_t booked() const noexcept { return booked_; }
    [[nodiscard]] const PnlTracker& pnl() const noexcept { return pnl_; }
    [[nodiscard]] const TickClock& clock() const noexcept { return clock_; }
    [[nodiscard]] Observer& observer() noexcept { return obs_; }

private:
    // Stage 1: generate (or, when paced, wait for the scheduled time) and publish.
    bool feed_step() noexcept {
        if (!md_pending_) {
            if (feed_.produced() == cfg_.events) return false;
            Ticks origin;
            if (period_ticks_ > 0.0) {
                const Ticks due = start_ticks_ + static_cast<Ticks>(
                                                     static_cast<double>(feed_.produced()) * period_ticks_);
                if (read_ticks() < due) return false;
                origin = due;  // scheduled time: stalls count against latency
            } else {
                origin = cfg_.record_latency ? read_ticks() : 0;
            }
            feed_.next(md_slot_, origin);
            md_pending_ = true;
        }
        if (!md_ring_.try_push(md_slot_)) return false;
        md_pending_ = false;
        ++fed_;
        return true;
    }

    // Stage 2: market event -> signal.
    bool strategy_step() noexcept {
        if (!sig_pending_) {
            MarketEvent ev;
            if (!md_ring_.try_pop(ev)) return false;
            sig_slot_ = strategy_.on_event(ev);
            if (sig_slot_.side == Side::Buy) ++buys_;
            else if (sig_slot_.side == Side::Sell) ++sells_;
            obs_.on_signal(ev, sig_slot_);
            sig_pending_ = true;
        }
        if (!sig_ring_.try_push(sig_slot_)) return false;
        sig_pending_ = false;
        ++strategized_;
        return true;
    }

    // Stage 3: signal -> risk check -> fill.
    bool execution_step() noexcept {
        if (!fill_pending_) {
            Signal s;
            if (!sig_ring_.try_pop(s)) return false;
            fill_slot_ = execution_.on_signal(s);
            fill_pending_ = true;
        }
        if (!fill_ring_.try_push(fill_slot_)) return false;
        fill_pending_ = false;
        ++executed_;
        return true;
    }

    // Stage 4: book the fill, mark to market, record end-to-end latency.
    bool pnl_step() noexcept {
        Fill f;
        if (!fill_ring_.try_pop(f)) return false;
        pnl_.on_fill(f);
        if (f.seq != booked_ + 1) ++seq_errors_;
        ++booked_;
        if (cfg_.record_latency && booked_ > cfg_.warmup) {
            const Ticks now = read_ticks();
            e2e_.record(clock_.to_ns(now > f.origin ? now - f.origin : 0));
        }
        obs_.on_booked(f, pnl_);
        return true;
    }

    PipelineConfig cfg_;
    TickClock clock_;
    Observer obs_;

    SpscRing<MarketEvent> md_ring_;
    SpscRing<Signal> sig_ring_;
    SpscRing<Fill> fill_ring_;

    // Each stage's private state is only touched by that stage's thread.
    // alignas keeps every stage's hot counters on its own cache line.
    alignas(kCacheLine) FeedGenerator feed_;
    MarketEvent md_slot_{};
    bool md_pending_{false};
    std::uint64_t fed_{0};
    Ticks start_ticks_{0};
    double period_ticks_{0.0};

    alignas(kCacheLine) MomentumStrategy strategy_;
    Signal sig_slot_{};
    bool sig_pending_{false};
    std::uint64_t strategized_{0};
    std::uint64_t buys_{0};
    std::uint64_t sells_{0};

    alignas(kCacheLine) ExecutionEngine execution_;
    Fill fill_slot_{};
    bool fill_pending_{false};
    std::uint64_t executed_{0};

    alignas(kCacheLine) PnlTracker pnl_;
    LatencyHistogram e2e_{};
    std::uint64_t booked_{0};
    std::uint64_t seq_errors_{0};

    bool started_{false};
};

}  // namespace llt
