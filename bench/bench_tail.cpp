#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "bench_workloads.h"

namespace {

using Runner = int (*)(int depth, bool fail);

int run_plain(int depth, bool fail) {
    int out = 0;
    const int code = epcd_bench::plain_chain(depth, fail, out);
    return code == 0 ? out : code;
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

int run_boost_outcome(int depth, bool fail) {
    const auto result = epcd_bench::boost_result_chain(depth, fail);
    return result ? result.value() : result.error().value();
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
    {            "errno",             &run_errno, false},
    {   "std_error_code",    &run_std_error_code, false},
    {      "epcd_status",       &run_epcd_status, false},
    {"epcd_typed_status", &run_epcd_typed_status, false},
    {      "epcd_result",       &run_epcd_result, false},
    {    "boost_outcome",     &run_boost_outcome, false},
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

std::vector<uint64_t> measure(Runner run, int depth, bool fail, int samples, int batch) {
    for (int i = 0; i < 1'000; ++i) {
        do_not_optimize(run(depth, fail));
    }

    std::vector<uint64_t> values;
    values.reserve(static_cast<size_t>(samples));

    for (int sample = 0; sample < samples; ++sample) {
        const auto start = std::chrono::steady_clock::now();
        int sink = 0;
        for (int i = 0; i < batch; ++i) {
            sink ^= run(depth, fail);
        }
        const auto end = std::chrono::steady_clock::now();
        do_not_optimize(sink);

        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
        values.push_back(static_cast<uint64_t>(elapsed) / static_cast<uint64_t>(batch));
    }

    std::sort(values.begin(), values.end());
    return values;
}

uint64_t percentile(const std::vector<uint64_t> &sorted, double p) {
    if (sorted.empty()) return 0;
    const size_t index = static_cast<size_t>((sorted.size() - 1) * p);
    return sorted[index];
}

void print_row(const char *name, int depth, bool fail, const std::vector<uint64_t> &values) {
    uint64_t sum = 0;
    for (const uint64_t value : values)
        sum += value;
    const uint64_t mean = values.empty() ? 0 : sum / values.size();

    std::printf("%s,%d,%d,%llu,%llu,%llu,%llu,%llu,%llu\n", name, depth, fail ? 1 : 0,
        static_cast<unsigned long long>(percentile(values, 0.50)),
        static_cast<unsigned long long>(percentile(values, 0.90)),
        static_cast<unsigned long long>(percentile(values, 0.99)),
        static_cast<unsigned long long>(percentile(values, 0.999)),
        static_cast<unsigned long long>(values.empty() ? 0 : values.back()), static_cast<unsigned long long>(mean));
}

}   // namespace

int main() {
    std::printf("scheme,depth,failure,p50_ns,p90_ns,p99_ns,p999_ns,max_ns,mean_ns\n");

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

    constexpr int samples = 1'000;
    constexpr int batch = 8;

    for (const Scheme &scheme : schemes) {
        for (const Case &test : cases) {
            if (scheme.failure_only && !test.fail) continue;
            const auto values = measure(scheme.run, test.depth, test.fail, samples, batch);
            print_row(scheme.name, test.depth, test.fail, values);
        }
    }
    return 0;
}
