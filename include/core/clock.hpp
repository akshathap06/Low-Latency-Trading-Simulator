#ifndef CORE_CLOCK_HPP
#define CORE_CLOCK_HPP

#include <chrono>
#include "core/types.hpp"

inline TimestampNs now_ns()
{
    return static_cast<TimestampNs>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

#endif