/*
 * Copyright 2026 Sukanle(https://github.com/Sukanle)
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

module;

#include <errno.h>

#include "bench_compat.hpp"

import std.compat;
import skl.epcd.test.support;
import mcpplibs.mtest;
import skl.epcd;

#include "epcd_bench_workloads.hpp"

namespace benchmark = skl::epcd::test::bench;
namespace epcd_bench = skl::epcd::test::workloads;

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

void BM_std_expected_mixed(benchmark::State &state) {
    uint64_t index = 0;
    for (auto _ : state) {
        const bool fail = should_fail(index++, failure_percent(state));
        auto result = epcd_bench::std_expected_chain(mixed_depth, fail);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_std_expected_mixed)->Apply(configure_rates);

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

EPCD_BENCH_SUITE(mixed);
