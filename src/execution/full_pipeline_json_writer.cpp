#include "execution/full_pipeline_json_writer.hpp"

#include <fstream>

void write_full_pipeline_result_json(
    const FullPipelineResult &result,
    const std::string &filename)
{
    std::ofstream out(filename);

    out << "{\n";
    out << "  \"config\": {\n";
    out << "    \"num_events\": " << result.input_num_events << ",\n";
    out << "    \"short_window\": " << result.input_short_window << ",\n";
    out << "    \"long_window\": " << result.input_long_window << ",\n";
    out << "    \"threshold\": " << result.input_threshold << ",\n";
    out << "    \"fill_qty\": " << result.input_fill_qty << "\n";
    out << "  },\n";

    out << "  \"summary\": {\n";
    out << "    \"total_events\": " << result.total_events << ",\n";
    out << "    \"buy_signals\": " << result.buy_signals << ",\n";
    out << "    \"sell_signals\": " << result.sell_signals << ",\n";
    out << "    \"hold_signals\": " << result.hold_signals << ",\n";
    out << "    \"final_position\": " << result.final_position << ",\n";
    out << "    \"final_realized_pnl\": " << result.final_realized_pnl << ",\n";
    out << "    \"final_unrealized_pnl\": " << result.final_unrealized_pnl << ",\n";
    out << "    \"final_total_pnl\": " << result.final_total_pnl << ",\n";
    out << "    \"final_mark_price\": " << result.final_mark_price << ",\n";
    out << "    \"total_runtime_ns\": " << result.total_runtime_ns << ",\n";
    out << "    \"total_runtime_s\": " << result.total_runtime_s << "\n";
    out << "  }\n";
    out << "}\n";
}