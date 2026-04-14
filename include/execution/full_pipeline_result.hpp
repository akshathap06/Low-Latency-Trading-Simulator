#ifndef FULL_PIPELINE_RESULT_HPP
#define FULL_PIPELINE_RESULT_HPP

#include "core/types.hpp"

struct FullPipelineResult
{
    int total_events = 0;

    int buy_signals = 0;
    int sell_signals = 0;
    int hold_signals = 0;

    int final_position = 0;

    double final_realized_pnl = 0.0;
    double final_unrealized_pnl = 0.0;
    double final_total_pnl = 0.0;
    double final_mark_price = 0.0;

    TimestampNs total_runtime_ns = 0;
    double total_runtime_s = 0.0;

    int input_num_events = 0;
    std::size_t input_short_window = 0;
    std::size_t input_long_window = 0;
    double input_threshold = 0.0;
    int input_fill_qty = 0;
};

#endif