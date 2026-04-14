#ifndef HEATMAP_RESULT_HPP
#define HEATMAP_RESULT_HPP

#include <vector>

struct HeatmapCell
{
    int num_events = 0;
    std::size_t queue_capacity = 0;
    double avg_latency_ns = 0.0;
    double throughput_events_per_sec = 0.0;
};

struct HeatmapResult
{
    std::vector<HeatmapCell> cells;
};

#endif