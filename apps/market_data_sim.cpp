#include <cstdlib>
#include <iostream>

#include "market/feed_generator.hpp"
#include "market/json_writer.hpp"
#include "market/latency_stats.hpp"
#include "market/market_simulator.hpp"
#include "market/simulation_config.hpp"

int main(int argc, char *argv[])
{
    SimulationConfig config{};

    if (argc >= 2)
    {
        config.num_events = std::atoi(argv[1]);
    }

    if (argc >= 3)
    {
        config.symbol = make_symbol(argv[2]);
    }

    if (argc >= 4)
    {
        config.start_price = std::atof(argv[3]);
    }

    if (argc >= 5)
    {
        config.spread = std::atof(argv[4]);
    }

    if (argc >= 6)
    {
        config.queue_capacity = static_cast<std::size_t>(std::strtoull(argv[5], nullptr, 10));
    }

    SimulationResult result = run_market_data_sim(config);

    if (result.sequence_error)
    {
        std::cout << "Sequence error: expected " << result.expected_seq_on_error
                  << " but got " << result.actual_seq_on_error << '\n';
        return 1;
    }

    std::cout << "Processed events: " << result.events_processed << '\n';
    std::cout << "Min latency (ns): " << result.min_latency_ns << '\n';
    std::cout << "Max latency (ns): " << result.max_latency_ns << '\n';
    std::cout << "Avg latency (ns): " << result.avg_latency_ns << '\n';
    std::cout << "P50 latency (ns): " << result.p50_latency_ns << '\n';
    std::cout << "P95 latency (ns): " << result.p95_latency_ns << '\n';
    std::cout << "P99 latency (ns): " << result.p99_latency_ns << '\n';
    std::cout << "Total runtime (ns): " << result.total_runtime_ns << '\n';
    std::cout << "Total runtime (s): " << result.total_runtime_s << '\n';
    std::cout << "Throughput (events/sec): " << result.throughput_events_per_sec << '\n';

    std::cout << "Histogram bins:\n";
    for (const HistogramBin &bin : result.histogram_bins)
    {
        std::cout << "[" << bin.lower_bound_ns << ", " << bin.upper_bound_ns
                  << "] -> " << bin.count << '\n';
    }

    write_simulation_result_json(result, "single_run_result.json");
    std::cout << "Wrote single_run_result.json\n";

    return 0;
}