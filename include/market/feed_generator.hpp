#ifndef FEED_GENERATOR_HPP
#define FEED_GENERATOR_HPP

#include <array>
#include "market/market_event.hpp"

inline std::array<char, 8> make_symbol(const char *text)
{
    std::array<char, 8> symbol{};

    for (std::size_t i = 0; i < 7 && text[i] != '\0'; ++i)
    {
        symbol[i] = text[i];
    }

    return symbol;
}

#endif