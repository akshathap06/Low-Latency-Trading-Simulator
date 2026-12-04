#pragma once
// CPU-level helpers: cache-line size, spin-wait hint, idle back-off, thread pinning.

#include <cstddef>
#include <cstdint>
#include "llt/core/config.hpp"
#if LLT_HAS_THREADS
#include <thread>
#endif

#if defined(__linux__)
#include <pthread.h>
#include <sched.h>
#endif

namespace llt {

// 64 bytes on mainstream x86-64 and most ARM cores. (Apple M-series uses 128-byte
// lines for some levels; 64 still separates the hot fields correctly there.)
inline constexpr std::size_t kCacheLine = 64;

// Tell the core we are in a spin loop: lowers power, frees the sibling
// hyper-thread, and avoids a memory-order mis-speculation penalty on exit.
inline void cpu_relax() noexcept {
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__) || defined(__arm__)
    asm volatile("yield" ::: "memory");
#endif
}

// Idle strategy for a pipeline stage with nothing to do.
// Spin first (lowest wake-up latency when every stage owns a core), then yield
// so an oversubscribed machine (more stages than cores) still makes progress.
class Backoff {
public:
    explicit Backoff(std::uint32_t spin_limit = 256) noexcept : spin_limit_(spin_limit) {}

    void idle() noexcept {
        if (spins_ < spin_limit_) {
            ++spins_;
            cpu_relax();
        } else {
#if LLT_HAS_THREADS
            std::this_thread::yield();
#endif
        }
    }
    void reset() noexcept { spins_ = 0; }

private:
    std::uint32_t spin_limit_;
    std::uint32_t spins_{0};
};

// Pin the calling thread to one logical CPU. Returns false where unsupported.
inline bool pin_current_thread(int cpu) noexcept {
#if defined(__linux__)
    if (cpu < 0) return false;
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(static_cast<unsigned>(cpu), &set);
    return pthread_setaffinity_np(pthread_self(), sizeof(set), &set) == 0;
#else
    (void)cpu;
    return false;  // macOS has no hard affinity API; Windows not targeted.
#endif
}

inline unsigned hardware_threads() noexcept {
#if LLT_HAS_THREADS
    const unsigned n = std::thread::hardware_concurrency();
    return n == 0 ? 1 : n;
#else
    return 1;
#endif
}

}  // namespace llt
