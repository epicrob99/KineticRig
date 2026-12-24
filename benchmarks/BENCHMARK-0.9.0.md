# Kinetic Rig 0.9.0 alpha safeguard overhead

All times are **milliseconds per physics update** on an Intel Core i9-14900K under Windows x64. Both Kinetic Rig versions used AVX2. Asynchronous remains the default. Results describe a standalone CPU replay. Actual game frame times also depend on scene updates, rendering, other mods and how often physics work overlaps those tasks.

**Main finding.** At 256 actors the configurable safeguards added 0.040 ms during movement and 0.103 ms during continuous turns in Asynchronous mode. The total increase from alpha 3 was 0.237 and 0.363 ms respectively. Turning the settings down leaves most of that increase in place. I recommend keeping the safeguards on. The next performance investigation should isolate the cost of validating and transferring delayed poses on the caller thread.

## How much time do the safeguards add?

This test uses each release's actual 3BA, UBE and BHUNP profile definitions. Each actor has 19 motion jobs, 8 source shapes, 19 receiver shapes and two three-bone chains at full detail. At 100 actors that is 1,900 bones and 2,700 shapes. At 256 it is 4,864 bones and 6,912 shapes. Totals include the player if present. All actors have motion enabled. They move vertically and make hand contacts. The turn case also rotates every actor continuously, up to about 3.4 degrees per step. It tests routine rotation handling, without deliberately triggering stale-pose rejection or recovery.

Each row pools equal numbers of observations for the three bodies. The table shows medians. Positive changes mean more time spent. The controls comparison is 0.9.0 defaults against the same solver with all seven settings at zero. This leaves mandatory pose validation, history storage, transfer and basic resets in place. The release comparison includes the full cost of those changes and any other solver differences since 0.8.0 alpha 3.

### Time to a completed result

| Actors | Scene | Mode | 0.8.0 alpha 3 | 0.9.0 zero | 0.9.0 default | Change vs zero | Change vs α3 |
|---|---|---|---|---|---|---|---|
| 100 | move | async | 0.453 | 0.529 | 0.540 | +0.011 (+2.1%) | +0.087 (+19.1%) |
| 100 | move | direct | 0.280 | 0.297 | 0.306 | +0.009 (+3.1%) | +0.026 (+9.2%) |
| 100 | turn | async | 0.455 | 0.555 | 0.600 | +0.045 (+8.1%) | +0.144 (+31.7%) |
| 100 | turn | direct | 0.280 | 0.297 | 0.314 | +0.017 (+5.7%) | +0.034 (+12.0%) |
| 256 | move | async | 0.903 | 1.100 | 1.140 | +0.040 (+3.6%) | +0.237 (+26.3%) |
| 256 | move | direct | 0.774 | 0.802 | 0.817 | +0.015 (+1.9%) | +0.042 (+5.5%) |
| 256 | turn | async | 0.903 | 1.163 | 1.266 | +0.103 (+8.8%) | +0.363 (+40.2%) |
| 256 | turn | direct | 0.772 | 0.801 | 0.829 | +0.028 (+3.4%) | +0.057 (+7.3%) |

### Asynchronous caller time, excluding worker wait

| Actors | Scene | Mode | 0.8.0 alpha 3 | 0.9.0 zero | 0.9.0 default | Change vs zero | Change vs α3 |
|---|---|---|---|---|---|---|---|
| 100 | move | async | 0.206 | 0.265 | 0.269 | +0.004 (+1.7%) | +0.063 (+30.5%) |
| 100 | turn | async | 0.208 | 0.295 | 0.330 | +0.035 (+11.8%) | +0.121 (+58.2%) |
| 256 | move | async | 0.437 | 0.588 | 0.601 | +0.014 (+2.3%) | +0.164 (+37.6%) |
| 256 | turn | async | 0.439 | 0.641 | 0.691 | +0.051 (+7.9%) | +0.252 (+57.4%) |

## Original CBPC 1.8.2 comparison

The original reference harness groups work in sets of 16 simulated bones. All three releases receive that same workload here. Each bone has two source capsules and one receiver. There are 1,600 bones and 4,800 shapes for 100 actors, or 4,096 bones and 12,288 shapes for 256. Every target made contact on every measured update. Each engine computes linear and angular springs, collision transforms, candidate filtering, response, history and local poses. Coordinates advance at 60 Hz with four integration substeps. The common fixture has no chain constraints or parent turns. Its results cannot be compared directly to the body-profile timings above.

Values are median / p95. Savings compare median time to completed CBPC work. Throughput uses the reciprocal time ratio. A positive saving means the Kinetic Rig result finished sooner.

| Actors | CBPC parallel | Mode | 0.8.0 alpha 3 | 0.9.0 default | Time saved vs CBPC | Throughput vs CBPC | 0.9.0 caller |
|---|---|---|---|---|---|---|---|
| 100 | 0.334 / 0.408 | async | 0.213 / 0.262 | 0.265 / 0.340 | 0.069 (20.5%) | +25.8% | 0.112 / 0.131 |
| 100 | 0.334 / 0.408 | direct | 0.167 / 0.223 | 0.178 / 0.215 | 0.156 (46.8%) | +88.1% | 0.178 / 0.215 |
| 256 | 1.121 / 1.279 | async | 0.617 / 0.800 | 0.747 / 0.873 | 0.374 (33.4%) | +50.1% | 0.309 / 0.351 |
| 256 | 1.121 / 1.279 | direct | 0.455 / 0.538 | 0.464 / 0.549 | 0.658 (58.7%) | +141.9% | 0.464 / 0.549 |

## Per-body results

Each cell is median / p95. The last column reports caller time for 0.9.0 defaults. For Direct this is the full duration.

| Actors | Body | Scene | Mode | 0.8.0 alpha 3 | 0.9.0 zero | 0.9.0 default | 0.9.0 caller |
|---|---|---|---|---|---|---|---|
| 100 | 3BA | move | async | 0.456 / 0.646 | 0.528 / 0.668 | 0.541 / 0.638 | 0.269 / 0.306 |
| 100 | 3BA | move | direct | 0.281 / 0.355 | 0.297 / 0.361 | 0.302 / 0.374 | 0.302 / 0.374 |
| 100 | 3BA | turn | async | 0.455 / 0.548 | 0.554 / 0.660 | 0.601 / 0.696 | 0.330 / 0.366 |
| 100 | 3BA | turn | direct | 0.279 / 0.341 | 0.295 / 0.355 | 0.318 / 0.434 | 0.318 / 0.434 |
| 100 | UBE | move | async | 0.451 / 0.532 | 0.529 / 0.615 | 0.539 / 0.637 | 0.269 / 0.305 |
| 100 | UBE | move | direct | 0.279 / 0.326 | 0.295 / 0.349 | 0.307 / 0.399 | 0.307 / 0.399 |
| 100 | UBE | turn | async | 0.455 / 0.569 | 0.555 / 0.634 | 0.599 / 0.684 | 0.329 / 0.368 |
| 100 | UBE | turn | direct | 0.281 / 0.336 | 0.298 / 0.362 | 0.308 / 0.380 | 0.308 / 0.380 |
| 100 | BHUNP | move | async | 0.453 / 0.545 | 0.529 / 0.626 | 0.539 / 0.625 | 0.268 / 0.298 |
| 100 | BHUNP | move | direct | 0.281 / 0.343 | 0.298 / 0.361 | 0.307 / 0.385 | 0.307 / 0.385 |
| 100 | BHUNP | turn | async | 0.456 / 0.646 | 0.555 / 0.655 | 0.600 / 0.698 | 0.330 / 0.371 |
| 100 | BHUNP | turn | direct | 0.281 / 0.325 | 0.299 / 0.370 | 0.316 / 0.411 | 0.316 / 0.411 |
| 256 | 3BA | move | async | 0.897 / 1.050 | 1.099 / 1.288 | 1.148 / 1.373 | 0.605 / 0.725 |
| 256 | 3BA | move | direct | 0.775 / 0.894 | 0.800 / 0.918 | 0.815 / 0.936 | 0.815 / 0.936 |
| 256 | 3BA | turn | async | 0.902 / 1.030 | 1.155 / 1.383 | 1.262 / 1.512 | 0.688 / 0.867 |
| 256 | 3BA | turn | direct | 0.770 / 0.914 | 0.802 / 0.904 | 0.827 / 1.068 | 0.827 / 1.068 |
| 256 | UBE | move | async | 0.903 / 1.061 | 1.110 / 1.325 | 1.138 / 1.368 | 0.601 / 0.738 |
| 256 | UBE | move | direct | 0.774 / 0.856 | 0.801 / 0.987 | 0.820 / 0.941 | 0.820 / 0.941 |
| 256 | UBE | turn | async | 0.904 / 1.054 | 1.153 / 1.393 | 1.266 / 1.529 | 0.694 / 0.874 |
| 256 | UBE | turn | direct | 0.770 / 0.908 | 0.801 / 0.879 | 0.827 / 0.926 | 0.827 / 0.926 |
| 256 | BHUNP | move | async | 0.907 / 1.073 | 1.095 / 1.307 | 1.134 / 1.388 | 0.600 / 0.744 |
| 256 | BHUNP | move | direct | 0.773 / 0.846 | 0.804 / 0.929 | 0.816 / 0.915 | 0.816 / 0.915 |
| 256 | BHUNP | turn | async | 0.904 / 1.060 | 1.182 / 1.473 | 1.268 / 1.547 | 0.693 / 0.858 |
| 256 | BHUNP | turn | direct | 0.777 / 0.909 | 0.801 / 0.893 | 0.830 / 0.987 | 0.830 / 0.987 |

## Test method and checks

- Four runs used seeds 1200, 1456, 1904 and 2721. Each ran three shuffled blocks of 86 cases. Each case had 25 warmups and 75 measured updates. The 77,400 timed updates give 900 observations per individual case and 2,700 per pooled body row. The p95 uses nearest rank. The cost CSV also shows the median paired block difference and how often the new result took longer. Small changes that vary in sign across blocks can be timing noise.
- The measurement used the archived 0.8.0 alpha 3 and 0.9.0 alpha source packages compiled side by side with MSVC /O2, with separate namespaces. Settings and profiles came from each FOMOD. The three body definitions were byte-identical across versions. No installed game or mod manager files were changed.
- The comparison reused the original private [general-bone CPU replay](BENCHMARK-0.5.0.md) with its parallel scheduler and 25-unit partition grid. The original.dll SHA-256 was 45c5d14b695f3901600a3541483cd1c9ef12644cfb5eaabb5627755766bc81a4. No third-party presets were read. The replay omits special deformation, armor queries, script and game callbacks. The two solvers have different equations and can produce different motion.
- Timing includes input staging and solving. Asynchronous also includes submission, collection, generation and target lookup, and in 0.9.0 the pose and chain checks at delivery. The turning test supplies a one-step change in orientation at delivery. Each packet finishes before the next submission. Caller time subtracts the wait from total elapsed time. Delivery-frame inputs are prepared outside timing. This measures a successful delivery, excluding skipped packets, live skeleton work, mesh fitting, per-actor discovery, adaptive limits and rendering.
- All aggregate translations and rotations were finite and positive. Direct and asynchronous results agreed on the solver's hit count and aggregate position and rotation checks for every paired frame before delivery. Each delivered pose passed its validity check. Aggregate checks do not establish identical motion between versions.
- The [default armor table](../assignments/00-Armor.ini) already ships in the FOMOD. Unarmored actors and clothing use the individual preset. Covered light armor selects Firm.ini and revealing light selects Medium.ini. Covered medium or heavy armor selects Off and revealing medium or heavy selects Firm.ini. Armor tests are separate from performance runs.
- Local runner files are under build/cost090. The private reference library stays outside the distribution. [Summary CSV](BENCHMARK-0.9.0.csv), [changes and block comparisons](BENCHMARK-0.9.0-cost.csv) and [raw samples](BENCHMARK-0.9.0-raw.csv) use microseconds. The raw variant names 080a3, 090off and 090 indicate the previous release, controls at zero and current defaults respectively.

