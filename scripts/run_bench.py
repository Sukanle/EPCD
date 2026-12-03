#!/usr/bin/env python3
"""Cross-platform runner for the EPCD error-path benchmark suite.

The runner pins the process tree to one CPU where the platform supports it,
raises priority on a best-effort basis, builds the benchmark targets, and keeps
raw outputs plus a median tail-latency table. Absolute numbers are
host-specific; the script exists so the relative comparison is reproducible.

Examples:
    python scripts/run_bench.py
    python scripts/run_bench.py --cpu 6 --repetitions 5
    python scripts/run_bench.py --profile c --build-dir build/BenchC
    python scripts/run_bench.py --skip-build --min-time 0.5s
"""

from __future__ import annotations

import argparse
import csv
import os
import platform
import shutil
import statistics
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
IS_WINDOWS = platform.system() == "Windows"


def exe_name(name: str) -> str:
    return f"{name}.exe" if IS_WINDOWS else name


def configure_build(build_dir: Path, profile: str, generator: str | None) -> None:
    cmake = shutil.which("cmake")
    if cmake is None:
        raise SystemExit("cmake was not found in PATH")

    command = [
        cmake,
        "-S",
        str(ROOT),
        "-B",
        str(build_dir),
        "-DCMAKE_BUILD_TYPE=Release",
        "-DEPCD_BUILD_BENCHMARKS=ON",
        "-DEPCD_BUILD_TESTS=ON",
        "-DEPCD_BUILD_INTERFACE=OFF",
    ]
    selected = generator
    if selected is None and shutil.which("ninja"):
        selected = "Ninja"
    if selected:
        command.extend(["-G", selected])
    if profile != "stl":
        command.append(f"-DSKL_RUNTIME_PROFILE={profile}")
    subprocess.run(command, check=True)

    subprocess.run(
        [cmake, "--build", str(build_dir), "--parallel"],
        check=True,
    )


def pin_cpu(cpu: int) -> None:
    """Pin the current process; children inherit the mask on Linux/Windows."""
    cpu_count = os.cpu_count() or 1
    if cpu < 0 or cpu >= cpu_count:
        raise SystemExit(f"--cpu {cpu} is out of range for {cpu_count} logical CPUs")

    system = platform.system()
    if system == "Linux":
        os.sched_setaffinity(0, {cpu})
        print(f"affinity: CPU {cpu}")
    elif system == "Windows":
        import ctypes

        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.GetCurrentProcess.restype = ctypes.c_void_p
        kernel32.SetProcessAffinityMask.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
        kernel32.SetProcessAffinityMask.restype = ctypes.c_int
        handle = kernel32.GetCurrentProcess()
        if not kernel32.SetProcessAffinityMask(handle, 1 << cpu):
            raise OSError(ctypes.get_last_error(), "SetProcessAffinityMask failed")
        print(f"affinity: CPU {cpu}")
    else:
        print(f"affinity: not supported on {system}; continuing without pinning")


def raise_priority() -> None:
    """Best-effort high priority for the runner and its children."""
    system = platform.system()
    try:
        if system == "Windows":
            import ctypes

            kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
            kernel32.GetCurrentProcess.restype = ctypes.c_void_p
            kernel32.SetPriorityClass.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
            kernel32.SetPriorityClass.restype = ctypes.c_int
            HIGH_PRIORITY_CLASS = 0x00000080
            if not kernel32.SetPriorityClass(kernel32.GetCurrentProcess(), HIGH_PRIORITY_CLASS):
                raise OSError(ctypes.get_last_error(), "SetPriorityClass failed")
        else:
            os.nice(-10)
    except (PermissionError, OSError) as error:
        print(f"priority: high priority unavailable ({error})")


def run_pinned(
    executable: Path,
    arguments: list[str],
    stdout_path: Path,
    env_extra: dict[str, str] | None = None,
) -> None:
    stderr_path = stdout_path.with_suffix(stdout_path.suffix + ".stderr")
    env = os.environ.copy()
    if env_extra:
        env.update(env_extra)

    with stdout_path.open("wb") as stdout, stderr_path.open("wb") as stderr:
        completed = subprocess.run(
            [str(executable), *arguments],
            stdout=stdout,
            stderr=stderr,
            env=env,
        )
    if completed.returncode != 0:
        raise SystemExit(
            f"{executable.name} failed with exit code {completed.returncode}; "
            f"see {stderr_path}"
        )


def read_tail_rows(results_dir: Path, repetitions: int) -> dict[tuple[str, int, int], list[dict]]:
    rows: dict[tuple[str, int, int], list[dict]] = {}
    for index in range(1, repetitions + 1):
        path = results_dir / f"tail-{index}.csv"
        with path.open(newline="") as handle:
            for row in csv.DictReader(handle):
                key = (row["scheme"], int(row["depth"]), int(row["failure"]))
                rows.setdefault(key, []).append(row)
    return rows


def write_tail_summary(results_dir: Path, rows: dict[tuple[str, int, int], list[dict]]) -> None:
    output_path = results_dir / "tail-median.csv"
    summary: list[dict] = []

    for (scheme, depth, failure), items in sorted(rows.items()):
        p50 = [float(item["p50_ns"]) for item in items]
        p99 = [float(item["p99_ns"]) for item in items]
        summary.append(
            {
                "scheme": scheme,
                "depth": depth,
                "failure": failure,
                "runs": len(items),
                "p50_ns": statistics.median(p50),
                "p99_ns": statistics.median(p99),
                "min_ns": min(p50),
                "max_ns": max(p50),
            }
        )

    fieldnames = ["scheme", "depth", "failure", "runs", "p50_ns", "p99_ns", "min_ns", "max_ns"]
    with output_path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(summary)

    print()
    print(f"{'scheme':<20} {'depth':>6} {'fail':>4} {'p50_ns':>10} {'p99_ns':>10} {'min':>10} {'max':>10}")
    for row in summary:
        print(
            f"{row['scheme']:<20} {row['depth']:>6} {row['failure']:>4} "
            f"{row['p50_ns']:>10.0f} {row['p99_ns']:>10.0f} "
            f"{row['min_ns']:>10.0f} {row['max_ns']:>10.0f}"
        )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", default="build/Bench", help="CMake build directory (default: build/Bench)")
    parser.add_argument("--cpu", type=int, default=2, help="logical CPU to pin to (default: 2)")
    parser.add_argument("--repetitions", type=int, default=3, help="independent process runs (default: 3)")
    parser.add_argument("--min-time", default="0.2s", help="Google Benchmark --benchmark_min_time (default: 0.2s)")
    parser.add_argument("--profile", choices=("stl", "c"), default="stl", help="SKL runtime profile (default: stl)")
    parser.add_argument("--generator", default=None, help="CMake generator (default: Ninja when available)")
    parser.add_argument("--skip-build", action="store_true", help="reuse an existing build")
    parser.add_argument("--skip-ctest", action="store_true", help="skip the core test suite")
    parser.add_argument("--no-fault", action="store_true", help="skip the portable fault-injection target")
    args = parser.parse_args()

    build_dir = Path(args.build_dir)
    if not build_dir.is_absolute():
        build_dir = ROOT / build_dir
    results_dir = build_dir / "results"
    bin_dir = build_dir / "bin"

    if not args.skip_build:
        configure_build(build_dir, args.profile, args.generator)

    results_dir.mkdir(parents=True, exist_ok=True)

    if not args.skip_ctest:
        cmake = shutil.which("cmake")
        subprocess.run([cmake, "--build", str(build_dir), "--target", "test"], check=True)

    pin_cpu(args.cpu)
    raise_priority()

    smoke = bin_dir / exe_name("bench_smoke")
    run_pinned(smoke, ["--gtest_color=no"], results_dir / "smoke.txt")

    models = bin_dir / exe_name("bench_models")
    mixed = bin_dir / exe_name("bench_mixed")
    tail = bin_dir / exe_name("bench_tail")

    aggregate_args = [
        f"--benchmark_min_time={args.min_time}",
        "--benchmark_repetitions=3",
        "--benchmark_report_aggregates_only=true",
    ]

    for index in range(1, args.repetitions + 1):
        run_pinned(models, aggregate_args, results_dir / f"models-{index}.txt")
        run_pinned(mixed, aggregate_args, results_dir / f"mixed-{index}.txt")
        run_pinned(tail, [], results_dir / f"tail-{index}.csv")

    fault = bin_dir / exe_name("bench_fault")
    if not args.no_fault and fault.exists():
        run_pinned(
            fault,
            aggregate_args,
            results_dir / "fault-100.txt",
            {"EPCD_BENCH_FAULT_RATE": "100"},
        )
        run_pinned(
            fault,
            aggregate_args,
            results_dir / "fault-0.txt",
            {"EPCD_BENCH_FAULT_RATE": "0"},
        )

    write_tail_summary(results_dir, read_tail_rows(results_dir, args.repetitions))
    print()
    print(f"raw results: {results_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
