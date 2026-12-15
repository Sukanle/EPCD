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

// Portable fault-injection benchmark. The injector is part of the shared
// workloads module; this program sets its rate from EPCD_BENCH_FAULT_RATE and
// runs the same propagation paths used by the other suites.
//
// Environment:
//   EPCD_BENCH_FAULT_RATE=0..100   failure percentage (default 100)

module;

#include "bench_compat.hpp"

import std.compat;
import skl.epcd.test.support;
import mcpplibs.mtest;
import skl.epcd;

#include "epcd_bench_workloads.hpp"

namespace benchmark = skl::epcd::test::bench;
namespace epcd_bench = skl::epcd::test::workloads;
using mcpplibs::mtest::tag;

namespace {

constexpr const char *fault_point = "epcd/leaf";

void configure_failure(benchmark::Benchmark *benchmark) {
    benchmark->Args({0})->Args({10})->Args({100})->Args({1'000})->ArgName("depth");
}

int depth(benchmark::State &state) { return static_cast<int>(state.range(0)); }

void BM_fault_plain(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        int result = epcd_bench::plain_chain(depth(state), false, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_fault_plain)->Apply(configure_failure);

void BM_fault_epcd_result(benchmark::State &state) {
    for (auto _ : state) {
        auto result = epcd_bench::epcd_result_chain(depth(state), false);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(BM_fault_epcd_result)->Apply(configure_failure);

void BM_fault_epcd_typed_status(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        auto result = epcd_bench::epcd_typed_status_chain(depth(state), false, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_fault_epcd_typed_status)->Apply(configure_failure);

void BM_fault_std_error_code(benchmark::State &state) {
    int out = 0;
    for (auto _ : state) {
        std::error_code result = epcd_bench::ec_chain(depth(state), false, out);
        benchmark::DoNotOptimize(result);
        benchmark::DoNotOptimize(out);
    }
}
BENCHMARK(BM_fault_std_error_code)->Apply(configure_failure);

void BM_fault_exception(benchmark::State &state) {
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
BENCHMARK(BM_fault_exception)->Apply(configure_failure);

uint32_t fault_rate_from_env() {
    if (const char *env = std::getenv("EPCD_BENCH_FAULT_RATE")) {
        const unsigned long parsed = std::strtoul(env, nullptr, 10);
        return parsed > 100 ? 100 : static_cast<uint32_t>(parsed);
    }
    return 100;
}

}   // namespace

mcpplibs::mtest::Bench fault{"fault", tag{"[bench][fault]"}, [] {
                                 epcd_bench::configure_fault(fault_rate_from_env());
                                 benchmark::run_all();
                             }};
