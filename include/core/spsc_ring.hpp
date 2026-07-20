#ifndef SPSC_RING_HPP
#define SPSC_RING_HPP

#include <cstddef>
#include <atomic>
#include <stdexcept>
#include <vector>

template <typename T>
class SPSCRing
{
public:
    explicit SPSCRing(std::size_t capacity) : buffer_(capacity + 1), capacity_(capacity + 1), head_(0), tail_(0)
    {
        if (capacity == 0)
        {
            throw std::invalid_argument("SPSCRing capacity must be greater than zero");
        }
    }

    bool push(const T &value)
    {
        std::size_t tail = tail_.load(std::memory_order_relaxed);
        std::size_t next_tail = next_index(tail);

        std::size_t head = head_.load(std::memory_order_acquire);
        if (next_tail == head)
        {
            return false;
        }

        buffer_[tail] = value;
        tail_.store(next_tail, std::memory_order_release);
        return true;
    }

    bool pop(T &value)
    {
        std::size_t head = head_.load(std::memory_order_relaxed);
        std::size_t tail = tail_.load(std::memory_order_acquire);

        if (head == tail)
        {
            return false;
        }

        value = buffer_[head];
        std::size_t next_head = next_index(head);
        head_.store(next_head, std::memory_order_release);
        return true;
    }

    bool empty() const
    {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    bool full() const
    {
        std::size_t tail = tail_.load(std::memory_order_acquire);
        std::size_t head = head_.load(std::memory_order_acquire);
        return next_index(tail) == head;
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
    std::vector<T> buffer_;
    std::size_t capacity_;
    std::atomic<std::size_t> head_;
    std::atomic<std::size_t> tail_;
};

#endif
