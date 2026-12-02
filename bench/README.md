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

The benchmark targets are only created when `EPCD_BUILD_BENCHMARKS=ON`.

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
```

## What is compared

| Target                   | Scheme                                              |
| ------------------------ | --------------------------------------------------- |
| `BM_plain`               | `int` return code, absolute lower bound             |
| `BM_errno`               | TLS `errno`                                         |
| `BM_std_error_code`      | `std::error_code` with a custom category            |
| `BM_epcd_status`         | EPCD 16-byte `Status`                               |
| `BM_epcd_typed_status`   | EPCD 4-byte `BasicStatus<Domain>`                   |
| `BM_epcd_result`         | EPCD `Result<int>`                                  |
| `BM_boost_outcome`       | `boost::outcome_v2::result<int, std::error_code>`   |
| `BM_exception`           | dynamic exception, caught at the benchmark boundary |
| `BM_erased_rich`         | `ErasedError` with a pointer payload                |
| `BM_erased_rich_message` | rich-payload message lookup                         |
| `bench_mixed`            | 0–100% failure-rate sweep at depth 10               |
| `bench_fiu`              | optional libfiu injection at `epcd/leaf`            |

Each benchmark uses the same recursive call chain and the same leaf error. Depth is runtime recursion with `noinline` frames and `-fno-optimize-sibling-calls`.

## Output columns

`bench_tail` writes:

```text
scheme,depth,failure,p50_ns,p90_ns,p99_ns,p999_ns,max_ns,mean_ns
```

The first version uses a fixed batch (8 operations) per sample and stores the per-operation average. That keeps clock overhead low; it is a distribution of batch-averaged latencies, not a cycle-exact per-call histogram.

## Current limitations

- No Provider/registry/SICU translation in the hot path; those are separate tests.
- No P0709 `throws`; no production compiler ABI is available.
- CPU frequency scaling, turbo and background load still affect absolute numbers; use multiple runs and compare ratios, not isolated single values.
- `std::error_code`, `errno`, `Status` use a status + out-parameter form; `Result` and exceptions use a value-or-error form. Compare within groups.
- `bench_mixed` uses a fixed depth of 10.
- `bench_fiu` is only built when `libfiu` is found by `pkg-config`.
