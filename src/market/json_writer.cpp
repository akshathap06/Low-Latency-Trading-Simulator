#include "market/json_writer.hpp"

#include <fstream>
#include <string>

namespace
{
    std::string symbol_to_string(const std::array<char, 8> &symbol)
    {
        std::string result;

        for (char c : symbol)
        {
            if (c == '\0')
            {
                break;
            }
            result.push_back(c);
        }

        return result;
    }
}

void write_simulation_result_json(
    const SimulationResult &result,
    const std::string &filename)
{
    std::ofstream out(filename);

    out << "{\n";
    out << "  \"config\": {\n";
    out << "    \"num_events\": " << result.input_num_events << ",\n";
    out << "    \"symbol\": \"" << symbol_to_string(result.input_symbol) << "\",\n";
    out << "    \"start_price\": " << result.input_start_price << ",\n";
    out << "    \"spread\": " << result.input_spread << ",\n";
    out << "    \"queue_capacity\": " << result.input_queue_capacity << "\n";
    out << "  },\n";

    out << "  \"summary\": {\n";
    out << "    \"events_processed\": " << result.events_processed << ",\n";
    out << "    \"min_latency_ns\": " << result.min_latency_ns << ",\n";
    out << "    \"max_latency_ns\": " << result.max_latency_ns << ",\n";
    out << "    \"avg_latency_ns\": " << result.avg_latency_ns << ",\n";
    out << "    \"p50_latency_ns\": " << result.p50_latency_ns << ",\n";
    out << "    \"p95_latency_ns\": " << result.p95_latency_ns << ",\n";
    out << "    \"p99_latency_ns\": " << result.p99_latency_ns << ",\n";
    out << "    \"total_runtime_ns\": " << result.total_runtime_ns << ",\n";
    out << "    \"total_runtime_s\": " << result.total_runtime_s << ",\n";
    out << "    \"throughput_events_per_sec\": " << result.throughput_events_per_sec << "\n";
    out << "  },\n";

    out << "  \"sequence_error\": {\n";
    out << "    \"has_error\": " << (result.sequence_error ? "true" : "false") << ",\n";
    out << "    \"expected_seq\": " << result.expected_seq_on_error << ",\n";
    out << "    \"actual_seq\": " << result.actual_seq_on_error << "\n";
    out << "  },\n";

    out << "  \"histogram_bins\": [\n";
    for (std::size_t i = 0; i < result.histogram_bins.size(); ++i)
    {
        const HistogramBin &bin = result.histogram_bins[i];

        out << "    {\n";
        out << "      \"lower_bound_ns\": " << bin.lower_bound_ns << ",\n";
        out << "      \"upper_bound_ns\": " << bin.upper_bound_ns << ",\n";
        out << "      \"count\": " << bin.count << "\n";
        out << "    }";

        if (i + 1 < result.histogram_bins.size())
        {
            out << ",";
        }
        out << "\n";
    }
    out << "  ]\n";
    out << "}\n";
}

void write_heatmap_result_json(
    const HeatmapResult &result,
    const std::string &filename)
{
    std::ofstream out(filename);

    out << "{\n";
    out << "  \"cells\": [\n";

    for (std::size_t i = 0; i < result.cells.size(); ++i)
    {
        const HeatmapCell &cell = result.cells[i];

        out << "    {\n";
        out << "      \"num_events\": " << cell.num_events << ",\n";
        out << "      \"queue_capacity\": " << cell.queue_capacity << ",\n";
        out << "      \"avg_latency_ns\": " << cell.avg_latency_ns << ",\n";
        out << "      \"throughput_events_per_sec\": " << cell.throughput_events_per_sec << "\n";
        out << "    }";

        if (i + 1 < result.cells.size())
        {
            out << ",";
        }
        out << "\n";
    }

    out << "  ]\n";
    out << "}\n";
}