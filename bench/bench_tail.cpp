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
    {       "wide_plain",        &run_wide_plain, false},
    {         "optional",          &run_optional, false},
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

void print_row(const char *name, int depth, bool fail, int batch, const std::vector<double> &values) {
    double sum = 0;
    for (const double value : values)
        sum += value;
    const double mean = values.empty() ? 0 : sum / static_cast<double>(values.size());

    std::printf("%s,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n", name, depth, fail ? 1 : 0, batch,
        percentile(values, 0.50), percentile(values, 0.90), percentile(values, 0.99), percentile(values, 0.999),
        values.empty() ? 0.0 : values.back(), mean);
}

}   // namespace

int main() {
    const double overhead = timer_overhead_ns();
    std::fprintf(stderr, "# timer_overhead_ns=%.2f\n", overhead);
    std::printf("scheme,depth,failure,batch,p50_ns,p90_ns,p99_ns,p999_ns,max_ns,mean_ns\n");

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
            const auto values = measure(scheme.run, test.depth, test.fail, samples, batch, overhead);
            print_row(scheme.name, test.depth, test.fail, batch, values);
        }
    }
    return 0;
}
