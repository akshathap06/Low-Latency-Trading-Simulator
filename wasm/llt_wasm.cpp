// WebAssembly bindings for the live browser demo (web/).
//
// Runs the *same* header-only engine as the native benchmarks, in cooperative
// single-thread mode (static hosts like GitHub Pages can't enable the
// cross-origin isolation that browser threads require). Events still flow
// feed -> ring -> strategy -> ring -> execution -> ring -> P&L.
//
// Build: scripts/build_wasm.sh

#include <cstdint>
#include <memory>

#include "llt/engine/pipeline.hpp"

namespace {

constexpr std::size_t kMaPending = 1024;  // > total ring capacity in flight
constexpr std::size_t kMaxPoints = 1 << 16;
constexpr int kFields = 7;  // mid, fast, slow, side, equity, position, fill_price

struct WebObserver {
    struct Ma {
        double mid, fast, slow;
    };
    Ma* pending = nullptr;      // keyed by seq % kMaPending
    double* points = nullptr;   // kMaxPoints * kFields
    std::size_t* count = nullptr;
    std::uint32_t stride = 1;   // record every Nth event

    void on_signal(const llt::MarketEvent& ev, const llt::Signal& s) noexcept {
        pending[ev.seq % kMaPending] = {static_cast<double>(ev.bid + ev.ask) / 2.0, s.fast_ma, s.slow_ma};
    }
    void on_booked(const llt::Fill& f, const llt::PnlTracker& pnl) noexcept {
        const bool traded = f.fill_qty != 0;
        // At low speed every fill gets its own point (so each trade is drawn);
        // at high speed points are sampled to keep the chart readable.
        const bool sampled = f.seq % stride == 0;
        if (!sampled && !(traded && stride <= 4)) return;
        if (*count >= kMaxPoints) return;
        const Ma& ma = pending[f.seq % kMaPending];
        double* p = points + *count * kFields;
        p[0] = ma.mid * llt::kTickSize;
        p[1] = ma.fast * llt::kTickSize;
        p[2] = ma.slow * llt::kTickSize;
        p[3] = traded && stride <= 4 ? (f.fill_qty > 0 ? 1.0 : -1.0) : 0.0;
        p[4] = pnl.equity_usd();
        p[5] = pnl.position();
        p[6] = static_cast<double>(f.fill_price) * llt::kTickSize;
        ++*count;
    }
};

WebObserver::Ma g_pending[kMaPending];
double g_points[kMaxPoints * kFields];
std::size_t g_count = 0;
std::unique_ptr<llt::Pipeline<WebObserver>> g_pipe;

}  // namespace

extern "C" {

// Start a fresh simulation.
__attribute__((export_name("llt_reset"))) void llt_reset(double seed, double fast, double slow, double threshold,
                                                          double qty, double max_pos, double stride) {
    llt::PipelineConfig cfg;
    cfg.events = UINT64_MAX / 2;  // open-ended; the page decides when to stop
    cfg.ring_capacity = 64;
    cfg.record_latency = false;
    cfg.feed.seed = static_cast<std::uint64_t>(seed);
    cfg.strategy.fast_window = static_cast<std::size_t>(fast);
    cfg.strategy.slow_window = static_cast<std::size_t>(slow);
    cfg.strategy.threshold_ticks = threshold;
    cfg.execution.order_qty = static_cast<llt::Qty>(qty);
    cfg.execution.max_position = static_cast<llt::Qty>(max_pos);
    WebObserver obs{g_pending, g_points, &g_count, static_cast<std::uint32_t>(stride < 1 ? 1 : stride)};
    g_count = 0;
    g_pipe = std::make_unique<llt::Pipeline<WebObserver>>(cfg, llt::TickClock(1.0), obs);
}

// Book `n` more events. Recorded chart points accumulate until llt_take_points().
__attribute__((export_name("llt_advance"))) void llt_advance(double n) {
    if (!g_pipe) return;
    const std::uint64_t target = g_pipe->booked() + static_cast<std::uint64_t>(n);
    while (g_pipe->booked() < target) g_pipe->step_all();
}

__attribute__((export_name("llt_points_ptr"))) double* llt_points_ptr() { return g_points; }
__attribute__((export_name("llt_points_count"))) double llt_points_count() { return static_cast<double>(g_count); }
__attribute__((export_name("llt_points_clear"))) void llt_points_clear() { g_count = 0; }
__attribute__((export_name("llt_set_stride"))) void llt_set_stride(double s) {
    if (g_pipe) g_pipe->observer().stride = static_cast<std::uint32_t>(s < 1 ? 1 : s);
}

// Stats: [booked, buys, sells, orders, rejects, realized, equity, max_dd, position]
__attribute__((export_name("llt_stat"))) double llt_stat(int which) {
    if (!g_pipe) return 0;
    const auto s = g_pipe->stats();
    switch (which) {
        case 0: return static_cast<double>(s.events);
        case 1: return static_cast<double>(s.buy_signals);
        case 2: return static_cast<double>(s.sell_signals);
        case 3: return static_cast<double>(s.orders);
        case 4: return static_cast<double>(s.risk_rejects);
        case 5: return s.realized_usd;
        case 6: return s.equity_usd;
        case 7: return s.max_drawdown_usd;
        case 8: return s.final_position;
        default: return 0;
    }
}

// Throughput probe: push `n` events through a fresh 4-stage pipeline with no
// observer. The page times this call with performance.now().
__attribute__((export_name("llt_benchmark"))) double llt_benchmark(double n) {
    llt::PipelineConfig cfg;
    cfg.events = static_cast<std::uint64_t>(n);
    cfg.ring_capacity = 1024;
    cfg.record_latency = false;  // browser clocks are coarse and cost a JS call
    llt::Pipeline<> p(cfg, llt::TickClock(1.0));
    while (p.step_all()) {}
    return static_cast<double>(p.stats().sequence_errors);
}

}  // extern "C"

// libc++abi on wasm32-wasi references these even with -fno-exceptions.
extern "C" void* __cxa_allocate_exception(unsigned long) { __builtin_trap(); }
extern "C" void __cxa_throw(void*, void*, void (*)(void*)) { __builtin_trap(); }
