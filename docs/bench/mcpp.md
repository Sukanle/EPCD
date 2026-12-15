# EPCD benchmarks on mcpp

The `mcpp` branch keeps the benchmark sources beside the module they measure, in the same layout ABIX uses:

```text
packages/epcd/tests/bench/       propagation, mixed, tail, regime, fault
packages/epcd/tests/             workload smoke cases
packages/interface/tests/bench/  provider / registry / proxy feature costs
packages/test-support/           shared Benchmark compatibility layer
```

`mcpp test` discovers `tests/**/*.cpp`, so the benchmarks are ordinary mtest programs. There is no separate benchmark package; `mcpp test --workspace` runs the unit, interface and benchmark programs together.

## Shared test support

`packages/test-support` is a dependency-free package (`skl.epcd.test.support`):

| Path                               | Contents                                                                               |
| ---------------------------------- | -------------------------------------------------------------------------------------- |
| `modules/bench.cppm`               | Google Benchmark source-compatible `State`/`Registrar` layer on `mcpplibs.mtest.bench` |
| `include/bench_compat.hpp`         | `BENCHMARK`, `EPCD_BENCH_SUITE`, `EPCD_BENCH_NOINLINE`, `EPCD_BENCH_OPAQUE` macros     |
| `include/epcd_bench_workloads.hpp` | Shared workloads, `std::expected` baseline and portable fault injector                 |

The workloads are a header included **after** `import std.compat;` and `import skl.epcd;` because the package itself must not depend on `skl.epcd` (that would form a dev-dependency cycle with the packages whose tests use it). `skl.epcd` and `skl.epcd.interface` add it as a dev-dependency and put `../test-support/include` on their include path.

## Commands

From the repository root:

```sh
mcpp test                                  # all members: unit + interface + benchmarks
mcpp test -p skl.epcd workload_smoke      # correctness smoke only
mcpp test -p skl.epcd bench_models        # one benchmark program
mcpp test -p skl.epcd bench_tail --message-format json
```

`mcpp test --workspace` is the same default suite; benchmarks are mtest `Bench` cases and hold the machine resource. `--message-format json` exposes every metric:

```sh
mcpp test -p skl.epcd bench_tail --message-format json \
  | jq -c '.. | objects | select(.event? == "end") | .metrics'
```

Reproducible runner with CPU pinning and repetitions:

```sh
python3 scripts/run_bench.py --cpu 2 --repetitions 3
python3 scripts/run_bench.py --only bench_tail --repetitions 5
```

Raw JSON and the tail median table go to `bench-results/` (ignored by Git).

## What changed from the CMake suite

- **Google Benchmark → mtest `Bench`.** `BENCHMARK(fn)->Apply(...)` still works through the compatibility layer; each program ends with `EPCD_BENCH_SUITE`.
- **Boost.Outcome → `std::expected`.** mcpp does not publish a Boost.Outcome module package. The baseline is `std::expected<int, std::error_code>` (`std_expected`).
- **libfiu dropped.** libfiu is not in the mcpp index and is POSIX-only. The portable rate-driven injector is the only path; `bench_fault` sets it from `EPCD_BENCH_FAULT_RATE` (default 100).
- **`bench_tail` / `bench_regime` are measurement cases.** `bench_tail` records `tail.<scheme>.d<depth>.<ok|fail>.<p50|p90|p99|p999|max|mean>` in ns; `bench_regime` records `regime.<mode>.ns_per_frame` and `.tsc_per_frame`.
- **Death tests** in `workload_smoke` use `fork`/`waitpid` on POSIX and are skipped on other platforms.

Absolute numbers are host-specific. Compare runs on one pinned CPU, with the same toolchain and profile.
