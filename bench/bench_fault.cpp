// Portable fault injection for platforms without libfiu.
//
// The injector is intentionally small: one global rate for the epcd/leaf point,
// a relaxed atomic read on the fast path, and a counter only for rates below
// 100%. Build this target on Windows (libfiu is POSIX-only) or anywhere the
// external dependency is not available.
//
// Environment:
//   EPCD_BENCH_FAULT_RATE=0..100   failure percentage (default 100)

#include <benchmark/benchmark.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "bench_workloads.h"
#include "bench_injected.h"


namespace {

std::atomic<uint32_t> fault_rate{0};
std::atomic<uint32_t> fault_counter{0};

void configure_fault(uint32_t rate) noexcept {
    fault_rate.store(rate > 100 ? 100 : rate, std::memory_order_relaxed);
    fault_counter.store(0, std::memory_order_relaxed);
}

}   // namespace

namespace epcd_bench {

bool portable_fault_fail(const char *point) noexcept {
    (void)point;
    const uint32_t rate = fault_rate.load(std::memory_order_relaxed);
    if (rate == 0) return false;
    if (rate >= 100) return true;
    return (fault_counter.fetch_add(1, std::memory_order_relaxed) % 100u) < rate;
}

}   // namespace epcd_bench

int main(int argc, char **argv) {
    uint32_t rate = 100;
    if (const char *env = std::getenv("EPCD_BENCH_FAULT_RATE")) {
        const unsigned long parsed = std::strtoul(env, nullptr, 10);
        rate = parsed > 100 ? 100 : static_cast<uint32_t>(parsed);
    }
    configure_fault(rate);
    std::fprintf(stderr, "portable fault injection: epcd/leaf rate=%u%%\n", rate);

    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    benchmark::RunSpecifiedBenchmarks();
    return 0;
}
