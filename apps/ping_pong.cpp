// Correctness check for SPSCRing: one producer pushes 1..N, one consumer pops
// them and verifies every value arrives exactly once and in order.
// Exits non-zero on failure so it can run as a CTest test.
#include <atomic>
#include <iostream>
#include <thread>

#include "core/spsc_ring.hpp"

int main()
{
    SPSCRing<int> ring(1024);
    constexpr int num_values = 1000000;
    std::atomic<bool> ok{true};

    std::thread producer([&ring]()
                         {
        for (int i = 1; i <= num_values; ++i)
        {
            while (!ring.push(i))
            {
            }
        } });

    std::thread consumer([&ring, &ok]()
                         {
        int expected = 1;
        int value = 0;

        while (expected <= num_values)
        {
            if (ring.pop(value))
            {
                if (value != expected)
                {
                    std::cerr << "Error: expected " << expected
                              << " but got " << value << '\n';
                    ok.store(false);
                    return;
                }
                ++expected;
            }
        } });

    producer.join();
    consumer.join();

    if (!ok.load())
    {
        return 1;
    }

    std::cout << "All " << num_values << " values received in order.\n";
    return 0;
}
