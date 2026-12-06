#pragma once
// Shared helpers for the command-line apps: flag parsing, formatting, JSON output.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

#include "llt/engine/pipeline.hpp"

namespace app {

class Args {
public:
    Args(int argc, char** argv) : argc_(argc), argv_(argv) {}

    bool has(std::string_view flag) const {
        for (int i = 1; i < argc_; ++i)
            if (flag == argv_[i]) return true;
        return false;
    }
    const char* value(std::string_view flag) const {
        for (int i = 1; i + 1 < argc_; ++i)
            if (flag == argv_[i]) return argv_[i + 1];
        return nullptr;
    }
    // Accepts plain numbers and k/M/G suffixes: 10M, 5e6, 250k.
    double number(std::string_view flag, double fallback) const {
        const char* v = value(flag);
        return v ? parse_number(v) : fallback;
    }
    std::string str(std::string_view flag, std::string fallback) const {
        const char* v = value(flag);
        return v ? std::string(v) : fallback;
    }

    static double parse_number(const char* s) {
        char* end = nullptr;
        double x = std::strtod(s, &end);
        if (end && *end) {
            switch (*end) {
                case 'k': case 'K': x *= 1e3; break;
                case 'm': case 'M': x *= 1e6; break;
                case 'g': case 'G': x *= 1e9; break;
                default: break;
            }
        }
        return x;
    }

private:
    int argc_;
    char** argv_;
};

inline std::string human_rate(double per_sec) {
    char buf[32];
    if (per_sec >= 1e6) std::snprintf(buf, sizeof buf, "%.2fM", per_sec / 1e6);
    else if (per_sec >= 1e3) std::snprintf(buf, sizeof buf, "%.1fk", per_sec / 1e3);
    else std::snprintf(buf, sizeof buf, "%.0f", per_sec);
    return buf;
}

inline std::string human_ns(double ns) {
    char buf[32];
    if (ns >= 1e6) std::snprintf(buf, sizeof buf, "%.2f ms", ns / 1e6);
    else if (ns >= 1e3) std::snprintf(buf, sizeof buf, "%.2f us", ns / 1e3);
    else std::snprintf(buf, sizeof buf, "%.0f ns", ns);
    return buf;
}

inline void write_stats_json(std::FILE* f, const llt::PipelineConfig& c, const llt::PipelineStats& s,
                             const char* indent = "") {
    const auto& h = s.e2e;
    std::fprintf(f,
                 "%s{\"events\": %llu, \"ring_capacity\": %zu, \"target_rate\": %.0f, \"pinned\": %s, "
                 "\"elapsed_ns\": %llu, \"throughput\": %.1f, "
                 "\"latency_ns\": {\"min\": %llu, \"p50\": %llu, \"p90\": %llu, \"p99\": %llu, "
                 "\"p999\": %llu, \"max\": %llu, \"mean\": %.1f, \"samples\": %llu}, "
                 "\"signals\": {\"buy\": %llu, \"sell\": %llu}, \"orders\": %llu, \"risk_rejects\": %llu, "
                 "\"sequence_errors\": %llu, \"final_position\": %d, \"realized_usd\": %.2f, "
                 "\"equity_usd\": %.2f, \"max_drawdown_usd\": %.2f}",
                 indent, (unsigned long long)s.events, c.ring_capacity, c.rate, s.pinned ? "true" : "false",
                 (unsigned long long)s.elapsed_ns, s.throughput, (unsigned long long)h.min(),
                 (unsigned long long)h.percentile(0.50), (unsigned long long)h.percentile(0.90),
                 (unsigned long long)h.percentile(0.99), (unsigned long long)h.percentile(0.999),
                 (unsigned long long)h.max(), h.mean(), (unsigned long long)h.count(),
                 (unsigned long long)s.buy_signals, (unsigned long long)s.sell_signals,
                 (unsigned long long)s.orders, (unsigned long long)s.risk_rejects,
                 (unsigned long long)s.sequence_errors, s.final_position, s.realized_usd, s.equity_usd,
                 s.max_drawdown_usd);
}

}  // namespace app
