#pragma once
// Low-overhead timestamps.
//
// On x86-64 we read the invariant TSC directly (`rdtsc`, ~7 ns) instead of going
// through clock_gettime (~20 ns). Every pipeline event is stamped at least
// twice, so the cheaper clock keeps measurement overhead out of the latency it
// is measuring. Ticks are converted to nanoseconds once, at record time, with a
// factor calibrated against std::chrono::steady_clock at start-up.
// Other targets (ARM, WebAssembly) fall back to steady_clock nanoseconds.

#include <chrono>
#include <cstdint>
#if defined(__x86_64__) || defined(__i386__)
#include <thread>
#endif

namespace llt {

using Ticks = std::uint64_t;

inline Ticks steady_ns() noexcept {
    return static_cast<Ticks>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                  std::chrono::steady_clock::now().time_since_epoch())
                                  .count());
}

inline Ticks read_ticks() noexcept {
#if defined(__x86_64__) || defined(__i386__)
    return __builtin_ia32_rdtsc();
#else
    return steady_ns();
#endif
}

class TickClock {
public:
    // Calibrate ticks->ns over `window`. 20 ms gives < 0.1% error on an invariant TSC.
    static TickClock calibrate(std::chrono::milliseconds window = std::chrono::milliseconds(20)) {
#if defined(__x86_64__) || defined(__i386__)
        const Ticks t0 = read_ticks();
        const Ticks n0 = steady_ns();
        std::this_thread::sleep_for(window);
        const Ticks t1 = read_ticks();
        const Ticks n1 = steady_ns();
        const double ns_per_tick = static_cast<double>(n1 - n0) / static_cast<double>(t1 - t0);
        return TickClock(ns_per_tick);
#else
        (void)window;
        return TickClock(1.0);
#endif
    }

    TickClock() = default;
    explicit TickClock(double ns_per_tick) : ns_per_tick_(ns_per_tick) {}

    [[nodiscard]] double ns_per_tick() const noexcept { return ns_per_tick_; }
    [[nodiscard]] double ticks_per_ns() const noexcept { return 1.0 / ns_per_tick_; }
    [[nodiscard]] std::uint64_t to_ns(Ticks t) const noexcept {
        return static_cast<std::uint64_t>(static_cast<double>(t) * ns_per_tick_);
    }

private:
    double ns_per_tick_{1.0};
};

}  // namespace llt
