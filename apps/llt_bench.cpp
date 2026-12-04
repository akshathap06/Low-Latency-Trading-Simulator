// llt_bench: run the full 4-stage pipeline once and report throughput,
// end-to-end latency percentiles and trading results.
//
//   ./llt_bench                         # 10M events, unthrottled
//   ./llt_bench --rate 5M --pin         # paced at 5M events/s, threads pinned
//   ./llt_bench --events 1M --json out.json

#include <cstdio>

#include "common.hpp"

int main(int argc, char** argv) {
    const app::Args args(argc, argv);
    if (args.has("--help") || args.has("-h")) {
        std::puts(
            "usage: llt_bench [--events N] [--rate EV_PER_SEC] [--ring CAP] [--pin] [--cpu FIRST]\n"
            "                 [--warmup N] [--fast W] [--slow W] [--threshold TICKS]\n"
            "                 [--qty Q] [--max-pos P] [--seed S] [--json FILE]\n"
            "numbers accept k/M/G suffixes (e.g. --events 10M --rate 5M)");
        return 0;
    }

    llt::PipelineConfig cfg;
    cfg.events = static_cast<std::uint64_t>(args.number("--events", 10e6));
    cfg.rate = args.number("--rate", 0);
    cfg.ring_capacity = static_cast<std::size_t>(args.number("--ring", 4096));
    cfg.pin_threads = args.has("--pin");
    cfg.first_cpu = static_cast<int>(args.number("--cpu", 0));
    cfg.warmup = static_cast<std::uint64_t>(
        args.number("--warmup", static_cast<double>(std::min<std::uint64_t>(cfg.events / 100, 100'000))));
    cfg.strategy.fast_window = static_cast<std::size_t>(args.number("--fast", 20));
    cfg.strategy.slow_window = static_cast<std::size_t>(args.number("--slow", 100));
    cfg.strategy.threshold_ticks = args.number("--threshold", 1.0);
    cfg.execution.order_qty = static_cast<llt::Qty>(args.number("--qty", 100));
    cfg.execution.max_position = static_cast<llt::Qty>(args.number("--max-pos", 500));
    cfg.feed.seed = static_cast<std::uint64_t>(args.number("--seed", 42));

    std::printf("llt_bench | %s events | rate %s | ring %zu | pin %s | %u hw threads\n",
                app::human_rate(static_cast<double>(cfg.events)).c_str(),
                cfg.rate > 0 ? (app::human_rate(cfg.rate) + "/s").c_str() : "unthrottled", cfg.ring_capacity,
                cfg.pin_threads ? "on" : "off", llt::hardware_threads());

    llt::Pipeline<> pipeline(cfg);
    const llt::PipelineStats s = pipeline.run_threaded();
    const auto& h = s.e2e;

    std::printf("\n  pipeline   feed -> strategy -> risk/exec -> pnl  (4 threads, 3 SPSC rings)\n");
    std::printf("  events     %llu booked, %llu sequence errors\n", (unsigned long long)s.events,
                (unsigned long long)s.sequence_errors);
    std::printf("  elapsed    %.3f s\n", static_cast<double>(s.elapsed_ns) / 1e9);
    std::printf("  throughput %s events/s\n", app::human_rate(s.throughput).c_str());
    std::printf("\n  end-to-end latency (%llu samples, first %llu warm-up excluded)\n",
                (unsigned long long)h.count(), (unsigned long long)cfg.warmup);
    std::printf("    min   %10s\n", app::human_ns(static_cast<double>(h.min())).c_str());
    std::printf("    p50   %10s\n", app::human_ns(static_cast<double>(h.percentile(0.50))).c_str());
    std::printf("    p90   %10s\n", app::human_ns(static_cast<double>(h.percentile(0.90))).c_str());
    std::printf("    p99   %10s\n", app::human_ns(static_cast<double>(h.percentile(0.99))).c_str());
    std::printf("    p99.9 %10s\n", app::human_ns(static_cast<double>(h.percentile(0.999))).c_str());
    std::printf("    max   %10s\n", app::human_ns(static_cast<double>(h.max())).c_str());
    std::printf("\n  trading    %llu buy / %llu sell signals, %llu orders, %llu risk rejects\n",
                (unsigned long long)s.buy_signals, (unsigned long long)s.sell_signals,
                (unsigned long long)s.orders, (unsigned long long)s.risk_rejects);
    std::printf("  p&l        realized $%.2f | equity $%.2f | max drawdown $%.2f | position %d\n",
                s.realized_usd, s.equity_usd, s.max_drawdown_usd, s.final_position);

    if (const char* path = args.value("--json")) {
        if (std::FILE* f = std::fopen(path, "w")) {
            app::write_stats_json(f, cfg, s);
            std::fputc('\n', f);
            std::fclose(f);
            std::printf("\n  wrote %s\n", path);
        }
    }
    return s.sequence_errors == 0 && s.events == cfg.events ? 0 : 1;
}
