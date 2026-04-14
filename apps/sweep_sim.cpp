#include <fstream>
#include <iostream>
#include <vector>

#include "market/json_writer.hpp"
#include "market/sweep_runner.hpp"

int main()
{
    std::vector<int> event_counts = {10000, 25000, 50000, 100000, 200000};
    std::vector<std::size_t> queue_capacities = {256, 512, 1024, 2048, 4096};

    HeatmapResult result = run_capacity_event_sweep(event_counts, queue_capacities);

    std::ofstream out("heatmap_results.csv");
    out << "num_events,queue_capacity,avg_latency_ns,throughput_events_per_sec\n";

    for (const HeatmapCell &cell : result.cells)
    {
        out << cell.num_events << ","
            << cell.queue_capacity << ","
            << cell.avg_latency_ns << ","
            << cell.throughput_events_per_sec << "\n";
    }

    out.close();

    write_heatmap_result_json(result, "heatmap_results.json");

    std::cout << "Wrote heatmap_results.csv\n";
    std::cout << "Wrote heatmap_results.json\n";
    return 0;
}