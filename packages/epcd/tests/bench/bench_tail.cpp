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

import std.compat;
import skl.epcd.test.support;
import mcpplibs.mtest;
import skl.epcd;

#include "epcd_bench_workloads.hpp"

namespace epcd_bench = skl::epcd::test::workloads;

using mcpplibs::mtest::tag;

namespace {

using Runner = int (*)(int depth, bool fail);

int run_plain(int depth, bool fail) {
    int out = 0;
    const int code = epcd_bench::plain_chain(depth, fail, out);
    return code == 0 ? out : code;
}

int run_wide_plain(int depth, bool fail) {
    const epcd_bench::WidePlain result = epcd_bench::wide_plain_chain(depth, fail);
    return result.code == 0 ? result.value : result.code;
}

int run_optional(int depth, bool fail) {
    const std::optional<int> result = epcd_bench::optional_chain(depth, fail);
    return result ? *result : epcd_bench::bench_error_value;
}

int run_errno(int depth, bool fail) {
    errno = 0;
    int out = 0;
    const int code = epcd_bench::errno_chain(depth, fail, out);
    return code == 0 ? out : (errno != 0 ? errno : code);
}

int run_std_error_code(int depth, bool fail) {
    int out = 0;
    const std::error_code code = epcd_bench::ec_chain(depth, fail, out);
    return code ? code.value() : out;
}

int run_epcd_status(int depth, bool fail) {
    int out = 0;
    const skl::epcd::Status status = epcd_bench::epcd_status_chain(depth, fail, out);
    return status.ok() ? out : status.error().value;
}

int run_epcd_typed_status(int depth, bool fail) {
    int out = 0;
    const epcd_bench::BenchError_status status = epcd_bench::epcd_typed_status_chain(depth, fail, out);
    return status.ok() ? out : status.error().value();
}

int run_epcd_result(int depth, bool fail) {
    const auto result = epcd_bench::epcd_result_chain(depth, fail);
    return result ? result.value() : result.error().value;
}

int run_std_expected(int depth, bool fail) {
    const auto result = epcd_bench::std_expected_chain(depth, fail);
    return result ? *result : result.error().value();
}

int run_exception(int depth, bool fail) {
    try {
        return epcd_bench::exception_chain(depth, fail);
    } catch (const epcd_bench::BenchException &error) {
        return error.code;
    }
}

int run_erased_rich(int depth, bool) {
    const skl::epcd::ErasedError error = epcd_bench::erased_rich_chain(depth);
    return error.to_error().value;
}

struct Scheme final {
    const char *name;
    Runner run;
    bool failure_only;
};

constexpr Scheme schemes[] = {
    {            "plain",             &run_plain, false},
    {       "wide_plain",        &run_wide_plain, false},
    {         "optional",          &run_optional, false},
    {            "errno",             &run_errno, false},
    {   "std_error_code",    &run_std_error_code, false},
    {      "epcd_status",       &run_epcd_status, false},
    {"epcd_typed_status", &run_epcd_typed_status, false},
    {      "epcd_result",       &run_epcd_result, false},
    {     "std_expected",      &run_std_expected, false},
    {        "exception",         &run_exception, false},
    {      "erased_rich",       &run_erased_rich,  true},
};

template<class T>
inline void do_not_optimize(const T &value) {
#if defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "g"(value) : "memory");
#else
    const volatile T *sink = &value;
    (void)sink;
#endif
}

template<class T>
T percentile(const std::vector<T> &sorted, double p) {
    if (sorted.empty()) return T{};
    const size_t index = static_cast<size_t>((sorted.size() - 1) * p);
    return sorted[index];
}

// Median cost of a start/end steady_clock pair with no work between them.
// Only used for batch=1 samples, where a single timestamp pair is not
// amortized over multiple calls.
double timer_overhead_ns() {
    std::vector<uint64_t> values;
    values.reserve(2'001);
    for (int i = 0; i < 2'001; ++i) {
        const auto start = std::chrono::steady_clock::now();
        const auto end = std::chrono::steady_clock::now();
        values.push_back(
            static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()));
    }
    std::sort(values.begin(), values.end());
    return static_cast<double>(percentile(values, 0.50));
}

// Shallow calls are much shorter than a clock read, so a single-call sample
// would mostly measure the timer. Deep calls are long enough to time
// individually, which makes the percentiles true per-call samples.
int batch_for_depth(int depth) { return depth >= 100 ? 1 : 64; }

std::vector<double> measure(Runner run, int depth, bool fail, int samples, int batch, double timer_overhead) {
    for (int i = 0; i < 1'000; ++i) {
        do_not_optimize(run(depth, fail));
    }

    std::vector<double> values;
    values.reserve(static_cast<size_t>(samples));

    for (int sample = 0; sample < samples; ++sample) {
        const auto start = std::chrono::steady_clock::now();
        int sink = 0;
        for (int i = 0; i < batch; ++i) {
            sink ^= run(depth, fail);
        }
        const auto end = std::chrono::steady_clock::now();
        do_not_optimize(sink);

        double elapsed = static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
        if (batch == 1) {
            elapsed -= timer_overhead;
            if (elapsed < 0) elapsed = 0;
        }
        values.push_back(elapsed / static_cast<double>(batch));
    }

    std::sort(values.begin(), values.end());
    return values;
}

void record_row(const char *name, int depth, bool fail, int batch, const std::vector<double> &values) {
    double sum = 0;
    for (const double value : values)
        sum += value;
    const double mean = values.empty() ? 0 : sum / static_cast<double>(values.size());

    std::string key = std::string("tail.") + name + ".d" + std::to_string(depth) + (fail ? ".fail" : ".ok");
    auto record = [&](const char *stat, double value) { mcpplibs::mtest::metric(key + "." + stat, value, "ns"); };
    record("p50", percentile(values, 0.50));
    record("p90", percentile(values, 0.90));
    record("p99", percentile(values, 0.99));
    record("p999", percentile(values, 0.999));
    record("max", values.empty() ? 0.0 : values.back());
    record("mean", mean);
    (void)batch;
}

}   // namespace

mcpplibs::mtest::Bench tail{"tail", tag{"[bench][tail]"}, [] {
                                const double overhead = timer_overhead_ns();
                                mcpplibs::mtest::metric("tail.timer_overhead", overhead, "ns");

                                struct Case final {
                                    int depth;
                                    bool fail;
                                };
                                constexpr Case cases[] = {
                                    {    0, false},
                                    {    0,  true},
                                    {   10,  true},
                                    {  100,  true},
                                    {1'000,  true},
                                };

                                constexpr int deep_samples = 2'000;
                                constexpr int shallow_samples = 1'000;

                                for (const Scheme &scheme : schemes) {
                                    for (const Case &test : cases) {
                                        if (scheme.failure_only && !test.fail) continue;
                                        const int batch = batch_for_depth(test.depth);
                                        const int samples = batch == 1 ? deep_samples : shallow_samples;
                                        const auto values =
                                            measure(scheme.run, test.depth, test.fail, samples, batch, overhead);
                                        record_row(scheme.name, test.depth, test.fail, batch, values);
                                    }
                                }
                            }};
