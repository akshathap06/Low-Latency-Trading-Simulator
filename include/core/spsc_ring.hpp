#ifndef SPSC_RING_HPP
#define SPSC_RING_HPP

#include <atomic>
#include <cstddef>
#include <vector>

// Bounded, lock-free single-producer / single-consumer ring buffer.
//
// Exactly one thread may call push() and exactly one other thread may call pop().
// Synchronization uses acquire/release ordering only: the producer publishes a
// slot by release-storing tail_, and the consumer frees a slot by release-storing
// head_. One slot is kept empty to distinguish "full" from "empty".
template <typename T>
class SPSCRing
{
public:
    explicit SPSCRing(std::size_t capacity)
        : buffer_(capacity + 1), capacity_(capacity + 1), head_(0), tail_(0) {}

    // Producer side. Returns false if the ring is full.
    bool push(const T &value)
    {
        // Only the producer writes tail_, so a relaxed load is enough here.
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t next_tail = next_index(tail);

        // Acquire pairs with the consumer's release on head_, so the slot we are
        // about to overwrite has been fully read.
        if (next_tail == head_.load(std::memory_order_acquire))
        {
            return false;
        }

        buffer_[tail] = value;
        // Release publishes the write above to the consumer.
        tail_.store(next_tail, std::memory_order_release);
        return true;
    }

    // Consumer side. Returns false if the ring is empty.
    bool pop(T &value)
    {
        // Only the consumer writes head_, so a relaxed load is enough here.
        const std::size_t head = head_.load(std::memory_order_relaxed);

        // Acquire pairs with the producer's release on tail_, so the element
        // written before that store is visible here.
        if (head == tail_.load(std::memory_order_acquire))
        {
            return false;
        }

        value = buffer_[head];
        // Release hands the slot back to the producer.
        head_.store(next_index(head), std::memory_order_release);
        return true;
    }

    bool empty() const
    {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    bool full() const
    {
        return next_index(tail_.load(std::memory_order_acquire)) == head_.load(std::memory_order_acquire);
    }

    std::size_t capacity() const
    {
        return capacity_ - 1;
    }

private:
    std::size_t next_index(std::size_t index) const
    {
        return (index + 1) % capacity_;
    }

    // 64 bytes is the cache-line size on mainstream x86-64 and ARM cores.
    static constexpr std::size_t kCacheLine = 64;

    std::vector<T> buffer_;
    std::size_t capacity_;

    // head_ (written by the consumer) and tail_ (written by the producer) live on
    // separate cache lines so the two threads do not invalidate each other's
    // cache line on every operation (false sharing).
    alignas(kCacheLine) std::atomic<std::size_t> head_;
    alignas(kCacheLine) std::atomic<std::size_t> tail_;
};

#endif
