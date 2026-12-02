#include <benchmark/benchmark.h>

#include "bench_workloads.h"

namespace {

constexpr int mixed_depth = 10;

int failure_percent(benchmark::State &state) { return static_cast<int>(state.range(0)); }

bool should_fail(uint64_t index, int percent) { return percent != 0 && static_cast<int>(index % 100) < percent; }

void configure_rates(benchmark::Benchmark *benchmark) {
    benchmark->Arg(0)->Arg(1)->Arg(10)->Arg(50)->Arg(90)->Arg(99)->Arg(100)->ArgName("failure_percent");
}

void BM_plain_mixed(benchmark::State &state) {
    int out = 0;
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        int result = epcd_bench::plain_chain(mixed_depth, fail, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_plain_mixed)->Apply(configure_rates);

void BM_errno_mixed(benchmark::State &state) {
    int out = 0;
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        errno = 0;
        int result = epcd_bench::errno_chain(mixed_depth, fail, out);
        int error = errno;
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
        benchmark::DoNotOptimize(error);
    }
}
BENCHMARK(BM_errno_mixed)->Apply(configure_rates);

void BM_std_error_code_mixed(benchmark::State &state) {
    int out = 0;
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        std::error_code result = epcd_bench::ec_chain(mixed_depth, fail, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_std_error_code_mixed)->Apply(configure_rates);

void BM_epcd_status_mixed(benchmark::State &state) {
    int out = 0;
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        skl::epcd::Status result = epcd_bench::epcd_status_chain(mixed_depth, fail, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_epcd_status_mixed)->Apply(configure_rates);

void BM_epcd_typed_status_mixed(benchmark::State &state) {
    int out = 0;
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        epcd_bench::BenchError_status result = epcd_bench::epcd_typed_status_chain(mixed_depth, fail, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_epcd_typed_status_mixed)->Apply(configure_rates);

void BM_epcd_result_mixed(benchmark::State &state) {
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        auto result = epcd_bench::epcd_result_chain(mixed_depth, fail);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_epcd_result_mixed)->Apply(configure_rates);

void BM_boost_outcome_mixed(benchmark::State &state) {
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        auto result = epcd_bench::boost_result_chain(mixed_depth, fail);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_boost_outcome_mixed)->Apply(configure_rates);

void BM_exception_mixed(benchmark::State &state) {
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        try {
            int result = epcd_bench::exception_chain(mixed_depth, fail);
            benchmark::DoNotOptimize(result);
        } catch (const epcd_bench::BenchException &error) {
            int code = error.code;
            benchmark::DoNotOptimize(code);
        }
    }
}
BENCHMARK(BM_exception_mixed)->Apply(configure_rates);

}   // namespace
