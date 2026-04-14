#ifndef SPSC_RING_HPP
#define SPSC_RING_HPP

#include <cstddef>
#include <vector>
#include <atomic>

template <typename T>
class SPSCRing
{
public:
    explicit SPSCRing(std::size_t capacity) : buffer_(capacity + 1), capacity_(capacity + 1), head_(0), tail_(0) {}

    bool push(const T &value)
    {
        // so size_t is an unsigned int type used for sizing and indexing
        // wedont use int bc inst can possibly be negative and size_t cannot
        // it comes from the cstddef library
        std::size_t tail = tail_.load(std::memory_order_relaxed);
        std::size_t next_tail = next_index(tail);

        // also tail_ is a member variable of the class saying this belongs to the object...
        // and tail is a loacl variable inside the function

        std::size_t head = head_.load(std::memory_order_acquire);
        if (next_tail == head)
        {
            return false;
        }

        buffer_[tail] = value;
        tail_.store(next_tail, std::memory_order_release); // without this the consumer would not knwo this new element exists
        return true;
    }

    bool pop(T &value)
    {
        std::size_t head = head_.load(std::memory_order_relaxed); // FIXED: was head.load
        std::size_t tail = tail_.load(std::memory_order_acquire); // FIXED: was tail.load

        if (head == tail)
        {
            return false;
        }

        value = buffer_[head];
        std::size_t next_head = next_index(head);
        head_.store(next_head, std::memory_order_release); // FIXED: was head.store + wrong memory order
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