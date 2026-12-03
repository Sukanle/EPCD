# EPCD error-path benchmarks

Benchmark suite for comparing error-handling mechanisms under the same propagation workload.

## Dependencies

- Google Benchmark
- GTest
- Boost.Outcome (`boost/outcome/result.hpp`)

EPCD itself and the C++ standard library provide the other schemes.

## Build

```sh
cmake -S . -B build/Bench \
  -DCMAKE_BUILD_TYPE=Release \
  -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build/Bench -j
```

The benchmark targets are only created when `EPCD_BUILD_BENCHMARKS=ON`. `bench_features` is created when the `EPCD::Interface` target is available (it needs the ABIX adapter).

## Run

```sh
# GTest smoke tests for every workload
./build/Bench/bin/bench_smoke

# Google Benchmark: success/failure and depth gradients
./build/Bench/bin/bench_models --benchmark_min_time=0.1s

# Deterministic success/failure ratio sweep at depth=10
./build/Bench/bin/bench_mixed --benchmark_min_time=0.1s

# Custom tail-latency probe (P50/P90/P99/P999/Max)
./build/Bench/bin/bench_tail > tail.csv

# Optional: libfiu fault injection (only if libfiu was found at configure time)
./build/Bench/bin/bench_fiu --benchmark_min_time=0.1s

# Provider / registry / ABIX / ErasedError feature-boundary costs
./build/Bench/bin/bench_features --benchmark_min_time=0.1s
```

For the C profile comparison:

```sh
cmake -S . -B build/BenchC \
  -DCMAKE_BUILD_TYPE=Release \
  -DEPCD_BUILD_BENCHMARKS=ON \
  -DSKL_RUNTIME_PROFILE=c
cmake --build build/BenchC -j
./build/BenchC/bin/bench_models --benchmark_min_time=0.1s
./build/BenchC/bin/bench_tail > tail-c.csv
./build/BenchC/bin/bench_features --benchmark_min_time=0.1s
```

## What is compared

| Target                   | Scheme                                                |
| ------------------------ | ----------------------------------------------------- |
| `BM_plain`               | `int` return code, absolute lower bound               |
| `BM_wide_plain`          | 24-byte POD return, size control for `Result<int>`    |
| `BM_optional`            | `std::optional<int>`, 8-byte value-or-error control   |
| `BM_errno`               | TLS `errno`                                           |
| `BM_std_error_code`      | `std::error_code` with a custom category              |
| `BM_epcd_status`         | EPCD 16-byte `Status`                                 |
| `BM_epcd_typed_status`   | EPCD 4-byte `BasicStatus<Domain>`                     |
| `BM_epcd_result`         | EPCD `Result<int>`                                    |
| `BM_boost_outcome`       | `boost::outcome_v2::result<int, std::error_code>`     |
| `BM_exception`           | dynamic exception, caught at the benchmark boundary   |
| `BM_erased_rich`         | `ErasedError` with a pointer payload                  |
| `BM_erased_rich_message` | rich-payload message lookup                           |
| `bench_mixed`            | 0–100% failure-rate sweep at depth 10                 |
| `bench_fiu`              | optional libfiu injection at `epcd/leaf`              |
| `bench_fault`            | portable injection at `epcd/leaf` (Windows-friendly)  |
| `bench_regime`           | recursive vs loop propagation and caller stack shift  |
| `bench_features`         | provider, registry, ABIX proxy and cross-module costs |

`bench_features` covers the non-hot-path features:

- static table lookup vs `ErrorCategoryRef` vtable dispatch (`name`, `message`, `default_condition`, `equivalent`, `describe`);
- `ErasedError` accessors (`name`, `message`, `condition`, `equivalent`, `to_error`);
- `CategoryRegistry` lookup, static/dynamic acquire, one-shot describe, add/remove and miss paths;
- ABIX `ModuleLease` acquire, `ErrorCategoryProxy` bind/message/describe and `InterfaceCatalog::find`;
- `Error` copied across a `noinline` module-style boundary;
- `format_error_code` fallback when no provider is registered.

Unless noted, each benchmark uses the same recursive call chain and the same leaf error. Depth is runtime recursion with `noinline` frames and `-fno-optimize-sibling-calls`. `bench_features` exercises boundary operations directly, and `bench_regime` uses loop modes to separate call/return cost from error-handling cost.

## Output columns

`bench_tail` writes:

```text
scheme,depth,failure,batch,p50_ns,p90_ns,p99_ns,p999_ns,max_ns,mean_ns
```

`bench_tail` picks the batch from the depth. `depth < 100` uses 64 operations per sample so the clock read is amortized; those percentiles describe batch-averaged samples, not individual calls. `depth >= 100` uses one call per sample and subtracts the measured empty timestamp-pair overhead, so those percentiles are per-call.

## Current limitations

- `bench_features` covers provider/registry/ABIX boundary costs but is single-threaded; registry lock contention is not covered. The "cross-module" path is modeled in-process with `ModuleControl`/`ModuleLease`/`ErrorCategoryProxy`; `dlopen`/`dlsym` and OS pin/unpin hooks are not included.
- SICU translation is not linked in this repository. `ErrorCategoryRef::message` / `ErasedError::message` are the integration points; SICU would add its translation lookup on top of those numbers.
- No P0709 `throws`; no production compiler ABI is available.
- CPU frequency scaling, turbo and background load still affect absolute numbers; use multiple runs and compare ratios, not isolated single values.
- `std::error_code`, `errno`, `Status` use a status + out-parameter form; `Result` and exceptions use a value-or-error form. `wide_plain` and `optional<int>` are size/API-shape controls, not error-handling schemes.
- Depth < 100 tail rows are batch-averaged; do not read them as cycle-exact per-call percentiles.
- `bench_mixed` uses a fixed depth of 10.
- `bench_fiu` is only built when `libfiu` is found by `pkg-config`.

## Regime control

`bench_regime` separates deep call/return cost from error-handling cost:

- `recursive`: the normal deep `plain_chain` with a runtime failure flag.
- `loop-plain` / `loop-typed` / `loop-result`: the same number of error checks and copies, but the call stack stays at depth 1.
- `shift`: deep recursion with a caller-controlled stack offset.

```sh
./build/Bench/bin/bench_regime --mode recursive --depth 1000 --reps 200 --cpu 2
./build/Bench/bin/bench_regime --mode loop-plain --depth 1000 --reps 200 --cpu 2
./build/Bench/bin/bench_regime --mode loop-result --depth 1000 --reps 200 --cpu 2
./build/Bench/bin/bench_regime --mode shift --depth 1000 --shift 4096 --cpu 2
```

The output is per-frame/per-step `ns` and TSC ticks, so the loop modes can be compared directly with the recursive depth gradient.

## Windows

Windows has no libfiu package, so the suite also provides `bench_fault`, a portable injector with the same `epcd/leaf` point. It is controlled by `EPCD_BENCH_FAULT_RATE=0..100` and has no external dependency. The full Windows results and the deep-recursion fast/slow regimes are documented in `docs/bench/windows.md`.

```powershell
cmake -S . -B build/BenchWin -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DEPCD_BUILD_BENCHMARKS=ON `
  -DEPCD_BUILD_TESTS=ON `
  -DEPCD_BUILD_INTERFACE=OFF
cmake --build build/BenchWin -j 8

# Build, run ctest, pin to a P-core, run 3 process repetitions and tail summary
python scripts/run_bench.py --build-dir build/BenchWin --cpu 6 --repetitions 3

# Portable fault injection (100% and 0% via the environment variable)
$env:EPCD_BENCH_FAULT_RATE = "100"
./build/BenchWin/bin/bench_fault.exe --benchmark_min_time=0.2s --benchmark_repetitions=3
Remove-Item Env:\EPCD_BENCH_FAULT_RATE
```

`bench_smoke` is built with assertions enabled (`-UNDEBUG`) so its death tests verify that invalid `Result` access aborts instead of returning a value from the inactive arm.
