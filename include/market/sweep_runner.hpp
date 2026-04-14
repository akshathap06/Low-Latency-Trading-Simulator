#ifndef SWEEP_RUNNER_HPP
#define SWEEP_RUNNER_HPP

#include <vector>
#include "market/heatmap_result.hpp"

HeatmapResult run_capacity_event_sweep(
    const std::vector<int> &event_counts,
    const std::vector<std::size_t> &queue_capacities);

#endif