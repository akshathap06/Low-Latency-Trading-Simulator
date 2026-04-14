#include "market/market_simulator.hpp"

#include <limits>
#include <thread>
#include <vector>

#include "core/clock.hpp"
#include "core/spsc_ring.hpp"
#include "market/latency_stats.hpp"
#include "market/market_event.hpp"

SimulationResult run_market_data_sim(const SimulationConfig &config)
{
    SPSCRing<MarketEvent> ring(config.queue_capacity);
    SimulationResult result{};

    TimestampNs sim_start_ns = now_ns();

    std::thread producer([&ring, &config]()
                         {
        double price = config.start_price;

        for (SequenceId seq = 1; seq <= static_cast<SequenceId>(config.num_events); ++seq)
        {
            MarketEvent event{};
            event.seq = seq;
            event.exchange_ts_ns = now_ns();
            event.receive_ts_ns = now_ns();
            event.processed_ts_ns = 0;
            event.type = EventType::Quote;
            event.symbol = config.symbol;

            event.bid_price = price;
            event.ask_price = price + config.spread;
            event.last_price = price + (config.spread / 2.0);

            event.bid_size = config.bid_size;
            event.ask_size = config.ask_size;
            event.last_size = config.last_size;

            while (!ring.push(event))
            {
            }

            price += config.price_increment;
        } });

    std::thread consumer([&ring, &config, &result]()
                         {
        SequenceId expected_seq = 1;
        MarketEvent event{};

        TimestampNs min_latency_ns = std::numeric_limits<TimestampNs>::max();
        TimestampNs max_latency_ns = 0;
        TimestampNs total_latency_ns = 0;

        std::vector<double> latency_samples;
        latency_samples.reserve(static_cast<std::size_t>(config.num_events));

        while (expected_seq <= static_cast<SequenceId>(config.num_events))
        {
            if (ring.pop(event))
            {
                event.processed_ts_ns = now_ns();

                if (event.seq != expected_seq)
                {
                    result.sequence_error = true;
                    result.expected_seq_on_error = expected_seq;
                    result.actual_seq_on_error = event.seq;
                    return;
                }

                TimestampNs latency_ns = event.processed_ts_ns - event.receive_ts_ns;

                if (latency_ns < min_latency_ns)
                {
                    min_latency_ns = latency_ns;
                }

                if (latency_ns > max_latency_ns)
                {
                    max_latency_ns = latency_ns;
                }

                total_latency_ns += latency_ns;
                latency_samples.push_back(static_cast<double>(latency_ns));

                ++expected_seq;
            }
        }

        result.events_processed = config.num_events;
        result.min_latency_ns = min_latency_ns;
        result.max_latency_ns = max_latency_ns;
        result.avg_latency_ns =
            static_cast<double>(total_latency_ns) / static_cast<double>(config.num_events);

        result.latency_samples_ns = latency_samples;
        result.p50_latency_ns = compute_percentile(result.latency_samples_ns, 0.50);
        result.p95_latency_ns = compute_percentile(result.latency_samples_ns, 0.95);
        result.p99_latency_ns = compute_percentile(result.latency_samples_ns, 0.99);
        result.histogram_bins = build_histogram(result.latency_samples_ns, 20); });

    producer.join();
    consumer.join();

    TimestampNs sim_end_ns = now_ns();
    result.total_runtime_ns = sim_end_ns - sim_start_ns;
    result.total_runtime_s = static_cast<double>(result.total_runtime_ns) / 1'000'000'000.0;
    result.throughput_events_per_sec =
        static_cast<double>(config.num_events) / result.total_runtime_s;

    result.input_num_events = config.num_events;
    result.input_start_price = config.start_price;
    result.input_spread = config.spread;
    result.input_queue_capacity = config.queue_capacity;
    result.input_symbol = config.symbol;

    return result;
}