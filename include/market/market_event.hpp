#ifndef MARKET_EVENT_HPP
#define MARKET_EVENT_HPP

#include <array>
#include <cstdint>
#include "core/types.hpp"

enum class EventType : std::uint8_t
{
    Quote,
    Trade
};

struct MarketEvent
{
    SequenceId seq; // this is the event number it lets us detect dropped or out of order messges as real market feeds care about the order of sequesnce numbers
    TimestampNs exchange_ts_ns;
    TimestampNs receive_ts_ns;
    TimestampNs processed_ts_ns;

    EventType type;

    std::array<char, 8> symbol;

    double bid_price;
    double ask_price;
    double last_price;

    std::uint32_t bid_size;
    std::uint32_t ask_size;
    std::uint32_t last_size;
};

#endif