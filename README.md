# Low-Latency Trading Engine (C++20)

[![CI](https://github.com/akshathap06/Low-Latency-Trading-Simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/akshathap06/Low-Latency-Trading-Simulator/actions/workflows/ci.yml)
[![Live demo](https://img.shields.io/badge/live%20demo-try%20it%20in%20your%20browser-3ddc97)](https://akshathap06.github.io/Low-Latency-Trading-Simulator/)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
![deps](https://img.shields.io/badge/dependencies-none-lightgrey)

A multi-threaded market-data and trading pipeline written from scratch in C++20. Every market event passes through four pipeline stages, each on its own thread:

**feed → momentum strategy → risk/execution → P&L**

The stages hand events to each other through **lock-free single-producer/single-consumer ring buffers** that use only acquire/release atomics. The same header-only engine also compiles to a 33 KB WebAssembly module, so you can run it in your browser.

### ▶ [Try the live demo](https://akshathap06.github.io/Low-Latency-Trading-Simulator/)

<p align="center"><img src="docs/demo.gif" alt="Live demo: the momentum strategy trading a synthetic feed, then 10M events benchmarked in the browser" width="860"></p>

## Results

Measured by the CI [benchmark job](.github/workflows/ci.yml) on a GitHub-hosted runner (AMD EPYC 9V74, 4 vCPU = 2 physical cores × 2 SMT), 10M events per run, first 1% excluded as warm-up. Raw data: [`docs/results/summary.json`](docs/results/summary.json).

| | Result |
| --- | --- |
| Sustained load through all 4 stages | **5M events/s** for 10M events, **0 sequence errors** |
| End-to-end latency at 5M events/s, p50 / p90 | **220 ns / 257 ns** (feed timestamp → booked in P&L, 3 ring hops) |
| Max throughput, 10M events | **11.7M events/s** unpinned; up to **19M events/s** pinned (sweep) |
| Ring hop latency, separate physical cores | **70 ns p50 / 100 ns p99** (ping-pong RTT/2) |
| Workload sweep | **32 configurations** (4 ring sizes × 4 loads × pinned/unpinned) |
| Correctness in CI | 1M-message ordering test, threaded-vs-single-threaded P&L equality, ThreadSanitizer + ASan/UBSan clean |
| In-browser (WebAssembly, 1 thread) | ~15–22M events/s on a laptop, measured live on the demo page |

<p align="center">
  <img src="docs/img/latency_by_load.svg" width="49%" alt="Median end-to-end latency by load, pinned vs not pinned">
  <img src="docs/img/throughput_by_ring.svg" width="49%" alt="Max throughput by ring capacity, pinned vs not pinned">
</p>

**The tail, honestly.** At 5M events/s, p99 is ~80 µs. This test machine is a shared 4-vCPU cloud VM running four busy-spinning stage threads, so every time the OS or the CI agent takes a core, one stage stalls and a backlog builds behind it. The p50/p90 show what the code costs; the p99 shows what this hardware costs. Getting the tail down to the median needs dedicated, isolated cores (`isolcpus`, `nohz_full`, IRQ affinity), which hosted CI can't provide. Run `llt_bench --rate 5M --pin` on your own machine to see your numbers.

<p align="center"><img src="docs/img/latency_distribution.svg" width="60%" alt="Latency distribution at 5M events/s on a log scale"></p>

## Architecture

```mermaid
flowchart LR
    F["1 · Feed / ingestion<br/>seeded regime-switching quotes"] -- "SpscRing&lt;MarketEvent&gt;" --> S["2 · Momentum strategy<br/>O(1) fast/slow MA cross"]
    S -- "SpscRing&lt;Signal&gt;" --> X["3 · Risk + execution<br/>position limit, crosses spread"]
    X -- "SpscRing&lt;Fill&gt;" --> P["4 · P&L<br/>avg-cost, mark-to-market, drawdown,<br/>end-to-end latency histogram"]
```

Each stage is a non-blocking `step()` that does at most one unit of work. That single definition runs in two modes:

- **`run_threaded()`** gives each stage its own thread, with optional core pinning. This is the mode the benchmarks measure.
- **`step_all()`** interleaves all four stages on one thread. It powers the WebAssembly demo and gives a deterministic reference run for tests.

## Design decisions (and why)

| Decision | Why it matters |
| --- | --- |
| **Cached opposite index** in the ring ([`spsc_ring.hpp`](include/llt/core/spsc_ring.hpp)) | The producer only re-reads the consumer's `head` (a cross-core cache miss) when its cached copy says the ring is full, and vice versa. In steady state most operations touch only lines the core already owns. |
| **Acquire/release only** | The producer release-stores `tail` after writing a slot and the consumer acquire-loads it before reading. That's the minimum ordering needed: no locks, no CAS, no `seq_cst` fences. |
| **Cache-line layout** | Producer state, consumer state and the slot array sit on separate 64-byte lines, so they never false-share. Every message type is `alignas(64)` and `static_assert`-ed to exactly one line. |
| **Power-of-two capacity, monotonic 64-bit counters** | `idx & mask` instead of `%`, and `tail - head == capacity` means "full", so no slot is wasted. |
| **`rdtsc` timestamps** ([`clock.hpp`](include/llt/core/clock.hpp)) | ~7 ns per stamp vs ~20 ns for `clock_gettime`. Ticks are calibrated to ns once, so measurement overhead stays out of the latency being measured. |
| **O(1) log-linear histogram** ([`histogram.hpp`](include/llt/core/histogram.hpp)) | Records 10M samples with no allocation and no sort, at ~1.6% precision. The old version stored every sample and sorted them. |
| **No coordinated omission** | In paced mode each event's latency starts at its *scheduled* send time, not when the producer got around to sending it. Stalls are charged to latency instead of silently hidden. |
| **Spin-then-yield back-off** ([`cpu.hpp`](include/llt/core/cpu.hpp)) | Idle stages spin with `pause` for the lowest wake-up latency, then yield. With more stages than cores, this plus the faster ring took a 10M-event run on a 2-vCPU VM from **78.7 s to 0.9 s**. |
| **Integer tick prices, allocation-free hot path** | No floating-point rounding in fills. The strategy's moving averages use fixed circular windows instead of a growing `std::deque`. |

## Correctness

- **Ring:** capacity rules, exact full/empty, 100k wrap-arounds, and **1,000,000 cache-line messages between two threads** checked for order and payload integrity, at ring size 1024 and at size 2 (maximum contention).
- **Pipeline:** 1M events through the *threaded* pipeline must produce **bit-identical** signals, orders, position, realized P&L and drawdown to the single-threaded reference run, at ring sizes 2, 64 and 4096. A lost, duplicated, reordered or torn message would change the P&L.
- **P&L and risk:** long and short round trips, position flips, average cost, partial closes, drawdown, spread crossing, and risk-limit rejects.
- **CI** ([`ci.yml`](.github/workflows/ci.yml)): GCC and Clang on Ubuntu plus Apple Clang on macOS with `-Werror`; a **ThreadSanitizer** job and an **ASan + UBSan** job; a WebAssembly build with a Node smoke test; and the benchmark job that produced the numbers above.

## Build and run

Needs CMake 3.20+ and a C++20 compiler (GCC 11+, Clang 14+, Apple Clang). No other dependencies.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure

./build/llt_bench --events 10M                    # max throughput
./build/llt_bench --events 10M --rate 5M --pin    # latency at a fixed offered load
./build/ring_bench --pin --peer 2                 # single-hop latency between CPU 0 and CPU 2
./build/llt_sweep --events 2M --out sweep         # the 32-configuration sweep
```

Example output (CI runner):

```
llt_bench | 10.00M events | rate 5.00M/s | ring 4096 | pin on | 4 hw threads

  pipeline   feed -> strategy -> risk/exec -> pnl  (4 threads, 3 SPSC rings)
  events     10000000 booked, 0 sequence errors
  throughput 5.00M events/s

  end-to-end latency (9900000 samples, first 100000 warm-up excluded)
    min       148 ns
    p50       220 ns
    p90       257 ns
```

`llt_bench --help` lists every option: ring size, strategy windows, threshold, order size, position limit and seed.

**WebAssembly demo locally:** run `scripts/build_wasm.sh` (needs clang plus a WASI sysroot, see the script), then serve `web/`. `scripts/record_demo_gif.py` regenerates `docs/demo.gif`, and `scripts/plot_results.py` regenerates the charts from `docs/results/summary.json`.

## Project layout

```
include/llt/
  core/        spsc_ring, clock (rdtsc), histogram, cpu (pause/back-off/pinning)
  market/      64-byte wire types, seeded feed generator (xoshiro256**)
  strategy/    O(1) rolling means, momentum crossover
  execution/   pre-trade risk + simulated fills
  pnl/         average-cost position keeping, mark-to-market, drawdown
  engine/      pipeline.hpp: the 4 stages, threaded + cooperative modes
apps/          llt_bench, ring_bench, llt_sweep
tests/         zero-dependency unit + concurrency tests
wasm/, web/    WebAssembly bindings and the live demo page
scripts/       wasm build, charts, GIF recorder
```

## Version history

| Version | When | What changed |
| --- | --- | --- |
| [v1.0](https://github.com/akshathap06/Low-Latency-Trading-Simulator/tree/1474930b5d7689cd835a4245de490ecdd4da0e5e) | Apr 2026 | First build: 4-thread feed → strategy → execution → reporting pipeline on a lock-free SPSC ring with `alignas(64)` indices, nanosecond timestamps, P50/P95/P99 stats, and a 25-configuration queue-size × load sweep. Benchmarks were run locally; there was no CI yet. |
| [v1.1](https://github.com/akshathap06/Low-Latency-Trading-Simulator/tree/52afcb3265bd48c29f7bbd5937bc6bd13c0671f6) | Dec 1–3, 2026 | Added this README, GitHub Actions CI on Ubuntu and macOS, and a 1M-message ordering test. Fixed price drift and sell-fill reporting, and stopped tracking `build/`. |
| [v2.0](https://github.com/akshathap06/Low-Latency-Trading-Simulator/tree/7afe2a3ec3f17449b4215a74066081f9704052a9) | Dec 4–6, 2026 | Engine rewrite: SPSC ring with cached opposite indices and power-of-two masking, TSC clock and O(1) histogram, a 4-stage pipeline with a risk/execution stage, new `llt_bench`, `ring_bench` and 32-configuration `llt_sweep` tools, unit and concurrency tests, TSan and ASan/UBSan CI jobs, a CI benchmark job, and the WebAssembly demo. **All results in this README are from v2.** |

The v2 work landed as a handful of large commits over a few days, so the commit history is coarse. Each link above opens the exact code for that version.

## Notes and next steps

- The feed is synthetic and seeded, with trending and mean-reverting regimes. P&L is a correctness signal for the pipeline, not a claim about alpha.
- Next: replay real historical quotes (ITCH/PCAP), add a limit order book in front of the strategy, batch pops for higher cross-core throughput, and run on isolated bare-metal cores to chase the p99.
