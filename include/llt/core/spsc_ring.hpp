#pragma once
// Bounded, wait-free single-producer / single-consumer ring buffer.
//
// Design notes (each one is measurable with apps/ring_bench):
//   * Capacity is rounded up to a power of two, so slot lookup is `idx & mask`
//     instead of an integer division.
//   * head/tail are monotonically increasing 64-bit counters. "Full" is
//     `tail - head == capacity`, so no slot is wasted to tell full from empty.
//   * Each side keeps a *cached copy* of the other side's index. The producer
//     only re-reads `head_` (a cross-core cache miss) when its cached value says
//     the ring is full, and the consumer only re-reads `tail_` when its cache
//     says the ring is empty. In steady state most operations touch only
//     cache lines owned by the calling core.
//   * Producer state, consumer state and the slot array live on separate
//     64-byte cache lines, so the two cores never false-share a line.
//   * Synchronisation is acquire/release only: the producer release-stores
//     `tail_` after writing a slot; the consumer acquire-loads it before
//     reading. No locks, no CAS, no seq_cst fences.

#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>

#include "llt/core/cpu.hpp"

namespace llt {

template <typename T>
class SpscRing {
    static_assert(std::is_trivially_copyable_v<T>,
                  "SpscRing slots are copied with plain stores; T must be trivially copyable");

public:
    explicit SpscRing(std::size_t min_capacity)
        : capacity_(std::bit_ceil(min_capacity < 2 ? std::size_t{2} : min_capacity)),
          mask_(capacity_ - 1),
          slots_(std::make_unique<T[]>(capacity_)) {}

    SpscRing(const SpscRing&) = delete;
    SpscRing& operator=(const SpscRing&) = delete;

    // ---- producer side -------------------------------------------------------
    [[nodiscard]] bool try_push(const T& value) noexcept {
        const std::uint64_t tail = producer_.tail.load(std::memory_order_relaxed);
        if (tail - producer_.head_cache == capacity_) {
            // Looks full: refresh our view of the consumer (acquire pairs with
            // the consumer's release, so the slot we reuse has been read).
            producer_.head_cache = consumer_.head.load(std::memory_order_acquire);
            if (tail - producer_.head_cache == capacity_) return false;
        }
        slots_[tail & mask_] = value;
        producer_.tail.store(tail + 1, std::memory_order_release);  // publish
        return true;
    }

    // ---- consumer side -------------------------------------------------------
    [[nodiscard]] bool try_pop(T& out) noexcept {
        const std::uint64_t head = consumer_.head.load(std::memory_order_relaxed);
        if (head == consumer_.tail_cache) {
            consumer_.tail_cache = producer_.tail.load(std::memory_order_acquire);
            if (head == consumer_.tail_cache) return false;
        }
        out = slots_[head & mask_];
        consumer_.head.store(head + 1, std::memory_order_release);  // free slot
        return true;
    }

    // Approximate when called concurrently; exact when quiescent.
    [[nodiscard]] std::size_t size() const noexcept {
        const auto tail = producer_.tail.load(std::memory_order_acquire);
        const auto head = consumer_.head.load(std::memory_order_acquire);
        return static_cast<std::size_t>(tail - head);
    }
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

private:
    struct alignas(kCacheLine) ProducerSide {
        std::atomic<std::uint64_t> tail{0};
        std::uint64_t head_cache{0};  // producer-private copy of consumer_.head
    };
    struct alignas(kCacheLine) ConsumerSide {
        std::atomic<std::uint64_t> head{0};
        std::uint64_t tail_cache{0};  // consumer-private copy of producer_.tail
    };

    // Read-only after construction; shared by both sides without contention.
    alignas(kCacheLine) const std::size_t capacity_;
    const std::size_t mask_;
    const std::unique_ptr<T[]> slots_;

    ProducerSide producer_;
    ConsumerSide consumer_;  // alignas pads the object to whole cache lines
};

}  // namespace llt
