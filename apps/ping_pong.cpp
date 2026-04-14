#include <iostream>
#include <thread>
#include "core/spsc_ring.hpp"

int main()
{
    SPSCRing<int> ring(1024);
    constexpr int num_values = 100000;

    std::thread producer([&ring, num_values]()
                         {
        for (int i = 1; i <= num_values; ++i)
        {
            while (!ring.push(i))
            {
            }
        } });

    std::thread consumer([&ring, num_values]()
                         {
        int expected = 1;
        int value = 0;

        while (expected <= num_values)
        {
            if (ring.pop(value))
            {
                if (value != expected)
                {
                    std::cout << "Error: expected " << expected
                              << " but got " << value << '\n';
                    return;
                }
                ++expected;
            }
        }

        std::cout << "All values received in order.\n"; });

    producer.join();
    consumer.join();

    return 0;
}