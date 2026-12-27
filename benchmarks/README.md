# Kinetic Rig benchmarks

The [v0.9.15 3BA replay](CROWD-0.9.15.md) covers 10 to 255 NPCs plus the player. The 100-NPC outfit case adds 240 independent skirt bones on 30 NPCs.

The [crowd replay after v0.9.14](CROWD-AFTER-0.9.14.md) compares the optimized solver with the tagged release on identical inputs. It covers 32 to 256 actors and includes direct and asynchronous timing.

The [v0.9.9 comparison with CBPC 1.8.2](BENCHMARK-0.9.9.md) measures the time to finish one physics update on a single test PC. In the moving contact test, the default asynchronous mode took 10.5% less time at 10 characters, 36.5% less at 100 and 55.0% less at 256. These figures apply to v0.9.9. They do not predict Skyrim frame rates or current performance.

Each report explains its test setup. Follow the links in the reports for the available CSV data. Workloads changed between releases, so compare results within the same test.

| Version | Report |
| --- | --- |
| 0.9.15 | [3BA bodies and imported clothing](CROWD-0.9.15.md) |
| After 0.9.14 | [Solver and pose delivery in crowds](CROWD-AFTER-0.9.14.md) |
| 0.9.9 | [Crowds of 10, 100 and 256 characters](BENCHMARK-0.9.9.md) |
| 0.9.3 | [Movement and turns with 3BA](BENCHMARK-0.9.3.md) |
| 0.9.1 | [CPU performance and pose delivery](BENCHMARK-0.9.1.md) |
| 0.9.0 | [Cost of motion safeguards](BENCHMARK-0.9.0.md) |
| 0.7.0 | [CPU comparison with CBPC](BENCHMARK-0.7.0.md) |
| 0.6.0 | [CPU, GPU and combined processing](BENCHMARK-0.6.0.md) |
| 0.5.0 | [Spring and collision tests](BENCHMARK-0.5.0.md) and [simplified GPU physics](SIMPLER-GPU-0.5.0.md) |
| 0.4.0 | [Early GPU collision tests](BENCHMARK-0.4.0.md) |
