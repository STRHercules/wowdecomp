"""Compare Vulkan submission paths with identical ordered draws and readback."""
import argparse
import json
import os
from pathlib import Path
import re
from statistics import median
import subprocess
import tempfile

PATTERN = re.compile(
    r"profile (\d+) trial (\d+) fast (\d+)\s+"
    r"serial 8807 draws ([.\d]+) ms\s+worker 8807 draws ([.\d]+) ms"
)
PROFILES = ("grouped", "pooled", "changing")


def measure(exe, shaders, runs):
    env = dict(os.environ, WOW_TEST_SUBMIT_ABBA="1")
    env.pop("WOW_TEST_PUSH_ABBA", None)
    env.pop("WOW_TEST_STABLE_PUSH", None)
    samples = []
    with tempfile.TemporaryDirectory() as folder:
        for run in range(runs):
            result = subprocess.run([exe, shaders], cwd=folder, env=env, check=True,
                                    stdout=subprocess.PIPE, text=True, timeout=180)
            rows = PATTERN.findall(result.stdout)
            if len(rows) != 96 or "Pooled vertex and pipeline checks passed" not in result.stdout:
                raise RuntimeError("missing measurements or GPU checks")
            for i, (profile, trial, fast, serial, worker) in enumerate(rows):
                if (int(profile), int(trial), int(fast)) != (i//32, i%32, int(i%4 in (1, 2))):
                    raise RuntimeError("mismatched ABBA order")
                samples.append(dict(run=run, profile=PROFILES[int(profile)], trial=int(trial),
                                    fast=bool(int(fast)), serial=float(serial), worker=float(worker)))
    return samples


def summarize(samples):
    for profile in PROFILES:
        for mode in ("serial", "worker"):
            rows = [r for r in samples if r["profile"] == profile]
            # Drop the first quartet per process and workload for warmup.
            rows = [r for r in rows if r["trial"] >= 4]
            ratios = []
            for i in range(0, len(rows), 4):
                a, b, c, d = [r[mode] for r in rows[i:i+4]]
                ratios.append(100 * (1 - (b + c) / (a + d)))
            base, fast = [median(r[mode] for r in rows if r["fast"] == flag)
                          for flag in (False, True)]
            print(f"{profile:9} {mode:6} {base:.3f} -> {fast:.3f} ms  "
                  f"paired saving {median(ratios):+.1f}%  wins "
                  f"{sum(x > 0 for x in ratios)}/{len(ratios)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("shaders", type=Path)
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("--runs must be positive")
    results = measure(args.executable.resolve(), args.shaders.resolve(), args.runs)
    if args.output:
        args.output.write_text(json.dumps(results, indent=2) + "\n", encoding="utf8")
    summarize(results)
