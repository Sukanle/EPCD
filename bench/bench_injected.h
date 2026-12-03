// The point is always epcd/leaf. libfiu and the portable injector differ only in
// how injected_failure() is implemented; the measured propagation code is the
// same.
#ifndef EPCD_BENCH_INJECTED_H
#define EPCD_BENCH_INJECTED_H

#include <benchmark/benchmark.h>
#include "bench_workloads.h"

namespace {

constexpr const char *fiu_point = "epcd/leaf";

void configure_failure(benchmark::Benchmark *benchmark) {
    benchmark->Args({0})->Args({10})->Args({100})->Args({1'000})->ArgName("depth");
}

int depth(benchmark::State &state) { return static_cast<int>(state.range(0)); }

void BM_fiu_plain(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        int result = epcd_bench::plain_chain(depth(state), false, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_fiu_plain)->Apply(configure_failure);

void BM_fiu_epcd_result(benchmark::State &state) {
    for (auto _ : state) {
        auto result = epcd_bench::epcd_result_chain(depth(state), false);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_fiu_epcd_result)->Apply(configure_failure);

void BM_fiu_epcd_typed_status(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        auto result = epcd_bench::epcd_typed_status_chain(depth(state), false, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_fiu_epcd_typed_status)->Apply(configure_failure);

void BM_fiu_std_error_code(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        std::error_code result = epcd_bench::ec_chain(depth(state), false, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_fiu_std_error_code)->Apply(configure_failure);

void BM_fiu_exception(benchmark::State &state) {
    for (auto _ : state) {
        try {
            int result = epcd_bench::exception_chain(depth(state), false);
            benchmark::DoNotOptimize(result);
        } catch (const epcd_bench::BenchException &error) {
            int code = error.code;
            benchmark::DoNotOptimize(code);
        }
    }
}
BENCHMARK(BM_fiu_exception)->Apply(configure_failure);

}   // namespace

#endif
