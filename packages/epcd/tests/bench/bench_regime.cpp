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

#if defined(_MSC_VER)
#  include <intrin.h>
#elif defined(__x86_64__) || defined(__i386__)
#  include <x86intrin.h>
#endif

#include "bench_compat.hpp"

import std.compat;
import skl.epcd.test.support;
import mcpplibs.mtest;
import skl.epcd;

#include "epcd_bench_workloads.hpp"

namespace epcd_bench = skl::epcd::test::workloads;

using mcpplibs::mtest::tag;

namespace {

volatile unsigned sink = 0;
volatile bool runtime_fail = true;

EPCD_BENCH_NOINLINE int loop_plain_step(int code, int &out) noexcept {
    if (code != 0) return code;
    out = 7;
    return 0;
}

EPCD_BENCH_NOINLINE epcd_bench::BenchError_status loop_typed_step(
    epcd_bench::BenchError_status status, int &out) noexcept {
    if (!status.ok()) return status;
    out = 7;
    return epcd_bench::BenchError_status::success();
}

EPCD_BENCH_NOINLINE skl::epcd::Result<int> loop_result_step(skl::epcd::Result<int> result) noexcept {
    if (!result) return result.error();
    return result.value();
}

EPCD_BENCH_NOINLINE int run_shifted(int depth, bool fail, std::size_t shift) noexcept {
#if defined(_MSC_VER)
    volatile unsigned char *padding = static_cast<volatile unsigned char *>(_alloca(shift));
#else
    volatile unsigned char *padding = static_cast<volatile unsigned char *>(__builtin_alloca(shift));
#endif
    if (shift != 0) padding[0] = 0;
    EPCD_BENCH_OPAQUE(padding);
    int out = 0;
    return epcd_bench::plain_chain(depth, fail, out);
}

std::uint64_t read_tsc() noexcept {
#if defined(_MSC_VER) || defined(__x86_64__) || defined(__i386__)
    return __rdtsc();
#else
    return 0;
#endif
}

enum class Mode {
    recursive,
    loop_plain,
    loop_typed,
    loop_result,
    shift
};

struct Measurement {
    double ns_per_frame;
    double tsc_per_frame;
};

void warmup(Mode mode, int depth, std::size_t shift) {
    const bool fail = runtime_fail;
    for (int i = 0; i < 200; ++i) {
        if (mode == Mode::recursive) {
            int out = 0;
            sink += static_cast<unsigned>(epcd_bench::plain_chain(depth, fail, out));
        } else if (mode == Mode::loop_plain) {
            int code = epcd_bench::bench_error_value;
            int out = 0;
            for (int j = 0; j < depth; ++j) {
                EPCD_BENCH_OPAQUE(code);
                code = loop_plain_step(code, out);
            }
            sink += static_cast<unsigned>(code) + static_cast<unsigned>(out);
        } else if (mode == Mode::loop_typed) {
            epcd_bench::BenchError_status status = epcd_bench::make_basic_status(epcd_bench::BenchError::failure);
            int out = 0;
            for (int j = 0; j < depth; ++j) {
                EPCD_BENCH_BARRIER();
                EPCD_BENCH_OPAQUE(out);
                status = loop_typed_step(status, out);
            }
            sink += status.error().value() + static_cast<unsigned>(out);
        } else if (mode == Mode::loop_result) {
            skl::epcd::Result<int> result =
                skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value);
            for (int j = 0; j < depth; ++j) {
                EPCD_BENCH_BARRIER();
                result = loop_result_step(result);
            }
            sink += static_cast<unsigned>(result.error().value);
        } else {
            sink += static_cast<unsigned>(run_shifted(depth, fail, shift));
        }
    }
}

Measurement measure(Mode mode, int depth, int reps, std::size_t shift) {
    const bool fail = runtime_fail;
    warmup(mode, depth, shift);

    int local = 0;
    const auto start = std::chrono::steady_clock::now();
    const std::uint64_t tsc_start = read_tsc();

    for (int i = 0; i < reps; ++i) {
        if (mode == Mode::recursive) {
            int out = 0;
            sink += static_cast<unsigned>(epcd_bench::plain_chain(depth, fail, out));
        } else if (mode == Mode::loop_plain) {
            int code = epcd_bench::bench_error_value;
            int out = 0;
            for (int j = 0; j < depth; ++j) {
                EPCD_BENCH_OPAQUE(code);
                code = loop_plain_step(code, out);
            }
            sink += static_cast<unsigned>(code) + static_cast<unsigned>(out);
        } else if (mode == Mode::loop_typed) {
            epcd_bench::BenchError_status status = epcd_bench::make_basic_status(epcd_bench::BenchError::failure);
            int out = 0;
            for (int j = 0; j < depth; ++j) {
                EPCD_BENCH_BARRIER();
                EPCD_BENCH_OPAQUE(out);
                status = loop_typed_step(status, out);
            }
            sink += status.error().value() + static_cast<unsigned>(out);
        } else if (mode == Mode::loop_result) {
            skl::epcd::Result<int> result =
                skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value);
            for (int j = 0; j < depth; ++j) {
                EPCD_BENCH_BARRIER();
                result = loop_result_step(result);
            }
            sink += static_cast<unsigned>(result.error().value);
        } else {
            sink += static_cast<unsigned>(run_shifted(depth, fail, shift));
        }
    }

    const std::uint64_t tsc_end = read_tsc();
    const auto end = std::chrono::steady_clock::now();
    const double total_ns =
        static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
    const double frames = static_cast<double>(reps) * depth;
    (void)local;
    return {total_ns / frames, static_cast<double>(tsc_end - tsc_start) / frames};
}

const char *mode_name(Mode mode) noexcept {
    switch (mode) {
        case Mode::recursive:   return "recursive";
        case Mode::loop_plain:  return "loop-plain";
        case Mode::loop_typed:  return "loop-typed";
        case Mode::loop_result: return "loop-result";
        case Mode::shift:       return "shift";
    }
    return "unknown";
}

}   // namespace

mcpplibs::mtest::Bench regime{"regime", tag{"[bench][regime]"}, [] {
                                  constexpr int depth = 1'000;
                                  constexpr int reps = 200;
                                  constexpr Mode modes[] = {
                                      Mode::recursive, Mode::loop_plain, Mode::loop_typed, Mode::loop_result};

                                  for (const Mode mode : modes) {
                                      const Measurement m = measure(mode, depth, reps, 0);
                                      const std::string prefix = std::string("regime.") + mode_name(mode);
                                      mcpplibs::mtest::metric(prefix + ".ns_per_frame", m.ns_per_frame, "ns");
                                      mcpplibs::mtest::metric(prefix + ".tsc_per_frame", m.tsc_per_frame, "tsc");
                                  }

                                  for (const std::size_t shift : {std::size_t{64}, std::size_t{256}}) {
                                      const Measurement m = measure(Mode::shift, depth, reps, shift);
                                      const std::string prefix = std::string("regime.shift") + std::to_string(shift);
                                      mcpplibs::mtest::metric(prefix + ".ns_per_frame", m.ns_per_frame, "ns");
                                      mcpplibs::mtest::metric(prefix + ".tsc_per_frame", m.tsc_per_frame, "tsc");
                                  }
                              }};
