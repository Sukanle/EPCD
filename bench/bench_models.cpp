#include <benchmark/benchmark.h>

#include "bench_workloads.h"

namespace {

void configure(benchmark::Benchmark *benchmark) {
    benchmark->Args({0, 0})
        ->Args({0, 1})
        ->Args({10, 0})
        ->Args({10, 1})
        ->Args({100, 1})
        ->Args({1'000, 1})
        ->ArgNames({"depth", "failure"});
}

void configure_failure(benchmark::Benchmark *benchmark) {
    benchmark->Args({0, 1})->Args({10, 1})->Args({100, 1})->Args({1'000, 1})->ArgNames({"depth", "failure"});
}

int depth(benchmark::State &state) { return static_cast<int>(state.range(0)); }
bool failure(benchmark::State &state) { return state.range(1) != 0; }

void BM_plain(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        int result = epcd_bench::plain_chain(depth(state), failure(state), out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_plain)->Apply(configure);

void BM_wide_plain(benchmark::State &state) {
    for (auto _ : state) {
        auto result = epcd_bench::wide_plain_chain(depth(state), failure(state));
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_wide_plain)->Apply(configure);

void BM_optional(benchmark::State &state) {
    for (auto _ : state) {
        auto result = epcd_bench::optional_chain(depth(state), failure(state));
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_optional)->Apply(configure);

void BM_errno(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        errno = 0;
        int result = epcd_bench::errno_chain(depth(state), failure(state), out);
        int error = errno;
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
        benchmark::DoNotOptimize(error);
    }
}
BENCHMARK(BM_errno)->Apply(configure);

void BM_std_error_code(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        std::error_code result = epcd_bench::ec_chain(depth(state), failure(state), out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_std_error_code)->Apply(configure);

void BM_epcd_status(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        skl::epcd::Status result = epcd_bench::epcd_status_chain(depth(state), failure(state), out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_epcd_status)->Apply(configure);

void BM_epcd_typed_status(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        epcd_bench::BenchError_status result = epcd_bench::epcd_typed_status_chain(depth(state), failure(state), out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_epcd_typed_status)->Apply(configure);

void BM_epcd_result(benchmark::State &state) {
    for (auto _ : state) {
        auto result = epcd_bench::epcd_result_chain(depth(state), failure(state));
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_epcd_result)->Apply(configure);

void BM_boost_outcome(benchmark::State &state) {
    for (auto _ : state) {
        auto result = epcd_bench::boost_result_chain(depth(state), failure(state));
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_boost_outcome)->Apply(configure);

void BM_erased_rich(benchmark::State &state) {
    const int call_depth = depth(state);
    for (auto _ : state) {
        auto error = epcd_bench::erased_rich_chain(call_depth);
        benchmark::DoNotOptimize(error);
    }
}
BENCHMARK(BM_erased_rich)->Apply(configure_failure);

void BM_erased_rich_message(benchmark::State &state) {
    char buffer[64] = {};
    for (auto _ : state) {
        const auto error = epcd_bench::erased_rich_leaf();
        uint32_t length = error.message(buffer, sizeof(buffer));
        benchmark::DoNotOptimize(length);
        benchmark::DoNotOptimize(buffer[0]);
    }
}
BENCHMARK(BM_erased_rich_message);

void BM_exception(benchmark::State &state) {
    const int call_depth = depth(state);
    const bool fail = failure(state);
    for (auto _ : state) {
        try {
            int result = epcd_bench::exception_chain(call_depth, fail);
            benchmark::DoNotOptimize(result);
        } catch (const epcd_bench::BenchException &error) {
            int code = error.code;
            benchmark::DoNotOptimize(code);
        }
    }
}
BENCHMARK(BM_exception)->Apply(configure);

}   // namespace
