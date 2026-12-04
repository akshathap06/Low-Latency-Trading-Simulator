// llt_sweep: benchmark the full pipeline across 32 workload configurations
//   4 ring capacities x 4 offered loads x {unpinned, pinned}
// and write every result to JSON + CSV for plotting (scripts/plot_results.py).
//
//   ./llt_sweep --events 2M --out results/sweep

#include <cstdio>
#include <string>
#include <vector>

#include "common.hpp"

int main(int argc, char** argv) {
    const app::Args args(argc, argv);
    const auto events = static_cast<std::uint64_t>(args.number("--events", 2e6));
    const std::string out = args.str("--out", "sweep");

    const std::vector<std::size_t> capacities = {64, 512, 4096, 32768};
    const std::vector<double> rates = {1e6, 2e6, 5e6, 0.0};  // 0 = unthrottled
    const std::vector<bool> pins = {false, true};

    const auto clock = llt::TickClock::calibrate();
    std::vector<std::pair<llt::PipelineConfig, llt::PipelineStats>> rows;

    std::printf("llt_sweep | %zu configs x %s events | %u hw threads\n",
                capacities.size() * rates.size() * pins.size(), app::human_rate(static_cast<double>(events)).c_str(),
                llt::hardware_threads());
    std::printf("%5s %8s %12s %4s | %12s %10s %10s %10s\n", "#", "ring", "offered", "pin", "throughput", "p50",
                "p99", "p99.9");

    int idx = 0;
    for (bool pin : pins)
        for (double rate : rates)
            for (std::size_t cap : capacities) {
                llt::PipelineConfig cfg;
                cfg.events = events;
                cfg.ring_capacity = cap;
                cfg.rate = rate;
                cfg.pin_threads = pin;
                cfg.warmup = std::min<std::uint64_t>(events / 100, 100'000);
                llt::Pipeline<> p(cfg, clock);
                const auto s = p.run_threaded();
                rows.emplace_back(cfg, s);
                std::printf("%5d %8zu %12s %4s | %10s/s %10s %10s %10s\n", ++idx, cap,
                            rate > 0 ? (app::human_rate(rate) + "/s").c_str() : "max", pin ? "yes" : "no",
                            app::human_rate(s.throughput).c_str(),
                            app::human_ns(static_cast<double>(s.e2e.percentile(0.5))).c_str(),
                            app::human_ns(static_cast<double>(s.e2e.percentile(0.99))).c_str(),
                            app::human_ns(static_cast<double>(s.e2e.percentile(0.999))).c_str());
                std::fflush(stdout);
            }

    if (std::FILE* f = std::fopen((out + ".json").c_str(), "w")) {
        std::fprintf(f, "{\"hardware_threads\": %u, \"events_per_config\": %llu, \"results\": [\n",
                     llt::hardware_threads(), (unsigned long long)events);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            app::write_stats_json(f, rows[i].first, rows[i].second, "  ");
            std::fputs(i + 1 < rows.size() ? ",\n" : "\n", f);
        }
        std::fputs("]}\n", f);
        std::fclose(f);
    }
    if (std::FILE* f = std::fopen((out + ".csv").c_str(), "w")) {
        std::fputs("ring_capacity,target_rate,pinned,throughput,p50_ns,p90_ns,p99_ns,p999_ns,max_ns\n", f);
        for (const auto& [c, s] : rows)
            std::fprintf(f, "%zu,%.0f,%d,%.1f,%llu,%llu,%llu,%llu,%llu\n", c.ring_capacity, c.rate,
                         s.pinned ? 1 : 0, s.throughput, (unsigned long long)s.e2e.percentile(0.5),
                         (unsigned long long)s.e2e.percentile(0.9), (unsigned long long)s.e2e.percentile(0.99),
                         (unsigned long long)s.e2e.percentile(0.999), (unsigned long long)s.e2e.max());
        std::fclose(f);
    }
    std::printf("wrote %s.json and %s.csv\n", out.c_str(), out.c_str());
    return 0;
}
