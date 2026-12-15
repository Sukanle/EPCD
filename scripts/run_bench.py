#!/usr/bin/env python3
"""Reproducible runner for the EPCD mcpp benchmark suite.

Runs every benchmark program through `mcpp test --message-format json`, pins
the process tree to one CPU where supported, raises priority best-effort, and
keeps raw records plus an aggregate table of the tail metrics. The benchmark
programs live under `packages/<module>/tests/bench` and `packages/epcd/tests`.

Examples:
    python3 scripts/run_bench.py
    python3 scripts/run_bench.py --cpu 6 --repetitions 5
    python3 scripts/run_bench.py --only bench_tail --repetitions 5
    python3 scripts/run_bench.py --skip-smoke
"""

from __future__ import annotations

import argparse
import json
import os
import platform
import statistics
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "bench-results"

BENCH_TESTS = {
    "bench_models": "skl.epcd",
    "bench_mixed": "skl.epcd",
    "bench_features": "skl.epcd.interface",
    "bench_fault": "skl.epcd",
    "bench_tail": "skl.epcd",
    "bench_regime": "skl.epcd",
}


def pin_cpu(cpu: int) -> None:
    count = os.cpu_count() or 1
    if cpu < 0 or cpu >= count:
        raise SystemExit(f"--cpu {cpu} is out of range for {count} logical CPUs")
    if platform.system() == "Linux":
        os.sched_setaffinity(0, {cpu})
        print(f"affinity: CPU {cpu}")
    else:
        print(f"affinity: not supported on {platform.system()}; continuing")


def raise_priority() -> None:
    try:
        os.nice(-10)
    except OSError as error:
        print(f"priority: high priority unavailable ({error})")


def run_one(test: str, env: dict[str, str], package: str) -> list[dict]:
    command = ["mcpp", "test", "-p", package, test, "--message-format", "json"]
    completed = subprocess.run(
        command,
        cwd=ROOT,
        env={**os.environ, **env},
        capture_output=True,
        text=True,
    )
    if completed.returncode != 0:
        sys.stderr.write(completed.stderr)
        raise SystemExit(f"{test} failed with exit code {completed.returncode}")

    records: list[dict] = []
    for line in completed.stdout.splitlines():
        line = line.strip()
        if not line.startswith("{"):
            continue
        try:
            record = json.loads(line)
        except json.JSONDecodeError:
            continue
        records.append(record)
    return records


def metrics_of(records: list[dict]) -> dict[str, float]:
    metrics: dict[str, float] = {}
    for record in records:
        case = record.get("case")
        if not isinstance(case, dict) or case.get("event") != "end":
            continue
        for metric in case.get("metrics", []):
            name = metric.get("name")
            value = metric.get("value")
            if isinstance(name, str) and isinstance(value, (int, float)):
                metrics[name] = float(value)
    return metrics


def write_summary(samples: dict[str, list[float]]) -> None:
    tail = sorted(name for name in samples if name.startswith("tail.") and name.endswith(".p50"))
    if not tail:
        return

    rows: list[tuple[str, float, float, float]] = []
    for name in tail:
        prefix = name[: -len(".p50")]
        p50 = samples.get(f"{prefix}.p50", [])
        p99 = samples.get(f"{prefix}.p99", [])
        if not p50:
            continue
        rows.append(
            (
                prefix[len("tail.") :],
                statistics.median(p50),
                statistics.median(p99) if p99 else 0.0,
                min(p50),
            )
        )

    with (RESULTS / "tail-median.csv").open("w") as handle:
        handle.write("series,p50_ns,p99_ns,min_p50_ns\n")
        for series, p50, p99, low in rows:
            handle.write(f"{series},{p50:.3f},{p99:.3f},{low:.3f}\n")

    print()
    print(f"{'series':<38} {'p50_ns':>10} {'p99_ns':>10} {'min_p50':>10}")
    for series, p50, p99, low in rows:
        print(f"{series:<38} {p50:>10.2f} {p99:>10.2f} {low:>10.2f}")
    print()
    print(f"raw results: {RESULTS}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cpu", type=int, default=-1, help="logical CPU to pin to (default: current)")
    parser.add_argument("--repetitions", type=int, default=3, help="independent runs per program (default: 3)")
    parser.add_argument("--only", action="append", default=[], help="run only this program; repeatable")
    parser.add_argument("--skip-smoke", action="store_true", help="skip the correctness smoke program")
    parser.add_argument("--fault-rate", type=int, default=100, help="EPCD_BENCH_FAULT_RATE (default: 100)")
    args = parser.parse_args()

    if args.cpu >= 0:
        pin_cpu(args.cpu)
    raise_priority()

    RESULTS.mkdir(exist_ok=True)
    selected = args.only or BENCH_TESTS

    if not args.skip_smoke and not args.only:
        records = run_one("workload_smoke", {}, "skl.epcd")
        (RESULTS / "smoke.json").write_text(json.dumps(records, indent=2) + "\n")
        print("workload_smoke: ok")

    samples: dict[str, list[float]] = {}
    for repetition in range(1, args.repetitions + 1):
        for test in selected:
            env = {"EPCD_BENCH_FAULT_RATE": str(args.fault_rate)} if test == "bench_fault" else {}
            started = time.time()
            records = run_one(test, env, BENCH_TESTS[test])
            (RESULTS / f"{test}-{repetition}.json").write_text(json.dumps(records, indent=2) + "\n")
            metrics = metrics_of(records)
            for name, value in metrics.items():
                samples.setdefault(name, []).append(value)
            print(f"{test} [{repetition}/{args.repetitions}]: {len(metrics)} metrics in {time.time() - started:.1f}s")

    write_summary(samples)
    return 0


if __name__ == "__main__":
    sys.exit(main())
