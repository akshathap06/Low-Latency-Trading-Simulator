#ifndef TRADE_SIGNAL_HPP
#define TRADE_SIGNAL_HPP

#include <array>
#include <cstdint>

#include "core/types.hpp"

enum class SignalType : std::uint8_t
{
    Buy,
    Sell,
    Hold
};

struct TradeSignal
{
    SequenceId source_seq = 0;
    TimestampNs signal_ts_ns = 0;
    std::array<char, 8> symbol{};

    SignalType type = SignalType::Hold;

    double reference_price = 0.0;
    double short_moving_avg = 0.0;
    double long_moving_avg = 0.0;
};

#endif