# How much does simpler GPU physics save?

These are paired tests of experimental shaders against the stock 0.5.0 FP32 release on an i9-14900K and RTX 4090. Production source and packages were left unchanged. The baseline uses the existing private replay of CBPC 1.8.2's general spring and collision calculations on the CPU. The experiments simplify Kinetic Rig's own math. They do not port CBPC to a GPU.

## Median microseconds per completed batch

All times include input preparation through availability of local output poses. Each row has its own parallel CPU control. The last column compares the combined shortcut with stock using pooled medians.

| API | Bones | CBPC | Stock | One step | Simple contacts | Both | Pass-through | Time saved |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| CUDA | 16 | 25.40 | 63.10 | 61.90 | 49.40 | 49.00 | 38.90 | 22.3% |
| CUDA | 160 | 63.50 | 123.65 | 122.80 | 107.35 | 106.90 | 70.80 | 13.5% |
| CUDA | 640 | 150.10 | 232.10 | 231.20 | 213.10 | 211.90 | 135.50 | 8.7% |
| Vulkan | 16 | 24.80 | 81.50 | 81.50 | 69.90 | 70.40 | 55.20 | 13.6% |
| Vulkan | 160 | 63.80 | 169.80 | 168.90 | 156.60 | 154.90 | 77.80 | 8.8% |
| Vulkan | 640 | 148.80 | 324.30 | 321.70 | 301.00 | 299.95 | 140.90 | 7.5% |

The four-step spring path contributes little to the gap. Simple contacts save more. At 640 bones the combined shortcut saved 20.2 µs on CUDA and 24.35 µs on Vulkan. Parallel CPU physics still completed sooner. The pass-through time alone exceeded the CPU result at 16 and 160 bones. This makes fixed GPU submission costs and data movement important targets for further work.

## Controls and limits

- Stock integrates linear and angular motion in four substeps at 60 Hz. One step uses the same integrator and one substep. Simple contacts replace each capsule with one sphere at its midpoint and retain only the deepest penetration. Both applies both changes. The grid, upload layout, dispatch count and readback sizes stay the same for each matched GPU case.
- The pass-through control removes spring integration, contact solving, volume transforms and hash construction. It retains input comparisons, staging, the same launch schedule, minimal device work, immediate polling and pose readback. It estimates overhead for this implementation. It cannot isolate transfer time or predict the cost of a redesigned pipeline.
- The moving replay has two source capsules and one receiver per bone. See [fixture details](BENCHMARK-0.5.0.md). The simple contact approximation keeps a hit on every target in this scene. It can miss contacts near a capsule end and ignore simultaneous pushes. The combined shortcut raised aggregate absolute displacement by about 4–4.5% and aggregate rotation matrix deviation from identity by about 4.8–4.9% across these sizes. These are ratios of summed components, not per-bone errors or a visual quality assessment.
- Three processes varied size order and shuffled engine order across eight blocks per backend. Each block used 20 warmups and 100 recorded updates per case, totaling 86,400 timed updates including controls. Every physics frame had all expected hits and finite nonzero motion after warmup. All GPU variants used identical submitted byte counts on measured frames. The combined shortcut beat the stock median in 22–24 of 24 matched blocks per case. GPU clocks were unmanaged, so use the stock numbers from this run for these comparisons. No Skyrim rendering or live skeleton updates were timed.
- [Summary data](SIMPLER-GPU-0.5.0.csv) includes p95 and paired block statistics. The private comparison programs and raw test files are in build/simpler. In the CSV, cpu is the parallel CBPC replay, full is the release, one changes only spring steps, sphere changes only contacts, simple changes both and copy is the pass-through.
