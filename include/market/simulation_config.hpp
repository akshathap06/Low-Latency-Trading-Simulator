#ifndef SIMULATION_CONFIG_HPP
#define SIMULATION_CONFIG_HPP

#include <array>
#include "market/feed_generator.hpp"

struct SimulationConfig
{
    int num_events = 100000;
    std::array<char, 8> symbol = make_symbol("AAPL");

    double start_price = 100.0;
    double price_increment = 0.01;
    double spread = 0.02;

    std::uint32_t bid_size = 100;
    std::uint32_t ask_size = 120;
    std::uint32_t last_size = 50;

    std::size_t queue_capacity = 1024;
};

#endif