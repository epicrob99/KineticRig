# Kinetic Rig 0.9.9 performance at 10, 100 and 256 actors

Kinetic Rig 0.9.9 used **10.5%, 36.5% and 55.0% less median time** than parallel CBPC 1.8.2 on the same moving capsule workload, in order of increasing crowd size. At 10 actors the difference was just 6.6 microseconds, and the 95th percentiles were nearly identical. At 100 and 256 actors, 0.9.9 finished sooner in all 24 paired blocks.

**The default async path stayed close to 0.9.5.** At 100 and 256 actors the matched medians differed by less than 1%. With the releases' own 3BA profiles, all six async medians were within 1.2%. This measures steady-state physics on one Windows PC. Skyrim frame times, first-time binding, preset assignment and mesh inspection require separate in-game tests.

Times show **median / 95th percentile in milliseconds per completed update**. Lower is better. Changes use unrounded medians, with negative percentages indicating less time for 0.9.9. A win means a lower median within the same randomized block. Each size counts all simulated actors. In Skyrim the 256-actor cap includes the player.

## Common workload with continuous contact

Each actor has 16 moving bones, 32 moving source capsules and 16 receiving capsules. All targets registered hits in every measured update. At 256 actors that is 4,096 moving bones and 12,288 capsules. The input trajectories and contact workload are shared. Each engine uses its own integrator and scheduler.

### Asynchronous, the Kinetic Rig default

| Actors | CBPC 1.8.2 | KR 0.9.5 | KR 0.9.9 | vs 0.9.5 | vs CBPC | Wins vs CBPC |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10 | 0.0629 / 0.0805 | 0.0582 / 0.0781 | 0.0563 / 0.0800 | -3.3% | -10.5% | 20/24 |
| 100 | 0.3354 / 0.4342 | 0.2134 / 0.2945 | 0.2131 / 0.2972 | -0.1% | -36.5% | 24/24 |
| 256 | 1.1295 / 1.3540 | 0.5117 / 0.6723 | 0.5087 / 0.6679 | -0.6% | -55.0% | 24/24 |

The timer includes staging, submission, waiting for the worker, receiving the result and pose delivery. Each update finishes before the next starts. In Skyrim the worker can overlap other tasks. CBPC uses its original parallel path in both tables.

### Direct

| Actors | CBPC 1.8.2 | KR 0.9.5 | KR 0.9.9 | vs 0.9.5 | vs CBPC | Wins vs CBPC |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10 | 0.0629 / 0.0805 | 0.0412 / 0.0513 | 0.0399 / 0.0501 | -3.2% | -36.6% | 24/24 |
| 100 | 0.3354 / 0.4342 | 0.1637 / 0.2345 | 0.1866 / 0.2454 | +14.0% | -44.4% | 24/24 |
| 256 | 1.1295 / 1.3540 | 0.3782 / 0.4813 | 0.3761 / 0.4629 | -0.5% | -66.7% | 24/24 |

## Release profiles

Both versions used the FOMOD **Accept defaults** choices. Each actor runs at full detail, weight 50, without armor or third-party overrides. Hands move in both scenes. Turning adds rotation with a one-step change of orientation at async delivery. Each 3BA actor has 19 moving bones, eight source shapes, 19 receivers and two chest chains. The HIMBO test enables all 11 weighted helpers, eight source shapes and 11 receivers. Only 0.9.9 has the native HIMBO profile here.

The releases use different hand and forearm capsules. For 256 moving 3BA actors the median number of bones registering contact was 760 in 0.9.5 and 613.5 in 0.9.9. These synthetic poses do not measure in-game collision accuracy. Use the common workload above to compare equal hit counts.

### Asynchronous

| Actors | Motion | 3BA 0.9.5 | 3BA 0.9.9 | 3BA change | 3BA wins vs 0.9.5 | HIMBO 0.9.9 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10 | move | 0.0760 / 0.1152 | 0.0752 / 0.1116 | -1.1% | 14/24 | 0.0602 / 0.1134 |
| 10 | turn | 0.0846 / 0.1366 | 0.0856 / 0.1390 | +1.2% | 6/24 | 0.0782 / 0.1286 |
| 100 | move | 0.3133 / 0.4639 | 0.3098 / 0.4620 | -1.1% | 15/24 | 0.1811 / 0.2472 |
| 100 | turn | 0.3449 / 0.4824 | 0.3481 / 0.4937 | +0.9% | 13/24 | 0.1904 / 0.2632 |
| 256 | move | 0.6377 / 0.7869 | 0.6376 / 0.7861 | -0.02% | 15/24 | 0.4255 / 0.5633 |
| 256 | turn | 0.6520 / 0.8025 | 0.6503 / 0.7927 | -0.3% | 13/24 | 0.4378 / 0.5716 |

### Direct

| Actors | Motion | 3BA 0.9.5 | 3BA 0.9.9 | 3BA change | 3BA wins vs 0.9.5 | HIMBO 0.9.9 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10 | move | 0.0521 / 0.0716 | 0.0543 / 0.0738 | +4.2% | 12/24 | 0.0326 / 0.0520 |
| 10 | turn | 0.0473 / 0.0719 | 0.0598 / 0.0767 | +26.4% | 11/24 | 0.0322 / 0.0488 |
| 100 | move | 0.2117 / 0.2499 | 0.2101 / 0.2487 | -0.8% | 14/24 | 0.1290 / 0.2428 |
| 100 | turn | 0.2156 / 0.2615 | 0.2144 / 0.2561 | -0.6% | 16/24 | 0.1338 / 0.2509 |
| 256 | move | 0.5270 / 0.7039 | 0.5251 / 0.6829 | -0.4% | 13/24 | 0.2943 / 0.3571 |
| 256 | turn | 0.5375 / 0.6626 | 0.5370 / 0.7259 | -0.1% | 11/24 | 0.3061 / 0.3882 |

### Checking two unusual Direct results

Two pooled increases in the first run shrank substantially when comparing medians within blocks. I repeated those cases in four fresh processes, alternating which version ran first across 64 paired blocks per case. The table keeps the repeat separate from the main sample. Neither large increase reproduced consistently.

| Direct case | Initial change | Initial median paired change | Repeat 0.9.5 median | Repeat 0.9.9 median | Repeat median paired change | 0.9.9 wins |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10 turning 3BA | +26.4% | +1.38% | 0.0612 ms | 0.0610 ms | +0.40% | 29/64 |
| 100 common | +14.0% | +3.42% | 0.1651 ms | 0.1645 ms | +0.02% | 31/64 |

## Async time on the calling thread

This subtracts the explicit wait interval from each update. It includes capture from the prepared records, queue operations and delivery. It excludes Skyrim's other main-thread work. The completion tables already include this time.

| Actors | Rig | Motion | 0.9.5 caller | 0.9.9 caller |
| ---: | ---: | ---: | ---: | ---: |
| 10 | MATCHED | move | 0.0106 / 0.0165 | 0.0101 / 0.0158 |
| 10 | 3BA | move | 0.0196 / 0.0255 | 0.0194 / 0.0260 |
| 10 | 3BA | turn | 0.0284 / 0.0368 | 0.0289 / 0.0393 |
| 10 | HIMBO | move | — | 0.0133 / 0.0248 |
| 10 | HIMBO | turn | — | 0.0194 / 0.0388 |
| 100 | MATCHED | move | 0.0690 / 0.0872 | 0.0692 / 0.0935 |
| 100 | 3BA | move | 0.1413 / 0.1851 | 0.1417 / 0.1794 |
| 100 | 3BA | turn | 0.1497 / 0.1874 | 0.1501 / 0.1970 |
| 100 | HIMBO | move | — | 0.0864 / 0.1091 |
| 100 | HIMBO | turn | — | 0.0913 / 0.1114 |
| 256 | MATCHED | move | 0.1810 / 0.2368 | 0.1810 / 0.2211 |
| 256 | 3BA | move | 0.3588 / 0.4288 | 0.3589 / 0.4251 |
| 256 | 3BA | turn | 0.3581 / 0.4234 | 0.3566 / 0.4235 |
| 256 | HIMBO | move | — | 0.2341 / 0.2866 |
| 256 | HIMBO | turn | — | 0.2419 / 0.2938 |

## Reproduction and limits

- Windows x64, Intel Core i9-14900K. Both Kinetic Rig builds use their respective 0.9.5 and 0.9.9 release source archives, MSVC /O2 and AVX2, linked in separate namespaces in one runner. Simulation advances at 1/60 second per update. All actors stay active with distance and adaptive budget reductions bypassed.
- The original CBPC 1.8.2 CPU replay uses the retained host build of the original update, collision, hashing and partition code. It uses nested parallel source publication and eight groups of two bones per actor. Host objects replace Skyrim nodes and the fixture skips engine lookups and callbacks. SHA-256 of the private host DLL is `45c5d14b695f3901600a3541483cd1c9ef12644cfb5eaabb5627755766bc81a4`.
- Six processes used seeds 1200, 1456, 1904, 2721, 3210 and 4237. Each ran four blocks randomizing case and implementation order. Each of 51 configurations had 30 warmups and 100 measured updates per block, for 2,400 samples per configuration and **122,400 measured updates** overall. The follow-up used seeds 5200, 5456, 5904 and 6721 and added **25,600** separately reported updates. Medians pool updates unless specified. The 95th percentile uses nearest rank. Repeated deterministic trajectories measure timing variation on this host.
- Every measured frame had contact and finite, positive aggregate translation and rotation. Direct and async aggregates agreed before delivery for each Kinetic Rig version. Both versions also agreed on those aggregates in the common test. This does not establish visual equivalence between engines.
- Excluded work includes initialization, reading settings, binding, actor selection, regional rule evaluation during assignment, mesh fitting, equipment changes, preparing delivery inputs, writing to the game scene, scripts, other physics mods and rendering. This replay cannot predict FPS.

[Summary](BENCHMARK-0.9.9.csv) · [Paired comparisons](BENCHMARK-0.9.9-cost.csv) · [Raw updates](BENCHMARK-0.9.9-raw.csv) · [Direct repeat](BENCHMARK-0.9.9-recheck.csv)

CSV times are microseconds. The local replay scripts are in `build/cost099`. The results archive contains only this report and four CSV files.
