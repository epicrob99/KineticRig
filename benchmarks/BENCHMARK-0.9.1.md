# Kinetic Rig 0.9.1 alpha performance

Median and 95th percentile times are **milliseconds per physics update**. Lower is better. The two tests have different bone and shape counts. Each comparison uses the same workload for all versions in that table.

**Result.** With all six safeguards active, 0.9.1 saved 16.0–23.1% of the median asynchronous update time relative to alpha 3 on the full body workloads. It finished sooner in all twelve paired blocks in each of the four pooled scenarios. The 100-actor common fixture had a small exception in the tail. The median completion improved by 4.1%, while p95 increased from 0.262 to 0.271 ms and median caller time increased by 5.6 microseconds.

## Asynchronous performance with all six safeguards enabled

The movement and turn tests pool equal numbers of full-detail 3BA, UBE and BHUNP updates. Every actor has 19 moving bones, 8 source shapes, 19 receivers and two chest chains. That gives 1,900 bones and 2,700 shapes for 100 actors or 4,864 bones and 6,912 shapes for 256. All actors have active motion and hand contact. The turn test also rotates every actor continuously, up to about 3.4 degrees per step. The delivery frame sees a one-step change in orientation.

### Time to a completed result

Each timing cell shows median / p95. Savings compare medians.

| Actors | Scene | 0.8.0 alpha 3 | 0.9.0 | 0.9.1 | Saved vs alpha 3 | Saved vs 0.9.0 |
|---|---|---|---|---|---|---|
| 100 | move | 0.403 / 0.490 | 0.497 / 0.597 | 0.326 / 0.427 | 19.1% | 34.4% |
| 100 | turn | 0.409 / 0.503 | 0.563 / 0.662 | 0.344 / 0.454 | 16.0% | 38.9% |
| 256 | move | 0.836 / 1.073 | 1.075 / 1.443 | 0.643 / 0.767 | 23.1% | 40.2% |
| 256 | turn | 0.838 / 1.035 | 1.203 / 1.571 | 0.657 / 0.787 | 21.6% | 45.4% |

### Caller time and delivery alone

Caller time includes staging, submission, collection and delivery. It excludes the worker wait. Delivery starts after the completed packet is collected and ends after pose checks and chain projection. It excludes applying transforms to Skyrim objects. The new slot index is built by the solver and its cost is included in completed-result time. Times below are medians.

| Actors | Scene | Caller alpha 3 | Caller 0.9.0 | Caller 0.9.1 | Delivery alpha 3 | Delivery 0.9.0 | Delivery 0.9.1 | Delivery saved vs 0.9.0 |
|---|---|---|---|---|---|---|---|---|
| 100 | move | 0.161 | 0.227 | 0.143 | 0.030 | 0.095 | 0.029 | 69.3% |
| 100 | turn | 0.164 | 0.289 | 0.151 | 0.030 | 0.165 | 0.034 | 79.3% |
| 256 | move | 0.365 | 0.537 | 0.345 | 0.098 | 0.272 | 0.041 | 85.0% |
| 256 | turn | 0.369 | 0.642 | 0.347 | 0.098 | 0.371 | 0.043 | 88.3% |

## Original CBPC 1.8.2 comparison

The original general-bone CPU replay groups 16 simulated bones per actor. Each bone uses two source capsules and one receiver. This gives 1,600 bones and 4,800 shapes at 100 actors or 4,096 bones and 12,288 shapes at 256. All targets registered contact on every measured frame. The test runs the same 60 Hz coordinates with four integration substeps, linear and angular springs, collision transforms, filtering, response, history and local pose calculations. This common fixture excludes chain constraints and parent turns.

Each cell shows median / p95. Time saved compares median completion time. Throughput change uses the reciprocal ratio. The original and Kinetic Rig use different equations.

| Actors | CBPC parallel | Mode | 0.8.0 alpha 3 | 0.9.0 | 0.9.1 | Saved vs CBPC | Throughput vs CBPC | 0.9.1 caller |
|---|---|---|---|---|---|---|---|---|
| 100 | 0.330 / 0.394 | async | 0.218 / 0.262 | 0.275 / 0.360 | 0.209 / 0.271 | 36.8% | +58.2% | 0.069 / 0.086 |
| 100 | 0.330 / 0.394 | direct | 0.169 / 0.196 | 0.178 / 0.236 | 0.161 / 0.233 | 51.3% | +105.4% | 0.161 / 0.233 |
| 256 | 1.124 / 1.359 | async | 0.628 / 0.766 | 0.764 / 0.915 | 0.512 / 0.640 | 54.4% | +119.4% | 0.180 / 0.216 |
| 256 | 1.124 / 1.359 | direct | 0.458 / 0.542 | 0.479 / 0.574 | 0.372 / 0.440 | 66.9% | +202.4% | 0.372 / 0.440 |

## Per-body results

Cells show median / p95. Direct runs the entire solve on the caller.

| Actors | Body | Scene | Mode | 0.8.0 alpha 3 | 0.9.0 | 0.9.1 | 0.9.1 caller |
|---|---|---|---|---|---|---|---|
| 100 | 3BA | move | async | 0.403 / 0.519 | 0.497 / 0.590 | 0.325 / 0.422 | 0.143 / 0.174 |
| 100 | 3BA | move | direct | 0.252 / 0.284 | 0.277 / 0.331 | 0.210 / 0.238 | 0.210 / 0.238 |
| 100 | 3BA | turn | async | 0.411 / 0.508 | 0.561 / 0.653 | 0.339 / 0.490 | 0.149 / 0.185 |
| 100 | 3BA | turn | direct | 0.253 / 0.323 | 0.281 / 0.332 | 0.214 / 0.248 | 0.214 / 0.248 |
| 100 | UBE | move | async | 0.403 / 0.478 | 0.498 / 0.589 | 0.320 / 0.436 | 0.141 / 0.175 |
| 100 | UBE | move | direct | 0.249 / 0.281 | 0.278 / 0.347 | 0.210 / 0.248 | 0.210 / 0.248 |
| 100 | UBE | turn | async | 0.408 / 0.516 | 0.562 / 0.661 | 0.345 / 0.452 | 0.152 / 0.183 |
| 100 | UBE | turn | direct | 0.251 / 0.277 | 0.281 / 0.330 | 0.215 / 0.250 | 0.215 / 0.250 |
| 100 | BHUNP | move | async | 0.402 / 0.489 | 0.496 / 0.606 | 0.332 / 0.422 | 0.144 / 0.169 |
| 100 | BHUNP | move | direct | 0.251 / 0.279 | 0.275 / 0.318 | 0.212 / 0.250 | 0.212 / 0.250 |
| 100 | BHUNP | turn | async | 0.409 / 0.490 | 0.566 / 0.675 | 0.347 / 0.450 | 0.152 / 0.183 |
| 100 | BHUNP | turn | direct | 0.250 / 0.274 | 0.280 / 0.319 | 0.214 / 0.244 | 0.214 / 0.244 |
| 256 | 3BA | move | async | 0.840 / 1.096 | 1.075 / 1.473 | 0.644 / 0.763 | 0.345 / 0.398 |
| 256 | 3BA | move | direct | 0.749 / 0.852 | 0.805 / 0.913 | 0.532 / 0.666 | 0.532 / 0.666 |
| 256 | 3BA | turn | async | 0.837 / 1.077 | 1.204 / 1.542 | 0.660 / 0.783 | 0.350 / 0.405 |
| 256 | 3BA | turn | direct | 0.751 / 0.842 | 0.806 / 0.885 | 0.542 / 0.633 | 0.542 / 0.633 |
| 256 | UBE | move | async | 0.831 / 1.019 | 1.070 / 1.400 | 0.641 / 0.769 | 0.344 / 0.406 |
| 256 | UBE | move | direct | 0.752 / 0.917 | 0.794 / 0.889 | 0.531 / 0.690 | 0.531 / 0.690 |
| 256 | UBE | turn | async | 0.840 / 1.043 | 1.199 / 1.569 | 0.658 / 0.798 | 0.345 / 0.394 |
| 256 | UBE | turn | direct | 0.749 / 0.835 | 0.810 / 0.902 | 0.541 / 0.676 | 0.541 / 0.676 |
| 256 | BHUNP | move | async | 0.836 / 1.071 | 1.080 / 1.459 | 0.644 / 0.763 | 0.346 / 0.397 |
| 256 | BHUNP | move | direct | 0.751 / 0.919 | 0.800 / 0.922 | 0.529 / 0.629 | 0.529 / 0.629 |
| 256 | BHUNP | turn | async | 0.839 / 1.009 | 1.206 / 1.579 | 0.654 / 0.781 | 0.346 / 0.411 |
| 256 | BHUNP | turn | direct | 0.745 / 0.832 | 0.807 / 0.902 | 0.542 / 0.651 | 0.542 / 0.651 |

## Changes and limits

- The new solver indexes output by bone slot during link validation. Delivery verifies the generation and current pose, distributes independent blocks and finishes cross-block chains after their members are ready. The game thread still changes all Skyrim objects. The solver also groups collision bounds, combines shape preparation and runs disjoint chain constraints in parallel. Input packets reuse unchanged coefficients. Savings in total time include all of those changes.
- Settings were unchanged between 0.9.0 and 0.9.1. The harness checked that all six safeguards were active. Quality, contact count, chain geometry and actor counts stayed fixed. Speed tests measure routine turns. A separate 90-case test covers abrupt turns, rejected frames and recovery.
- The comparison used an Intel Core i9-14900K on Windows x64, MSVC /O2, AVX2, and separate C++ namespaces for the two archived builds and the current source. The original parallel CBPC reference is the existing private host library described in [the fixture notes](BENCHMARK-0.5.0.md). Its SHA-256 is 45c5d14b695f3901600a3541483cd1c9ef12644cfb5eaabb5627755766bc81a4. No third-party preset files were used.
- Seeds 1200, 1456, 1904 and 2721 each ran three shuffled blocks of 86 cases. Each case used 25 warmup and 75 measured steps. The 77,400 measured updates give 900 observations per individual case and 2,700 per pooled row. The p95 uses nearest rank. The changes CSV includes paired block comparisons. Small differences with mixed signs across blocks may be noise.
- Every recorded aggregate position and rotation was finite and positive. Direct and asynchronous solver aggregates agreed for each paired update. The hit count, aggregate translation and aggregate rotation of 0.9.1 matched 0.9.0 on every paired solver frame before delivery. These aggregate checks are separate from component-level pose tests.
- The harness waits for each submitted packet before posting the next. It excludes Skyrim scene access, mesh fitting, equipment checks, script callbacks, adaptive throttling, applying transforms and rendering. Delivery inputs are prepared outside the timer. Real scheduling, skipped updates and overlap with other game work can change results. No in-game FPS was measured.
- [Summary](BENCHMARK-0.9.1.csv), [changes](BENCHMARK-0.9.1-cost.csv) and [raw samples](BENCHMARK-0.9.1-raw.csv) use microseconds. Variants 080a3, 090, 091 and CBPC182 are the archived alpha 3, archived 0.9.0, new 0.9.1 and original reference. Delivery is zero for Direct and the original reference because they have no delayed pose delivery stage. The private runner is under build/cost091.

