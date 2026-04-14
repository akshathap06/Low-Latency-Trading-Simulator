#ifndef EXECUTION_REPORT_HPP
#define EXECUTION_REPORT_HPP

#include <array>
#include <cstdint>

#include "core/types.hpp"
#include "strategy/trade_signal.hpp"

struct ExecutionReport
{
    SequenceId source_seq = 0;
    TimestampNs execution_ts_ns = 0;
    std::array<char, 8> symbol{};

    SignalType signal_type = SignalType::Hold;

    double fill_price = 0.0;
    int fill_qty = 0;

    int position_after_fill = 0;
    double realized_pnl = 0.0;
};

#endif