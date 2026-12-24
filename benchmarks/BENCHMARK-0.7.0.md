# Kinetic Rig 0.7.0 CPU vs original CBPC 1.8.2

Direct mode finished sooner than parallel CBPC at all four moving-contact sizes in this host replay. Asynchronous is the default. At 160 bones the asynchronous medians were close and the queue had a longer tail. The worker lets the caller do other work between submission and collection.

## What the early 1.8× result measured

The December 19 experiment predated Kinetic Rig. It timed one collision routine in a modified CBPC build. Each call used two dense sets of 128 fixed capsules, making 16,384 potential pairs available at once. The timed baseline used the optimized CPU path. Original CBPC supplied the reference result for correctness.

| Response | Optimized CPU µs | CUDA path µs | CPU time / CUDA time |
|---|---:|---:|---:|
| Strongest | 1,012.530 | 568.445 | 1.78× |
| Additive | 957.096 | 516.683 | 1.85× |

The dense batch amortized transfers and dispatch over many independent closest-point calculations. In the same run, 256 isolated closest-point pairs took 5.113 µs on CPU and 47.7785 µs on the CUDA round trip. The 1.8× figure cannot be used as a whole-engine, Kinetic Rig or Skyrim FPS claim. The original timing log (`build/cuda-1.7.104/gpu-results.txt`), comparison code (`tests/GpuTests.cpp`) and build targets (`CMakeLists.txt`) belong to a separate local CBPC checkout.

## Moving springs and collisions

Times are median / p95 microseconds per completed batch. Direct time saved uses the median CBPC time as denominator. Async caller time includes staging, submission and a successful result collection, excluding the intervening wait. The asynchronous result can reach the game on a later eligible tick.

| Bones / shapes | CBPC | Direct | Direct time saved | Async | Async caller median |
|---|---:|---:|---:|---:|---:|
| 16 / 48 | 24.30 / 30.70 | 6.20 / 9.10 | 18.10 µs (74.5%) | 9.20 / 29.30 | 0.40 |
| 160 / 480 | 62.40 / 80.40 | 46.50 / 66.80 | 15.90 µs (25.5%) | 61.80 / 122.60 | 5.75 |
| 640 / 1,920 | 146.70 / 183.30 | 82.25 / 106.00 | 64.45 µs (43.9%) | 99.35 / 123.50 | 21.00 |
| 1,024 / 3,072 | 219.60 / 277.00 | 118.60 / 142.30 | 101.00 µs (46.0%) | 145.30 / 177.60 | 32.60 |

## Additional controls

Median microseconds per completed update.

| Case | Bones | CBPC | Direct | Asynchronous |
|---|---:|---:|---:|---:|
| 25% moving with contacts | 16 | 24.30 | 5.90 | 9.80 |
| 25% moving with contacts | 160 | 61.90 | 47.10 | 92.10 |
| 25% moving with contacts | 640 | 144.15 | 81.60 | 100.60 |
| Springs only | 16 | 5.50 | 2.20 | 4.70 |
| Springs only | 160 | 16.30 | 12.90 | 27.70 |
| Springs only | 640 | 41.00 | 38.50 | 60.00 |

## Measurement details

- Windows x64, i9-14900K, AVX2. Four processes with seeds 1200, 1456, 1904 and 2721 varied scene and size order. Each ran eight shuffled blocks with 20 warmups and 100 timed updates per variant and case. Each reported cell includes 3,200 timed observations. There were 96,000 timed updates in total.
- The [matched fixture](BENCHMARK-0.5.0.md) drives clusters of 16 bones with identical 60 Hz coordinates and four substeps per update. Each moving-contact bone has two sources and one receiver. Both engines calculate linear springs, rotational springs, shape transforms, candidate filtering, contact response, history and final local poses. The original uses its parallel general-bone math in the existing private host harness. The release Kinetic Rig library runs directly or through its two-slot worker. The timing fixture has no chain constraints. Solver equations differ.
- Timing starts with shared pose input and ends at finished host poses. Each queue submission is collected before posting the next. The test omits rendering, skeleton access, actor discovery, mesh sampling, script calls, special deformation paths and live game writes. No in-game FPS conclusions follow from these timings.
- All contact frames reported hits on every target. Spring-only controls had zero hits. All recorded aggregate translation and rotation values were finite and positive. Direct and asynchronous runs agreed on these recorded aggregates for each matched frame. Separate tests checked per-bone results and history across scheduling changes.
- In the [summary CSV](BENCHMARK-0.7.0.csv), time saved is 100 × (1 − new / original) and throughput change is 100 × (original / new − 1). In the [raw timings](BENCHMARK-0.7.0-raw.csv), scene 1 moves every node with contacts, 2 moves one in four and 0 removes shapes. The local runner is build/compare070/repeat.ps1. The benchmark fixture and reference binaries are excluded from both release packages.
