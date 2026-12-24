# Kinetic Rig 0.9.3 alpha performance

With the recommended 3BA setup, median asynchronous completion changed by −0.81% to +1.84% versus 0.9.2. The largest increase was 0.0063 ms for 100 turning actors. The sign changed across blocks in every full 3BA comparison. At 256 actors, median caller time increased by 0.0034 ms during movement and fell by about 0.0006 ms during turns. There is no consistent large slowdown.

On the common capsule workload, the tuned asynchronous test took 1.64% longer than 0.9.2 at 100 actors and 1.08% longer at 256. It still took 38.7% and 55.0% less time than parallel CBPC. All 12 paired blocks favored Kinetic Rig over CBPC at each size. Watch for occasional slow updates in Direct mode. For 100 turning actors, the recommended setup's p95 increased from 0.260 to 0.303 ms even though its median was unchanged to three decimal places.

All paired time cells show **median / p95 in milliseconds per completed physics update**. Lower times are better. Percent changes use unrounded medians. Positive overhead means more time. In the CBPC table positive savings mean less time.

## Full 3BA crowd

Each actor has 19 moving bones, 8 source shapes, 19 receivers, two chest chains and moving hands. All actors run at full detail and weight 50, with contact enabled. At 100 actors the solver processes 1,900 bones and 2,700 shapes. At 256 it processes 4,864 bones and 6,912 shapes. The turn workload rotates each actor continuously with a one-step orientation change at delivery.

- **Base** runs the 0.9.3 engine with the original rig and no installer overlays. This isolates changes to the underlying engine.
- **Recommended** enables the six default choices. Breasts use Medium gravity and Balanced jiggle. Butt and belly use gravity Off and Soft jiggle.
- **Extreme** uses Extra large gravity and Very jiggly for all three regions. This is a stress setting, with no guarantee it costs the most.
- Both configured setups engage independent angular springs on nine bones per actor. The six safeguards remain enabled throughout.

### Asynchronous

| Actors | Scene | 0.9.2 | 0.9.3 base | Recommended | Extreme | Recommended vs 0.9.2 | Slower blocks |
|---|---|---|---|---|---|---|---|
| 100 | move | 0.297 / 0.403 | 0.296 / 0.423 | 0.295 / 0.400 | 0.293 / 0.405 | -0.81% (-2.40 µs) | 6/12 |
| 100 | turn | 0.342 / 0.442 | 0.345 / 0.490 | 0.348 / 0.443 | 0.345 / 0.475 | +1.84% (+6.30 µs) | 7/12 |
| 256 | move | 0.642 / 0.757 | 0.643 / 0.778 | 0.647 / 0.767 | 0.641 / 0.766 | +0.71% (+4.55 µs) | 8/12 |
| 256 | turn | 0.661 / 0.784 | 0.662 / 0.795 | 0.657 / 0.774 | 0.663 / 0.801 | -0.65% (-4.30 µs) | 3/12 |

### Direct

| Actors | Scene | 0.9.2 | 0.9.3 base | Recommended | Extreme | Recommended vs 0.9.2 | Slower blocks |
|---|---|---|---|---|---|---|---|
| 100 | move | 0.212 / 0.246 | 0.212 / 0.246 | 0.210 / 0.247 | 0.210 / 0.242 | -1.22% (-2.60 µs) | 5/12 |
| 100 | turn | 0.216 / 0.260 | 0.216 / 0.266 | 0.216 / 0.303 | 0.215 / 0.247 | -0.07% (-0.15 µs) | 7/12 |
| 256 | move | 0.522 / 0.624 | 0.522 / 0.632 | 0.520 / 0.642 | 0.516 / 0.611 | -0.34% (-1.75 µs) | 6/12 |
| 256 | turn | 0.534 / 0.672 | 0.538 / 0.767 | 0.532 / 0.643 | 0.531 / 0.800 | -0.40% (-2.15 µs) | 5/12 |

### Asynchronous overhead and caller cost

The first two deltas separate the engine change from enabling the presets. The caller includes staging, queue submission, collection and delivery, with worker wait removed. It is a subset of completion time. The last column compares recommended and 0.9.2 completion p95.

| Actors | Scene | Base vs 0.9.2 | Recommended vs base | Caller 0.9.2 | Caller recommended | Caller median delta | p95 delta |
|---|---|---|---|---|---|---|---|
| 100 | move | -1.00 µs | -1.40 µs | 0.140 / 0.173 | 0.141 / 0.182 | +0.60 µs | -3.00 µs |
| 100 | turn | +3.75 µs | +2.55 µs | 0.149 / 0.200 | 0.149 / 0.196 | +0.10 µs | +1.00 µs |
| 256 | move | +1.00 µs | +3.55 µs | 0.359 / 0.420 | 0.362 / 0.442 | +3.40 µs | +10.40 µs |
| 256 | turn | +0.65 µs | -4.95 µs | 0.363 / 0.428 | 0.362 / 0.426 | -0.55 µs | -9.70 µs |

## Original CBPC 1.8.2 parallel replay

This separate common workload gives each actor 16 moving bones, two source capsules per bone and one receiver per bone. Every target makes contact on every measured step. It includes both linear and rotational springs, collision preparation, filtering, response, history and pose output at 60 Hz with four substeps. It excludes chains and parent turns. The totals are 1,600 bones and 4,800 shapes at 100 actors, or 4,096 bones and 12,288 shapes at 256.

The **base** column uses matched spring and contact settings for all engines. **Tuned** is a sensitivity test that replaces the spring response on nine of each actor's 16 Kinetic Rig bones with the recommended 3BA response. Geometry, contact parameters and common travel limits stay fixed. This tests the added calculations on the shared workload. CBPC retains the original fixture coefficients. The timing ratios do not establish equal movement or in-game FPS.

| Actors | Mode | CBPC parallel | 0.9.2 | 0.9.3 base | 0.9.3 tuned | Base time saved vs CBPC | Tuned time saved vs CBPC | Tuned throughput gain |
|---|---|---|---|---|---|---|---|---|
| 100 | async | 0.344 / 0.440 | 0.208 / 0.257 | 0.208 / 0.261 | 0.211 / 0.278 | 39.6% | 38.7% | +63.1% |
| 100 | direct | 0.344 / 0.440 | 0.163 / 0.237 | 0.172 / 0.240 | 0.166 / 0.239 | 50.1% | 51.7% | +107.0% |
| 256 | async | 1.141 / 1.341 | 0.508 / 0.649 | 0.508 / 0.648 | 0.514 / 0.667 | 55.5% | 55.0% | +122.1% |
| 256 | direct | 1.141 / 1.341 | 0.384 / 0.467 | 0.386 / 0.454 | 0.387 / 0.465 | 66.2% | 66.1% | +195.2% |

## Control rigs

Asynchronous full-body tests using the ordinary UBE and BHUNP profiles. The 3BA-specific settings do not apply to these rigs.

| Actors | Body | Scene | 0.9.2 | 0.9.3 base | Time change | Slower blocks |
|---|---|---|---|---|---|---|
| 100 | UBE | move | 0.321 / 0.437 | 0.319 / 0.419 | -0.70% | 5/12 |
| 100 | UBE | turn | 0.342 / 0.454 | 0.343 / 0.443 | +0.37% | 5/12 |
| 100 | BHUNP | move | 0.321 / 0.449 | 0.326 / 0.437 | +1.76% | 8/12 |
| 100 | BHUNP | turn | 0.335 / 0.440 | 0.340 / 0.441 | +1.28% | 8/12 |
| 256 | UBE | move | 0.642 / 0.759 | 0.641 / 0.752 | -0.15% | 6/12 |
| 256 | UBE | turn | 0.662 / 0.790 | 0.653 / 0.771 | -1.28% | 3/12 |
| 256 | BHUNP | move | 0.643 / 0.764 | 0.647 / 0.755 | +0.56% | 6/12 |
| 256 | BHUNP | turn | 0.655 / 0.775 | 0.658 / 0.779 | +0.41% | 7/12 |

## How the timing was collected

The runner used the 0.9.2 and 0.9.3 alpha source archives and each release's FOMOD files. Both solver builds used the same MSVC /O2 settings and AVX2 on a Windows x64 Intel Core i9-14900K. Separate namespaces allowed both versions to run in one process. The [original benchmark notes](BENCHMARK-0.5.0.md) describe the CBPC source replay. The retained private host DLL has SHA-256 45c5d14b695f3901600a3541483cd1c9ef12644cfb5eaabb5627755766bc81a4.

Four separate processes used seeds 1200, 1456, 1904 and 2721. Each ran three randomized blocks of 78 cases. Each case had 25 warmup updates followed by 75 timed updates. There were **70,200 timed updates**, 900 per case. Times use the pooled median and nearest-rank p95. The slower-block counts compare medians within each of the 12 paired blocks. These repeat the same inputs. They capture run-to-run variation and should not be treated as 900 independent gameplay observations.

Every recorded frame had contact and finite, positive aggregate translation and rotation. Direct and asynchronous solver aggregates agreed on each paired update before delivery. With the original profiles, hit counts and aggregate poses also matched across both Kinetic Rig versions. The configured variants alter motion and can change the number of contacts. The private runner checks nine independently driven bones per configured actor. The common capsule test requires every target to register a hit.

The asynchronous timer includes staging, queue handling, worker completion and pose delivery. It waits for each result before the next submission. Delivery inputs are prepared outside the timer. In the turning fixture the delivery orientation advances one step. Actual game work can overlap the worker. Initialization, INI loading and binding, actor selection, mesh fitting, Skyrim object access, equipment checks, applying poses to the scene, Papyrus callbacks and rendering are excluded. This benchmark cannot predict a change in game FPS.

[Summary CSV](BENCHMARK-0.9.3.csv) · [Paired changes CSV](BENCHMARK-0.9.3-cost.csv) · [Raw timings CSV](BENCHMARK-0.9.3-raw.csv)

CSV times are in microseconds. In the matched rows, 093recommended means the nine-bone sensitivity test. Caller time equals completion for synchronous tests. The private local runner and report generator are in build/cost093. No third-party binaries or profiles are included in the results archive.
