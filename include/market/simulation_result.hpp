#ifndef SIMULATION_RESULT_HPP
#define SIMULATION_RESULT_HPP

#include <array>
#include <vector>

#include "core/types.hpp"
#include "market/latency_stats.hpp"

struct SimulationResult
{
    int events_processed = 0;

    TimestampNs min_latency_ns = 0;
    TimestampNs max_latency_ns = 0;
    double avg_latency_ns = 0.0;

    double p50_latency_ns = 0.0;
    double p95_latency_ns = 0.0;
    double p99_latency_ns = 0.0;

    TimestampNs total_runtime_ns = 0;
    double total_runtime_s = 0.0;
    double throughput_events_per_sec = 0.0;

    bool sequence_error = false;
    SequenceId expected_seq_on_error = 0;
    SequenceId actual_seq_on_error = 0;

    int input_num_events = 0;
    double input_start_price = 0.0;
    double input_spread = 0.0;
    std::size_t input_queue_capacity = 0;
    std::array<char, 8> input_symbol{};

    std::vector<double> latency_samples_ns;
    std::vector<HistogramBin> histogram_bins;
};

#endif