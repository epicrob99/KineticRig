"""Run the optional crowd target and check direct, async and baseline results."""
import argparse
import csv
import math
import shutil
import statistics
import subprocess
import tempfile
from collections import defaultdict
from itertools import product
from pathlib import Path


def replay(binary, output):
    # Keep the original executable's relative input path for before/after runs.
    # A private working directory prevents old profiles from affecting a replay.
    with tempfile.TemporaryDirectory() as work:
        root = Path(work) / "build/crowd091/SKSE/Plugins/KineticRig"
        rigs = root / "Rigs"
        rigs.mkdir(parents=True)
        for path in Path("profiles").glob("*.ini"):
            shutil.copy2(path, rigs)
        shutil.copytree("presets", root / "Presets")
        shutil.copy2("settings/KineticRig.ini", root / "Defaults.ini")
        with output.open("wb") as stdout:
            subprocess.run([binary.resolve(strict=True)], cwd=work, stdout=stdout, check=True)


def read_samples(path):
    times = defaultdict(list)
    results = {}
    with path.open(newline="") as source:
        for row in csv.DictReader(source):
            case = int(row["actors"]), row["body"], row["scene"], row["mode"]
            key = (*case, int(row["block"]), int(row["step"]))
            if key in results or row["simd"] not in ("AVX2", "Scalar", "AVX-512"):
                raise ValueError(f"Invalid sample {key} in {path}")
            results[key] = row["hits"], row["checksum"]
            times[case].append(tuple(float(row[k]) for k in ("total_us", "caller_us", "hits")))
    cases = product((32, 64, 101, 128, 256), ("3ba", "ube"), ("clear", "touch"))
    for case, block, step in product(cases, range(1, 4), range(30, 110)):
        direct = results.get((*case, "direct", block, step))
        if direct is None or direct != results.get((*case, "async", block, step)):
            raise ValueError(f"Missing or unequal results for {case}, block {block}, step {step} in {path}")
    if len(results) != 9600:
        raise ValueError(f"Unexpected extra samples in {path}")
    return times, results


def stats(samples):
    return [value for series in zip(*samples)
            for value in (statistics.median(series), sorted(series)[math.ceil(len(series) * .95) - 1])]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    default = Path("build/roadmap/Release/crowd.exe")
    parser.add_argument("binary", type=Path, nargs="?",
                        default=default if default.exists() else Path("build/Release/crowd.exe"))
    parser.add_argument("--output", type=Path, default=Path("build/crowd091"))
    parser.add_argument("--compare", type=Path, help="Baseline samples.csv from a previous run")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    samples = args.output / "samples.csv"
    if args.compare and args.compare.resolve() == samples.resolve():
        parser.error("Choose a separate output directory to preserve the baseline")
    replay(args.binary, samples)
    data, results = read_samples(samples)
    if args.compare:
        _, baseline = read_samples(args.compare)
        for key, value in results.items():
            if value != baseline[key]:
                raise ValueError(f"Baseline mismatch at {key}, {baseline[key]} vs {value}")
        print(f"Matched {len(results)} baseline hit counts and checksums")
    with (args.output / "summary.csv").open("w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow("actors body scene median_hits direct_median_us direct_p95_us "
                        "async_total_median_us async_total_p95_us async_caller_median_us async_caller_p95_us".split())
        for case in sorted({key[:3] for key in data}):
            direct = stats(data[(*case, "direct")])
            worker = stats(data[(*case, "async")])
            row = [*case, int(direct[4]), *(f"{v:.1f}" for v in direct[:2] + worker[:4])]
            writer.writerow(row)
            print(row)


if __name__ == "__main__":
    main()
