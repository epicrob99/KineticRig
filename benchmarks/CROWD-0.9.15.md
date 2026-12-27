# v0.9.15 crowd replay with 3BA and imported clothing

With 100 NPCs plus the player and 30 NPCs wearing simulated skirts, median update time fell **13.1% in asynchronous mode** and **8.5% in direct mode** compared with the preceding main branch. The savings were 45.65 µs and 17.10 µs respectively. These are host replay timings. Live Skyrim frame rates remain unmeasured.

## 100 NPCs plus the player

All times are microseconds per update. Lower is faster.

| Workload | Median before | Median v0.9.15 | Reduction | p95 before | p95 v0.9.15 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 30 skirts, async total | 349.25 | 303.60 | 13.1% | 545.42 | 452.45 |
| 30 skirts, async caller | 175.80 | 154.30 | 12.2% | 242.03 | 216.09 |
| 30 skirts, direct | 201.40 | 184.30 | 8.5% | 297.40 | 291.11 |
| Body only, async total | 314.55 | 281.15 | 10.6% | 472.32 | 435.51 |
| Body only, direct | 191.95 | 178.30 | 7.1% | 323.31 | 282.81 |

The clothed crowd averaged 1,017.67 spring integrations per update across 2,159 active bones, a **52.9% reduction**. All poses still pass through staging, safety checks and delivery. The scheduler blends the skipped steps. All actors moved in this replay, so these savings do not depend on idle sleep.

**Motion tradeoff.** The aggregate pose check for the player and nearby actors matched on every measured frame. This check combines squared offsets, contact depth and rotation trace. Across the entire crowd, root mean square body displacement fell from 0.128635 to 0.126645 game units (1.5%). Skirt displacement fell from 0.08753 to 0.07905 (9.7%). Contact-positive bones averaged 147.51 before and 147.52 after. To keep independent clothing at full rate, set ClothMediumHz, ClothFarHz and ClothBehindHz to zero in [crowd performance settings](../REFERENCE.md#crowd-performance). That override has a different cost.

**Other sizes.** Median async total improved in all tested cases. The direct median with two skirts on 10 NPCs was unchanged. Direct p95 rose from 51.60 to 71.31 µs for 10 NPCs with skirts, from 129.90 to 159.02 µs for 50 NPCs with skirts, and from 602.32 to 715.60 µs for 255 NPCs without skirts.

## Setup and scope

The [replay](../tests/clothing.cpp) uses the shipped 3BA profile, the Kinetic Rig CBPC importer, eight named skirt springs per equipped NPC and synthetic moving targets at 60 Hz. Every actor moves vertically and has animated hands. At 100 NPCs the player and 20 NPCs receive full detail, 30 run at 30 Hz, 40 run at 15 Hz and 10 behind the camera run at 10 Hz. The poses remain available every frame. The optional crowd pause stayed off. The 900-unit contact range includes the near and medium tiers on both builds. The distance tiers stay fixed, with no runtime budget pressure.

The 101 characters have 1,919 body jobs and 240 independent skirt jobs. A skirt here is a generated CBPC configuration imported as eight independent spring rules. An outfit weighted only to the existing body bones adds no jobs. The replay also covers 10, 50 and 255 NPCs plus the player, with and without skirts. See the [full results](CROWD-0.9.15.csv) for actual outfit counts at each size.

Timings cover staging the animation and shapes, solving, and any queue and delivery work. Async total includes waiting for one worker result before projecting it onto the next frame. Async caller time excludes the wait. Skyrim usually overlaps the worker with other work. The replay excludes actor selection, inspection, mesh fitting, engine skeleton traversal, scene writes, rendering and external FSMP simulation. It cannot measure Skyrim FPS or establish a speedup for those excluded operations.

## Method

Both binaries used the same replay source and inputs on an Intel Core i9-14900K with MSVC 19.52, x64 Release and AVX2. The baseline used the headers and static library from [27c442c](https://github.com/epicrob99/KineticRig/commit/27c442c06f4f8c250786f2890bbb3a7318cc1190), the previous optimized main branch. Four paired runs alternated which build went first. Each run shuffled the 16 cases in three blocks. Each block discarded 60 warm-up frames and measured 120 updates. Each reported case pools 1,440 samples per build. The p95 uses inclusive linear interpolation. Timing varies with background load and worker scheduling.

## Repeat the comparison

Build the earlier commit in a separate checkout with matching dependencies and the same Release settings. Point the current CMake configuration at that checkout's source directory and library. Run these commands from the current project root, replacing the example paths as needed.

```powershell
cmake -S . -B build/0915 -DKR_BASELINE_SOURCE=E:/baseline/src -DKR_BASELINE_LIBRARY=E:/baseline/build/Release/rig.lib
cmake --build build/0915 --config Release --target clothing_baseline clothing
python tests/clothing.py --bin build/0915/Release --pairs 4
```

The [driver](../tests/clothing.py) writes individual samples and a summary under `build/0915/clothing`. Pass `--summarize` to check and summarize the same raw samples again. Each case must have the expected body and garment counts, finite output, hand contacts and nonzero garment motion after startup. The driver checks near-pose aggregates across builds and checks repeatability of activity and displacement within each build.
