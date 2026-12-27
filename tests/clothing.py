"""Paired benchmark of Kinetic Rig's 3BA solver with optional imported skirts."""
import argparse
import csv
import math
import shutil
import statistics
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path


def run(binary, path):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work) / "SKSE/Plugins/KineticRig"
        rigs = root / "Rigs"
        rigs.mkdir(parents=True)
        for profile in Path("profiles").glob("*.ini"):
            shutil.copy2(profile, rigs)
        shutil.copytree("presets", root / "Presets")
        shutil.copy2("settings/KineticRig.ini", root / "Defaults.ini")
        imported = root / "Import"
        imported.mkdir()
        nodes = "".join(f"Skirt {i:02}=Soft\n" for i in range(1, 9))
        (imported / "CBPCMasterConfig.txt").write_text("[ConfigMap]\n" + nodes)
        (imported / "CBPConfig.txt").write_text(
            "Soft.stiffness 0.03\nSoft.damping .045\nSoft.linearX .6\n"
            "Soft.linearY .6\nSoft.linearZ .6\nSoft.rotationalZ .04\n")
        with path.open("wb") as stdout:
            subprocess.run([binary.resolve(strict=True)], cwd=work, stdout=stdout, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bin", type=Path, default=Path("build/0915/Release"))
    parser.add_argument("--output", type=Path, default=Path("build/0915/clothing"))
    parser.add_argument("--pairs", type=int, default=4, choices=range(1, 11))
    parser.add_argument("--summarize", action="store_true", help="Check and summarize existing samples without measuring again")
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    rows = defaultdict(list)
    near, results = {}, {}
    for pair in range(args.pairs):
        for version in (("old", "new") if pair % 2 == 0 else ("new", "old")):
            path = args.output / f"{version}-{pair}.csv"
            if not args.summarize:
                print(f"Measuring {path}", flush=True)
                run(args.bin / ("clothing_baseline.exe" if version == "old" else "clothing.exe"), path)
            seen = set()
            with path.open(newline="") as file:
                for row in csv.DictReader(file):
                    case = int(row["npcs"]), int(row["worn"]), int(row["jobs"]), row["mode"]
                    key = (*case, int(row["block"]), int(row["frame"]))
                    if (case[0] not in (10, 50, 100, 255) or case[3] not in ("async", "direct") or
                            case[2] != 19 * (case[0] + 1) + case[1] * 8 or key[-2] not in range(3) or
                            key[-1] not in range(120) or not 0 < int(row["integrated"]) <= case[2] or
                            not all(math.isfinite(float(v)) for k, v in row.items() if k not in ("mode", "simd"))):
                        raise ValueError(f"Invalid sample {key}")
                    if key in seen or near.setdefault(key, row["near_sum"]) != row["near_sum"]:
                        raise ValueError(f"Duplicate frame or near pose mismatch {key}")
                    seen.add(key)
                    signature = tuple(row[k] for k in ("hits", "integrated", "body2", "cloth2"))
                    if results.setdefault((version, *key), signature) != signature:
                        raise ValueError(f"Inconsistent replay {key}")
                    rows[version, case].append(row)
            if len(seen) != 16 * 3 * 120:
                raise ValueError("Incomplete run")
    with (args.output / "summary.csv").open("w", newline="") as file:
        out = csv.writer(file)
        out.writerow("npcs,worn,jobs,mode,simd,samples_per_build,old_us,new_us,saved_pct,old_p95_us,new_p95_us,"
                     "old_caller_us,new_caller_us,old_caller_p95_us,new_caller_p95_us,integrated,hits_old,hits_new,body_rms_old,body_rms_new,"
                     "cloth_rms_old,cloth_rms_new".split(","))
        for case in sorted(c for version, c in rows if version == "old"):
            before, after = rows["old", case], rows["new", case]
            if len(before) != len(after) or len(after) != args.pairs * 360:
                raise ValueError(f"Wrong sample count {case}")
            simd = {r["simd"] for r in before + after}
            if len(simd) != 1:
                raise ValueError("Different SIMD paths")
            def series(data, field):
                return [float(row[field]) for row in data]
            def median(data, field="total_us"):
                return statistics.median(series(data, field))
            def tail(data, field="total_us"):
                return statistics.quantiles(series(data, field), n=100, method="inclusive")[94]
            def mean(data, field):
                return statistics.fmean(series(data, field))
            def rms(data, field, count):
                return round(math.sqrt(mean(data, field) / count), 6) if count else ""
            a, b = median(before), median(after)
            body, cloth = 19 * (case[0] + 1), case[1] * 8
            line = [*case, simd.pop(), len(after), round(a, 2), round(b, 2), round(100 * (1 - b / a), 2),
                    round(tail(before), 2), round(tail(after), 2), round(median(before, "caller_us"), 2),
                    round(median(after, "caller_us"), 2), round(tail(before, "caller_us"), 2),
                    round(tail(after, "caller_us"), 2), round(mean(after, "integrated"), 2),
                    round(mean(before, "hits"), 2), round(mean(after, "hits"), 2),
                    rms(before, "body2", body), rms(after, "body2", body),
                    rms(before, "cloth2", cloth), rms(after, "cloth2", cloth)]
            if case[0] == 100:
                print(*line)
            out.writerow(line)


if __name__ == "__main__":
    main()
