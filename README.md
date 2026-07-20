# Low-Latency Trading Simulator

A C++20 research simulator for measuring the behavior of a multi-stage market-data, strategy, and execution pipeline built around a single-producer/single-consumer ring buffer.

## Problem

Trading systems move ordered events through several latency-sensitive stages. This project provides a small, reproducible environment for studying queue behavior, pipeline throughput, simulated execution, and the latency distribution produced by different event counts and queue capacities.

It is a local simulator—not an exchange gateway, broker integration, or claim of production trading latency.

## What the system does

- Generates deterministic market events with monotonically increasing sequence numbers.
- Transfers events between dedicated threads through bounded SPSC queues.
- Produces momentum signals from short and long moving averages.
- Simulates fills, position changes, and realized/unrealized P&L.
- Reports minimum, average, p50, p95, and p99 processing latency.
- Sweeps event-count and queue-capacity configurations and writes CSV/JSON results.

## Architecture

```mermaid
flowchart LR
    A[Market event generator] -->|SPSC ring| B[Strategy engine]
    B -->|Trade signals| C[Execution simulator]
    C -->|Execution reports| D[Metrics consumer]
    D --> E[Console and JSON output]
```

The queue uses acquire/release ordering: the producer publishes a completed slot with a release store, and the consumer observes it with an acquire load. The implementation is intended for exactly one producer and one consumer.

## Technology

- C++20
- CMake 3.20+
- `std::thread` and `std::atomic`
- CTest for correctness checks

## Repository structure

```text
apps/       Runnable simulations and pipeline demonstrations
include/    Queue, market, strategy, and execution interfaces
src/        Non-header-only simulation and serialization code
tests/      Deterministic correctness tests
```

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Available executables:

- `ping_pong`: ordered producer/consumer queue check.
- `market_data_sim`: single-run market-data latency report.
- `sweep_sim`: parameter sweep with CSV and JSON output.
- `strategy_pipeline_sim`: event-to-signal threaded pipeline.
- `full_pipeline_sim`: market, strategy, execution, and P&L pipeline.

Run an executable from the build directory, for example:

```bash
cd build
./ping_pong
./market_data_sim
./full_pipeline_sim
```

The current applications use source-level configuration rather than a stable command-line interface.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

The tests cover queue capacity and ordering, percentile/histogram calculations, and execution position/P&L behavior.

## Interpreting results

Results depend on the compiler, optimization level, CPU, operating system, scheduler activity, power settings, and simulation configuration. Compare runs only when those conditions are recorded and held constant. The measurements do not include network, exchange, broker, or real order-acknowledgement latency.

## Engineering decisions and tradeoffs

- **Bounded SPSC queue:** avoids locks for a one-producer/one-consumer topology but cannot safely support multiple producers or consumers.
- **Busy waiting:** keeps the demonstration simple and responsive at the cost of consuming a CPU core while a queue is empty or full.
- **Header-only hot-path components:** makes inlining straightforward, with the tradeoff of increased compile coupling.
- **Simulated fills:** allow deterministic pipeline experiments but omit spread, partial fills, queue position, fees, and venue behavior.

## Known limitations

- No CPU pinning, NUMA awareness, huge pages, or hardware timestamping.
- No warm-up protocol or automated benchmark environment capture.
- No order book, network transport, persistence, or recovery model.
- The momentum strategy is illustrative and is not presented as profitable.

## Future work

- Add a command-line configuration layer and machine-readable run metadata.
- Add a dedicated benchmark harness with warm-up and repeated trials.
- Compare padded and unpadded queue indices to study false sharing.
- Add optional thread affinity and Linux performance-counter collection.
- Model partial fills, transaction costs, and order-book events.

## Screenshots and demo

Recommended demo asset: `docs/images/latency-sweep.png`, showing a heatmap generated from `heatmap_results.csv` with compiler, CPU, and run parameters in the caption.

## License

No license has been selected. All rights remain with the repository owner until a license is added.

