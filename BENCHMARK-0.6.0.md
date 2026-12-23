# Kinetic Rig 0.6.0 vs original CBPC 1.8.2

The direct AVX2 solver had the shortest median completion time in every moving-contact scene. The default worker queue kept most computation off the caller, with higher time to completion than CBPC at 160 bones. Forced CPU + GPU execution and GPU-only execution took longer than the original parallel CPU control throughout this sweep.

## Full moving-contact replay

Times are median / p95 microseconds from shared pose input to a complete output on the host. The queued column includes waking the worker and collecting the finished pose. Caller time includes input preparation, submission and successful collection, excluding the wait. It does not include game operations. The default settings use CPU FP32 throughout the tested range. Both installer selections therefore exercise the same worker path and are pooled in the queued column.

| Bones / shapes | CBPC parallel | Direct CPU | Queued Adaptive | Caller median | Direct time saved | Queued time saved |
|---|---:|---:|---:|---:|---:|---:|
| 16 / 48 | 24.10 / 30.30 | 6.80 / 9.60 | 9.80 / 38.60 | 1.10 | +71.8% | +59.3% |
| 160 / 480 | 62.20 / 77.70 | 47.10 / 59.70 | 92.40 / 150.70 | 8.20 | +24.3% | -48.6% |
| 640 / 1,920 | 149.85 / 189.30 | 84.50 / 118.00 | 101.60 / 146.70 | 20.90 | +43.6% | +32.2% |
| 1,024 / 3,072 | 218.05 / 271.30 | 119.80 / 140.80 | 143.20 / 185.50 | 32.00 | +45.1% | +34.3% |

Use Asynchronous=0 and Execution=CPU for direct execution. The shipped Asynchronous=1 permits work to continue while the game prepares another frame. A finished asynchronous pose becomes visible on a later eligible update. The replay collects each completion immediately and does not model presentation delay or measure game FPS. Positive time saved is 100 × (1 − new / original). Throughput change in the CSV is 100 × (original / new − 1).

## GPU and split controls

Medians in microseconds with the same moving inputs. Split assigns half the bones to each processor and keeps all collision sources visible to both. Standard CUDA disables cooperative dispatch. At 16 bones the ordinary small-batch kernel already completes the work in one dispatch.

| Bones | CUDA 0.5.0 | CUDA 0.6.0 | Standard CUDA 0.6.0 | Split CUDA | Vulkan 0.5.0 | Vulkan 0.6.0 | Split Vulkan |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 16 | 94.70 | 83.70 | 83.30 | 66.50 | 112.55 | 102.75 | 99.10 |
| 160 | 190.00 | 146.65 | 163.30 | 144.80 | 293.20 | 240.80 | 230.00 |
| 640 | 402.25 | 280.10 | 257.25 | 206.40 | 501.65 | 355.20 | 368.95 |
| 1,024 | 581.90 | 386.35 | 366.60 | 376.65 | 596.55 | 441.50 | 427.75 |

The cooperative kernel was exercised from 160 bones upward in the full CUDA runs. It did not consistently beat standard launches. Set ResidentCUDA=0 to compare on your machine. GPU clocks were unmanaged. Run medians vary substantially, so small differences are inconclusive. At 640 moving bones the GPU-only input size fell from 204,848 to 81,968 bytes. This fixture primarily moves origins. Rotation changes still use full transform updates.

## Additional controls

Median microseconds for the direct solvers and the pooled Adaptive queue.

| Scene | Bones | CBPC | CPU | Queued | CUDA | Vulkan | Split CUDA | Split Vulkan |
|---|---:|---:|---:|---:|---:|---:|---:|
| 25% moving | 16 | 24.20 | 6.00 | 9.70 | 93.05 | 110.80 | 79.20 | 103.90 |
| 25% moving | 160 | 61.85 | 48.80 | 91.20 | 161.95 | 186.85 | 152.25 | 171.75 |
| 25% moving | 640 | 143.20 | 82.30 | 105.00 | 283.40 | 367.85 | 266.35 | 365.35 |
| Springs only | 16 | 5.50 | 2.30 | 5.30 | 44.35 | 90.65 | 47.75 | 87.45 |
| Springs only | 160 | 15.95 | 14.50 | 26.20 | 64.65 | 103.35 | 72.05 | 106.45 |
| Springs only | 640 | 41.00 | 40.10 | 60.70 | 120.05 | 149.60 | 104.80 | 139.20 |

## Method and limitations

- Intel Core i9-14900K, NVIDIA RTX 4090, Windows x64, FP32, AVX2 detected. Four processes varied size and scene order, with four randomized blocks per case and process. Each block had 20 warmups and 100 timed updates. There are 1,600 samples per variant and case, 176,000 in total. P95 uses the nearest rank.
- The [original fixture and timing boundaries](BENCHMARK-0.5.0.md) are retained. Every moving-contact node has one receiver and two source capsules, grouped in 16-node clusters. Four substeps per 60 Hz update integrate linear and angular springs. Both engines transform shapes, find and resolve contacts, smooth results, preserve history and return translations and rotations. No simplified sphere-only approximation is active. No XPBD chains are present in the timing fixture. The 1,024-bone crowd is an added stress case. The default automatic split above this size is an adjustable policy, with no measured crossover established.
- CBPC is the original parallel general-bone solver math replayed in the private source harness with eight two-bone groups per cluster. Kinetic Rig uses its release solver libraries. No third-party presets are read. All engines exclude live skeleton access, actor discovery, script events, mesh fitting, special anatomical paths, game locks, rendering and final scene writes. Spring formulations and contact behavior differ across engines. This is a matched calculation workload, not a comparison of two running Skyrim plugins.
- Direct GPU measurements poll to completion as in the earlier replay. In game the solver can block on a driver fence instead. The queue test times one input through worker completion before posting the next. It measures latency, not two-frame throughput. The active caller interval omits waiting for readiness, unsuccessful polls and Skyrim work. Each GPU or split run includes transfers. Neither warmup nor initialization is timed.
- Every timed update reported finite nonzero aggregate translation and rotation, full hit counts on contact scenes and zero hits without shapes. Matched Kinetic Rig aggregate output differences were below 0.002 relative to CPU. A separate test compared each pose row through ownership changes and a chain spanning the split. Live gameplay, AVX-512 hardware, AMD and Intel GPU performance remain unverified.

[Summary CSV](BENCHMARK-0.6.0.csv) · [Raw timings](BENCHMARK-0.6.0-raw.csv)

Scene 1 moves every node with contacts. Scene 2 moves one quarter. Scene 0 removes all shapes. The two queued labels identify the selected graphics API, even though these cases ran on CPU. The active_us field is collected only for queued cases. The private runner under build/compare060 uses the retained CPU replay and 0.5.0 wrapper DLLs. It is excluded from both release archives.
