# Kinetic Rig 0.4.0 and original CBPC 1.8.2

The original collision path completed faster than the full Kinetic Rig GPU batch in this synthetic replay. The test cannot establish either plugin's overall performance in Skyrim. In particular it excludes CBPC's spring, angular and specialized deformation updates. Kinetic Rig executes its GPU simulation and transfers in the timed interval. Both exclude interaction with a live skeleton, render load, actor selection and mesh sampling.

## Median completion time

Times in microseconds. Each Kinetic Rig column uses its default asynchronous API and measures through result availability by polling. A positive extra time means the Kinetic Rig batch took longer. Throughput change uses the original time divided by the new time, minus one.

| Nodes / shapes | Original collision path | CUDA | CUDA extra | CUDA throughput change | Vulkan | Vulkan extra | Vulkan throughput change |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16 / 48 | 18.70 | 62.85 | 44.15 | −70.2% | 89.20 | 70.50 | −79.0% |
| 160 / 480 | 57.70 | 113.70 | 56.00 | −49.3% | 202.20 | 144.50 | −71.5% |
| 640 / 1,920 | 145.05 | 212.85 | 67.80 | −31.9% | 961.55 | 816.50 | −84.9% |

Vulkan had high variability at 640 nodes. The three run medians ranged from 653 to 1,055 microseconds. CUDA medians were 212 to 214 microseconds. A different CPU, driver or GPU could change the ranking.

## Submission and retrieval

The plugin can do other work while the GPU runs. Timing only enqueue plus the successful result poll gives an optimistic estimate of the calling thread's involvement. This omits unsuccessful polls, intervening GPU work and scheduling. Original CPU times are elapsed parallel collision times, not summed CPU consumption. These figures do not measure game-thread savings or latency.

| Nodes | CUDA submit + retrieve | Difference from original | Vulkan submit + retrieve |
|---|---:|---:|---:|
| 16 | 36.8 µs | 18.1 µs more | 36.6 µs |
| 160 | 42.9 µs | 14.8 µs less (25.6%) | 125.2 µs |
| 640 | 79.7 µs | 65.35 µs less (45.1%) | 713.6 µs |

## Test design

The i9-14900K and RTX 4090 ran three independent processes with different random block orders. Each size and path had five blocks of 20 warmups and 100 timed repetitions per process. Reported medians pool 1,500 timed repetitions per cell. All 40,500 timed batches returned hits on the expected number of targets. Equal hit counts do not establish equal displacement or appearance. An earlier exploratory run interleaved each individual call and used a different CPU grouping. Its timings were sensitive to scheduler activity, especially for 16 bones. The reported runs use warmed blocks to measure sustained batches.

The replay reconstructs the 0.4.0 timing fixture of 16, 160 and 640 targets clustered in groups of 16. Each target has one capsule. Each cluster has 32 source capsules. Every capsule has unit radii and a two-unit segment. All targets touch or overlap sources. This is a static, synthetic layout. There is no chained motion in this fixture.

The CPU harness calls the original Collision.cpp narrow phase with additive response and moving targets. It uses original hash.cpp and the partition building and candidate lookup routines from CollisionHub.cpp and its header. It starts with world-space capsules, uses a 25-unit grid and repeats the nested PPL source scheduling and parallel actor and bone group traversal in a host harness. Eight two-node groups per cluster are assumed. No third-party preset files were loaded. The original complete plugin was not run. For 640 nodes the one-group and 16-group control medians were 144.9 and 148.05 µs. A serial control measured 287.5 µs. Using the serial control as the sole baseline would overstate the benefit of switching from CBPC.

The GPU replay links the Kinetic Rig 0.4.0 release rig library. It uses FP32, spatial hashing, four-contact capacity, the same shape positions, and the original timing fixture's reset flag. The GPU library transforms shapes, updates springs and rotations, resolves contacts and returns poses. The full latency measurement polls immediately until completion. In Skyrim, the plugin normally picks up completed work on a later update. The previous 46% and 26% reductions compared spatial hashing against full scanning inside Kinetic Rig only.

## Local measurements

The local summary file `build/comparison/summary.csv` includes medians, p95, per-run medians, timing deltas, throughput changes and controls. The rows named parallel, async_cuda and async_vulkan are the main completion comparison. Rows submit_cuda and submit_vulkan exclude waiting. Rows cuda and vulkan use synchronous completion. The CPU scheduling controls are serial, actor (actor-only parallelism), onegroup and singletons.

The summary and three runs (`replay-101.csv`, `replay-202.csv` and `replay-303.csv`) were local build outputs. This repository contains only the report for 0.4.0.
