#ifdef NDEBUG
#undef NDEBUG
#endif

#include <cassert>
#include <cmath>
#include <vector>

#include "core/spsc_ring.hpp"
#include "execution/execution_simulator.hpp"
#include "market/latency_stats.hpp"

namespace
{
bool approximately_equal(double lhs, double rhs)
{
    return std::abs(lhs - rhs) < 1e-9;
}

TradeSignal signal(SignalType type, double price)
{
    TradeSignal value{};
    value.type = type;
    value.reference_price = price;
    return value;
}
} // namespace

int main()
{
    SPSCRing<int> ring(2);
    assert(ring.capacity() == 2);
    assert(ring.empty());
    assert(ring.push(10));
    assert(ring.push(20));
    assert(ring.full());
    assert(!ring.push(30));

    int value = 0;
    assert(ring.pop(value) && value == 10);
    assert(ring.pop(value) && value == 20);
    assert(!ring.pop(value));

    const std::vector<double> samples{10.0, 20.0, 30.0, 40.0};
    assert(approximately_equal(compute_percentile(samples, 0.0), 10.0));
    assert(approximately_equal(compute_percentile(samples, 0.5), 20.0));
    assert(approximately_equal(compute_percentile(samples, 1.0), 40.0));

    const auto histogram = build_histogram(samples, 2);
    assert(histogram.size() == 2);
    assert(histogram[0].count + histogram[1].count == 4);

    ExecutionSimulator execution(5);
    execution.on_signal(signal(SignalType::Buy, 100.0));
    execution.on_signal(signal(SignalType::Buy, 110.0));
    assert(execution.position() == 10);
    assert(approximately_equal(execution.unrealized_pnl(), 50.0));

    execution.on_signal(signal(SignalType::Sell, 120.0));
    assert(execution.position() == 5);
    assert(approximately_equal(execution.realized_pnl(), 75.0));
    assert(approximately_equal(execution.total_pnl(), 150.0));
}
