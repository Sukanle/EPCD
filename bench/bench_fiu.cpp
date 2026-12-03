#include <benchmark/benchmark.h>

#include <cstdio>

#ifndef FIU_ENABLE
#  define FIU_ENABLE 1
#endif

#include <fiu-control.h>
#include <fiu.h>

#include "bench_workloads.h"
#include "bench_injected.h"

int main(int argc, char **argv) {
    if (fiu_init(0) != 0) {
        std::fprintf(stderr, "libfiu: fiu_init failed\n");
        return 2;
    }
    if (fiu_enable(fiu_point, 1, nullptr, 0) != 0) {
        std::fprintf(stderr, "libfiu: fiu_enable failed\n");
        return 3;
    }

    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    benchmark::RunSpecifiedBenchmarks();

    fiu_disable(fiu_point);
    return 0;
}
