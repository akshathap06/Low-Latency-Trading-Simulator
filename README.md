# Low-Latency Trading Simulator (C++20)

[![CI](https://github.com/akshathap06/Low-Latency-Trading-Simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/akshathap06/Low-Latency-Trading-Simulator/actions/workflows/ci.yml)

A multi-threaded market-data and trading pipeline built from scratch in modern C++. Market events flow through a **4-stage producer → strategy → execution → reporting pipeline**, where every stage runs on its own thread and hands data to the next through a **lock-free single-producer/single-consumer (SPSC) ring buffer**. The project measures what matters in latency-sensitive systems: per-event latency percentiles (P50/P95/P99), latency histograms, and throughput across queue sizes and load levels.

No external dependencies. Just the C++20 standard library, CMake, and threads.

## Highlights

- **Lock-free SPSC ring buffer** using only `std::atomic` with acquire/release memory ordering, with no mutexes or condition variables on the hot path.
- **False-sharing avoidance:** producer and consumer indices are `alignas(64)` on separate cache lines, so the two threads don't keep invalidating each other's cache line.
- **Nanosecond timestamps** (`std::chrono::steady_clock`) on every event at exchange, receive and process time, which gives per-event end-to-end latency.
- **Latency analytics:** P50/P95/P99, min/max/avg, and fixed-width histograms, exported to JSON for plotting.
- **Capacity sweep harness:** 5 event counts × 5 queue capacities = 25 configurations, written to CSV/JSON as a latency/throughput heatmap.
- **Strategy + execution:** a dual moving-average momentum strategy with O(1) rolling windows, plus a long-only execution simulator that tracks position, average entry price, and realized/unrealized P&L.
- **Tested in CI:** a 1,000,000-message ordering test for the ring buffer, plus end-to-end smoke tests, built and run on Ubuntu and macOS with GitHub Actions.

## Architecture

```mermaid
flowchart LR
    A[Feed generator<br/>thread 1] -- SPSC ring<br/>MarketEvent --> B[Momentum strategy<br/>thread 2]
    B -- SPSC ring<br/>TradeSignal --> C[Execution simulator<br/>thread 3]
    C -- SPSC ring<br/>ExecutionReport --> D[Report consumer<br/>thread 4]
    D --> E[(JSON results<br/>P&L, signal counts)]
```

Each arrow is a bounded `SPSCRing<T>`. When a ring is full the producer busy-spins, and when it's empty the consumer busy-spins. That trades CPU for the lowest hand-off latency, which is the right call when every stage has a dedicated core.

## How the lock-free ring works

```cpp
bool push(const T& value) {
    const auto tail = tail_.load(std::memory_order_relaxed);   // only the producer writes tail_
    const auto next = next_index(tail);
    if (next == head_.load(std::memory_order_acquire))         // sync with the consumer's release
        return false;                                          // full
    buffer_[tail] = value;
    tail_.store(next, std::memory_order_release);              // publish the write
    return true;
}
```

- The producer owns `tail_` and the consumer owns `head_`, so each thread reads its own index with `relaxed` ordering.
- Reading the *other* thread's index uses `acquire`, and publishing its own uses `release`. That's exactly enough ordering to guarantee the consumer never sees a slot before its data is written, without the cost of sequentially-consistent atomics.
- One slot is always left empty to tell "full" apart from "empty" without a shared counter.

## Project layout

```
include/
  core/        spsc_ring.hpp (lock-free queue), clock.hpp (ns timestamps), types.hpp
  market/      market events, feed generator, simulator, latency stats, sweep runner
  strategy/    momentum_strategy.hpp, trade signals
  execution/   execution_simulator.hpp (position + P&L), execution reports
src/           simulator, sweep runner, JSON writers
apps/          one executable per experiment (see below)
```

## Build and run

Requires CMake 3.20+ and a C++20 compiler (GCC 11+, Clang 14+, or Apple Clang).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

| Executable | What it does |
| --- | --- |
| `ping_pong` | Correctness test: 1M integers through the ring, verified in order |
| `market_data_sim [events] [symbol] [start_price] [spread] [capacity]` | Producer → consumer latency benchmark with percentiles and histogram |
| `sweep_sim` | 25-configuration capacity × load sweep, written to `heatmap_results.csv/json` |
| `strategy_pipeline_sim` | Market data → momentum strategy signals |
| `full_pipeline_sim [events] [short] [long] [threshold] [qty]` | The full 4-stage pipeline with execution and P&L |

### Sample output

`./market_data_sim 100000` on a 2-vCPU Linux cloud VM:

```
Processed events: 100000
P50 latency (ns): ~0.8–12 µs
Throughput (events/sec): ~1.6–2.3 million
```

**What the benchmarks taught me:** on a machine with fewer cores than pipeline threads, busy-spinning threads compete for the same cores and P99 latency jumps into the milliseconds. Pinned to dedicated cores, the same code stays in the microsecond range. Lock-free hand-off is only fast when threads aren't fighting over CPU, which is why real trading systems pin threads to isolated cores.

## Possible next steps

- Pin each stage to an isolated core (`pthread_setaffinity_np`) and compare tail latency.
- Replace `%` with a power-of-two mask in `next_index`, and cache the opposite index locally to cut cross-core reads.
- Add an order book and replay real historical quote data instead of a synthetic feed.
- Add a Google Benchmark target for micro-benchmarks of `push`/`pop`.
