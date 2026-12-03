// Control benchmark for separating deep call/return cost from error-handling
// cost.
//
// The recursive modes use the same workload as bench_tail/bench_models. The
// loop modes perform the same number of error checks and copies but keep the
// call stack at depth 1. The shift mode runs the recursive plain chain with a
// caller-controlled stack offset.
//
// Modes:
//   recursive   deep recursion, plain int
//   loop-plain  loop propagation, plain int
//   loop-typed  loop propagation, BasicStatus
//   loop-result loop propagation, Result<int>
//   shift       deep recursion, plain int, with --shift bytes of caller stack

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#  include <windows.h>
#elif defined(__linux__)
#  include <sched.h>
#endif

#if defined(_MSC_VER)
#  include <intrin.h>
#  include <malloc.h>
#elif defined(__x86_64__) || defined(__i386__)
#  include <x86intrin.h>
#endif

#include "bench_workloads.h"

#if defined(_MSC_VER)
#  define EPCD_BENCH_OPAQUE(value) \
      do {                         \
          (void)(value);           \
          _ReadWriteBarrier();     \
      } while (false)
#  define EPCD_BENCH_BARRIER() _ReadWriteBarrier()
#else
#  define EPCD_BENCH_OPAQUE(value)                     \
      do {                                             \
          asm volatile("" : "+r"(value) : : "memory"); \
      } while (false)
#  define EPCD_BENCH_BARRIER() asm volatile("" : : : "memory")
#endif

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

void pin_cpu(int cpu) noexcept {
#if defined(_WIN32)
    SetProcessAffinityMask(GetCurrentProcess(), static_cast<DWORD_PTR>(1) << cpu);
    SetThreadAffinityMask(GetCurrentThread(), static_cast<DWORD_PTR>(1) << cpu);
#elif defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    sched_setaffinity(0, sizeof(set), &set);
#else
    (void)cpu;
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
    unsigned long long stack_address;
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
    return {total_ns / frames, static_cast<double>(tsc_end - tsc_start) / frames,
        reinterpret_cast<unsigned long long>(&local)};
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

bool parse_mode(const char *text, Mode &mode) noexcept {
    if (std::strcmp(text, "recursive") == 0) {
        mode = Mode::recursive;
        return true;
    }
    if (std::strcmp(text, "loop-plain") == 0) {
        mode = Mode::loop_plain;
        return true;
    }
    if (std::strcmp(text, "loop-typed") == 0) {
        mode = Mode::loop_typed;
        return true;
    }
    if (std::strcmp(text, "loop-result") == 0) {
        mode = Mode::loop_result;
        return true;
    }
    if (std::strcmp(text, "shift") == 0) {
        mode = Mode::shift;
        return true;
    }
    return false;
}

}   // namespace

int main(int argc, char **argv) {
    Mode mode = Mode::recursive;
    int depth = 1'000;
    int reps = 200;
    int cpu = 2;
    std::size_t shift = 0;

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        const bool has_value = i + 1 < argc;
        if (std::strcmp(arg, "--mode") == 0 && has_value) {
            if (!parse_mode(argv[++i], mode)) {
                std::fprintf(stderr, "unknown mode: %s\n", argv[i]);
                return 2;
            }
        } else if (std::strcmp(arg, "--depth") == 0 && has_value) {
            depth = std::atoi(argv[++i]);
        } else if (std::strcmp(arg, "--reps") == 0 && has_value) {
            reps = std::atoi(argv[++i]);
        } else if (std::strcmp(arg, "--cpu") == 0 && has_value) {
            cpu = std::atoi(argv[++i]);
        } else if (std::strcmp(arg, "--shift") == 0 && has_value) {
            shift = std::strtoull(argv[++i], nullptr, 0);
        } else {
            std::fprintf(stderr, "usage: %s [--mode NAME] [--depth N] [--reps N] [--cpu N] [--shift BYTES]\n", argv[0]);
            return 2;
        }
    }

    pin_cpu(cpu);
    const Measurement m = measure(mode, depth, reps, shift);
    const unsigned long long code_address = reinterpret_cast<unsigned long long>(&measure);
    std::printf("mode,shift,depth,ns_per_frame,tsc_per_frame,stack_address,code_address,checksum\n");
    std::printf("%s,%zu,%d,%.3f,%.3f,%llu,%llu,%u\n", mode_name(mode), shift, depth, m.ns_per_frame, m.tsc_per_frame,
        m.stack_address, code_address, sink);
    return 0;
}
