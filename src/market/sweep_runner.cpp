#include "market/sweep_runner.hpp"

#include "market/feed_generator.hpp"
#include "market/market_simulator.hpp"
#include "market/simulation_config.hpp"

HeatmapResult run_capacity_event_sweep(
    const std::vector<int> &event_counts,
    const std::vector<std::size_t> &queue_capacities)
{
    HeatmapResult result{};

    for (int events : event_counts)
    {
        for (std::size_t capacity : queue_capacities)
        {
            SimulationConfig config{};
            config.num_events = events;
            config.symbol = make_symbol("AAPL");
            config.start_price = 100.0;
            config.price_increment = 0.01;
            config.spread = 0.02;
            config.queue_capacity = capacity;

            SimulationResult sim_result = run_market_data_sim(config);

            HeatmapCell cell{};
            cell.num_events = events;
            cell.queue_capacity = capacity;
            cell.avg_latency_ns = sim_result.avg_latency_ns;
            cell.throughput_events_per_sec = sim_result.throughput_events_per_sec;

            result.cells.push_back(cell);
        }
    }

    return result;
}