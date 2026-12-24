# Kinetic Rig 0.5.0 and original CBPC 1.8.2

Parallel CBPC completed the shared spring and collision workload sooner at every tested size. The clearest gain over Kinetic Rig 0.4.0 was Vulkan at high node counts. GPU timings varied considerably by process. Treat small differences as inconclusive.

These are host replays of general bone physics. Both engines produce local positions and rotation matrices. This comparison cannot establish game FPS, main-thread savings during asynchronous gameplay, parity of special deformation features or identical motion.

## Moving springs and contacts

All targets move. Each time is the pooled median / 95th percentile in microseconds per completed update. The CPU baseline uses parallel actor and bone groups. Serial execution is a control.

| Nodes / shapes | CBPC parallel | CBPC serial | CUDA 0.5.0 | Vulkan 0.5.0 |
|---|---:|---:|---:|---:|
| 16 / 48 | 24.70 / 40.90 | 13.20 / 24.00 | 66.50 / 126.50 | 103.35 / 202.80 |
| 160 / 480 | 63.10 / 83.20 | 136.20 / 230.10 | 124.20 / 226.10 | 236.80 / 512.50 |
| 640 / 1,920 | 147.70 / 190.10 | 563.90 / 971.40 | 247.60 / 464.50 | 495.45 / 917.70 |

Positive extra time means Kinetic Rig took longer. The time difference uses the CPU median as the denominator. Throughput change is 100 × (CPU time / GPU time − 1). Negative throughput means fewer completed updates per second.

| Nodes | Backend | Extra µs | Extra time | Throughput change |
|---:|---|---:|---:|---:|
| 16 | cuda | 41.80 | +169.2% | -62.9% |
| 16 | vulkan | 78.65 | +318.4% | -76.1% |
| 160 | cuda | 61.10 | +96.8% | -49.2% |
| 160 | vulkan | 173.70 | +275.3% | -73.4% |
| 640 | cuda | 99.90 | +67.6% | -40.3% |
| 640 | vulkan | 347.75 | +235.4% | -70.2% |

## Release comparison and controls

Medians in microseconds. A positive saving is 100 × (1 − 0.5.0 time / 0.4.0 time). Both GPU versions used the same driver API per comparison. The last column counts processes where each 0.5.0 backend had a lower median than its 0.4.0 counterpart.

| Scene | Nodes | CBPC parallel | CUDA 0.4 → 0.5 | Saved | Vulkan 0.4 → 0.5 | Saved | CUDA / Vulkan wins out of 6 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Moving contacts | 16 | 24.70 | 76.20 → 66.50 | +12.7% | 105.85 → 103.35 | +2.4% | 5 / 5 |
| Moving contacts | 160 | 63.10 | 123.70 → 124.20 | -0.4% | 320.90 → 236.80 | +26.2% | 2 / 6 |
| Moving contacts | 640 | 147.70 | 253.90 → 247.60 | +2.5% | 985.00 → 495.45 | +49.7% | 4 / 6 |
| 25% moving | 16 | 24.25 | 72.50 → 71.20 | +1.8% | 130.70 → 117.10 | +10.4% | 1 / 6 |
| 25% moving | 160 | 62.10 | 130.70 → 118.90 | +9.0% | 315.45 → 212.60 | +32.6% | 6 / 6 |
| 25% moving | 640 | 145.35 | 260.00 → 235.45 | +9.4% | 1041.35 → 445.10 | +57.3% | 6 / 6 |
| Springs only | 16 | 5.50 | 42.80 → 41.00 | +4.2% | 93.30 → 79.70 | +14.6% | 3 / 6 |
| Springs only | 160 | 15.70 | 64.50 → 57.40 | +11.0% | 232.55 → 93.50 | +59.8% | 6 / 6 |
| Springs only | 640 | 42.90 | 118.10 → 90.60 | +23.3% | 722.10 → 134.05 | +81.4% | 6 / 6 |

For 640 moving nodes with contacts, input per update fell from 573,472 to 204,848 bytes (64.3%). Moving one in four cut it to 51,248 bytes (91.1%). The 40,960-byte pose readback remained constant. These are submitted input sizes, excluding driver overhead. Unchanged inputs still advance the simulation.

## Reproduction and scope

* Windows x64, i9-14900K, RTX 4090, NVIDIA driver 621.47, GPU index 0. Six separate processes rotated scene order and varied size order. Each shuffled engine order for five blocks per case. Every block used 20 warmups then 100 timed frames, giving 3,000 measurements per cell and 162,000 total. GPU clocks were unmanaged. Process-level medians are in the CSV. Avoid interpreting small differences as consistent speedups.
* Each block replays the same 120 deterministic 60 Hz inputs, with four spring integration steps for both translation and rotation per update. History persists after initialization. Clusters contain 16 nodes at six-unit spacing, 120 units between cluster origins. Each node has two source capsules and one receiver of radius one and segment length two. Target and source positions follow phase-shifted sinusoids at 1.6 Hz and its harmonic with identity parent rotations and unit scales. Sparse inputs keep three of four nodes and their sources fixed. All nodes still run. The springs-only control removes all shapes.
* Start timing after generating shared input coordinates. Include per-engine input preparation, collider transforms, spatial indexing and queries, contact tests, resolution, smoothing, translation and angular integration, history and final local poses. GPU timing includes comparing the cached data, uploading, dispatching, polling to completion and copying poses back. Exclude initial allocation, profile binding, actor selection, sampling the live skeleton or mesh, game locks, scene writes, Papyrus, rendering and post-run validation. This measures latency to available output. The game normally consumes the output later.
* The private CPU harness compiles the original general update math from Thing.cpp, Collision.cpp narrow phase, hash.cpp and the original partition routines with MSVC /O2. Host objects replace game nodes. The fixture feeds valid candidates directly to IsItColliding, skipping engine object lookups and event callbacks. Sources use the nested parallel scheduler, then eight groups of two bones per actor. The grid uses 25 units. There are no ground, armor, special anatomical, event or exclusion paths in this fixture. No third-party presets are read. This is a source-based replay, not execution of the original plugin in Skyrim.
* The release rig libraries use FP32, four-contact capacity, no XPBD chains, a 24-unit hash for larger scenes, and adaptive dispatch in 0.5.0. Both engines use nonzero spring, damping and rotation coefficients, zero gravity and matched travel limits. Kinetic Rig uses 190 stiffness and 18 damping. The CPU fixture scales them to 190 × 4 / 240² and 18 / 240 in its tick convention. The integrators, rotating contact geometry and smoothing differ. The workload is matched at input and output boundaries. Physical equivalence is not assumed.
* All measured updates had finite nonzero aggregate translation and rotation. Every contact frame produced hits on all targets, and the springs-only runs produced none. Kinetic Rig 0.4.0 and 0.5.0 recorded aggregate pose differences below 0.005 per matched frame on each backend. The release tests separately compare per-node poses against full uploads. These checks do not imply equal visual behavior between engines.

[Summary and individual process medians](BENCHMARK-0.5.0.csv) · [Raw timings](BENCHMARK-0.5.0-raw.csv)

Raw scene 1 denotes moving contacts, 2 denotes one quarter moving, and 0 denotes springs only. Translation sums absolute position components. Rotation sums absolute matrix differences from identity. CPU upload is zero. The private runner under build/fullbench/repeat.ps1 requires the local original source tree, local SDK libraries, retained 0.4.0 rig library and the current Release build. It writes a new replay directory. Neither release archive includes the comparison harness or third-party code from the original solver.
