# Crowd replay after v0.9.14

Compared with [v0.9.14](https://github.com/epicrob99/KineticRig/commit/1217136390995b66c8d18397b06f10e2911c98d8), median time to finish an update fell **10.3% in direct mode** and **2.2% in asynchronous mode** across equally represented crowd sizes. All 38,400 optimized samples matched the baseline contact counts and pose checksums.

Each cell shows the median and 95th percentile in microseconds per update. Lower is faster. Async total includes the wait for a worker result. Async caller excludes that wait.

| Actors | Direct before | Direct after | Async total before | Async total after | Async caller before | Async caller after |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 32 | 103.0 / 124.3 | 90.4 / 103.5 | 148.1 / 174.0 | 142.8 / 182.4 | 67.2 / 76.0 | 68.6 / 79.1 |
| 64 | 171.7 / 277.0 | 152.9 / 225.6 | 237.5 / 277.9 | 223.9 / 274.2 | 126.4 / 141.9 | 126.9 / 142.2 |
| 101 | 260.6 / 291.1 | 234.8 / 266.6 | 370.8 / 490.7 | 362.4 / 485.6 | 195.9 / 224.1 | 194.2 / 224.1 |
| 128 | 319.5 / 358.0 | 295.9 / 336.8 | 481.7 / 581.0 | 472.4 / 566.3 | 249.2 / 282.5 | 242.3 / 274.3 |
| 256 | 613.5 / 734.7 | 586.7 / 686.6 | 718.5 / 834.0 | 686.0 / 817.3 | 407.2 / 446.6 | 392.8 / 432.6 |
| All | 263.3 / 638.1 | 236.2 / 609.8 | 370.9 / 747.9 | 362.7 / 712.7 | 196.1 / 420.5 | 194.6 / 406.5 |

The 32-actor asynchronous p95 increased 4.8%. Median caller time rose by 1.4 µs at 32 actors and 0.5 µs at 64. Small timing differences can vary with scheduling. This synthetic replay omits Skyrim actor selection, skeleton traversal, scene writes and rendering. It cannot establish an FPS gain.

## Method

Both Windows x64 Release builds used MSVC 19.52 and AVX2 on the same PC. The [replay](../tests/crowd.cpp) stages 19 moving bones, eight collision sources, 19 receivers and two chains per actor at a simulated 60 Hz. It measures staging, solving, result checks and, in asynchronous mode, queueing and pose delivery. Every run covers 3BA and UBE, with and without hand contact.

Each case has three shuffled blocks. Each block discards 30 warm-up steps and measures 80 steps. The run order was baseline, optimized, optimized, baseline, optimized, baseline, baseline, optimized. Each table row pools 3,840 samples per mode and build at that crowd size. The overall row pools the individual timings across sizes. The [per-run CSV](CROWD-AFTER-0.9.14.csv) shows results by body and scene. Its percentiles are separate summaries and cannot be averaged to reproduce the pooled percentiles.

## Repeat a comparison

Build the optional `crowd` target with `cmake --build <build-directory> --config Release --target crowd` for each revision. Run the current script from the repository root with distinct output directories. Substitute the paths to the two executables.

```powershell
python tests/crowd.py build/before/Release/crowd.exe --output build/replay-before
python tests/crowd.py build/after/Release/crowd.exe --output build/replay-after --compare build/replay-before/samples.csv
```

The script creates a fresh fixture using the current profiles, presets and defaults for both runs. It writes `samples.csv` and `summary.csv`, checks paired direct and asynchronous results, and fails on missing samples, duplicates or mismatched contact counts and checksums.
