# EPCD error-path benchmarks

First benchmark pass for comparing error-handling mechanisms under the same
propagation workload.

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

# Custom tail-latency probe (P50/P90/P99/P999/Max)
./build/Bench/bin/bench_tail > tail.csv
```

## What is compared

| Target | Scheme |
| --- | --- |
| `BM_plain` | `int` return code, absolute lower bound |
| `BM_errno` | TLS `errno` |
| `BM_std_error_code` | `std::error_code` with a custom category |
| `BM_epcd_status` | EPCD 16-byte `Status` |
| `BM_epcd_typed_status` | EPCD 4-byte `BasicStatus<Domain>` |
| `BM_epcd_result` | EPCD `Result<int>` |
| `BM_boost_outcome` | `boost::outcome_v2::result<int, std::error_code>` |
| `BM_exception` | dynamic exception, caught at the benchmark boundary |

Each benchmark uses the same recursive call chain and the same leaf error. Depth
is runtime recursion with `noinline` frames and `-fno-optimize-sibling-calls`.

## Output columns

`bench_tail` writes:

```text
scheme,depth,failure,p50_ns,p90_ns,p99_ns,p999_ns,max_ns,mean_ns
```

The first version uses a fixed batch (8 operations) per sample and stores the
per-operation average. That keeps clock overhead low; it is a distribution of
batch-averaged latencies, not a cycle-exact per-call histogram.

## First-pass limitations

- No Provider/registry/message lookup in the hot path; those are separate tests.
- No P0709 `throws`; no production compiler ABI is available.
- CPU frequency scaling, turbo and background load still affect absolute
  numbers; use multiple runs and compare ratios, not isolated single values.
- `std::error_code`, `errno`, `Status` use a status + out-parameter form;
  `Result` and exceptions use a value-or-error form. Compare within groups.
- `ErasedError` is available in the library, but not yet in the main table;
  it needs a payload-specific workload.
