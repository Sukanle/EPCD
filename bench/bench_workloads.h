#ifndef EPCD_BENCH_WORKLOADS_H
#define EPCD_BENCH_WORKLOADS_H

#include <cerrno>
#include <cstdint>
#include <string>
#include <system_error>

#include <boost/outcome/result.hpp>

#include "SKL/EPCD/EPCD.h"

// Shared workloads for the first benchmark pass. Every scheme performs the same
// recursive propagation with an int payload; the leaf is the only place that
// decides success/failure. Keep the functions noinline so depth is not folded
// away by the optimizer.

#if defined(_MSC_VER)
#  define EPCD_BENCH_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#  define EPCD_BENCH_NOINLINE __attribute__((noinline))
#else
#  define EPCD_BENCH_NOINLINE
#endif

namespace epcd_bench {

inline constexpr skl::epcd::DomainId bench_domain = skl::epcd::domain::usr_party_begin + 0X123;
inline constexpr skl::epcd::ErrorValue bench_error_value = 42;

#define EPCD_BENCH_ERROR_LIST(X) X(failure, 42, "benchmark failure", ::skl::epcd::GenericCondition::io_error)

EPCD_DEFINE_STATIC_DOMAIN(BenchError, bench_domain, "BENCH", EPCD_BENCH_ERROR_LIST);

inline std::error_code error_code() noexcept {
    struct Category final : std::error_category {
        [[nodiscard]] const char *name() const noexcept override { return "epcd-benchmark"; }
        [[nodiscard]] std::string message(int) const override { return "benchmark failure"; }
    };
    static const Category category;
    return std::error_code{bench_error_value, category};
}

struct BenchException final {
    int code;
};

// ---------------------------------------------------------------------------
// Plain return code (absolute lower bound)
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline int plain_leaf(int &out, bool fail) noexcept {
    if (fail) return bench_error_value;
    out = 7;
    return 0;
}

EPCD_BENCH_NOINLINE inline int plain_chain(int depth, bool fail, int &out) noexcept {
    if (depth == 0) return plain_leaf(out, fail);
    return plain_chain(depth - 1, fail, out);
}

// ---------------------------------------------------------------------------
// errno
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline int errno_leaf(int &out, bool fail) noexcept {
    if (fail) {
        errno = bench_error_value;
        return -1;
    }
    errno = 0;
    out = 7;
    return 0;
}

EPCD_BENCH_NOINLINE inline int errno_chain(int depth, bool fail, int &out) noexcept {
    if (depth == 0) return errno_leaf(out, fail);
    return errno_chain(depth - 1, fail, out);
}

// ---------------------------------------------------------------------------
// std::error_code
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline std::error_code ec_leaf(int &out, bool fail) noexcept {
    if (fail) return error_code();
    out = 7;
    return {};
}

EPCD_BENCH_NOINLINE inline std::error_code ec_chain(int depth, bool fail, int &out) noexcept {
    if (depth == 0) return ec_leaf(out, fail);
    return ec_chain(depth - 1, fail, out);
}

// ---------------------------------------------------------------------------
// EPCD Status (16-byte erased status)
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline skl::epcd::Status epcd_status_leaf(int &out, bool fail) noexcept {
    if (fail) return skl::epcd::make_error(bench_domain, bench_error_value);
    out = 7;
    return skl::epcd::Status::success();
}

EPCD_BENCH_NOINLINE inline skl::epcd::Status epcd_status_chain(int depth, bool fail, int &out) noexcept {
    if (depth == 0) return epcd_status_leaf(out, fail);
    const skl::epcd::Status status = epcd_status_chain(depth - 1, fail, out);
    if (!status) return status;
    return skl::epcd::Status::success();
}

// ---------------------------------------------------------------------------
// EPCD typed status (4-byte BasicStatus)
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline BenchError_status epcd_typed_status_leaf(int &out, bool fail) noexcept {
    if (fail) return BenchError_status{epcd_bench::make_basic_error(BenchError::failure)};
    out = 7;
    return BenchError_status::success();
}

EPCD_BENCH_NOINLINE inline BenchError_status epcd_typed_status_chain(int depth, bool fail, int &out) noexcept {
    if (depth == 0) return epcd_typed_status_leaf(out, fail);
    const BenchError_status status = epcd_typed_status_chain(depth - 1, fail, out);
    if (!status.ok()) return status;
    return BenchError_status::success();
}

// ---------------------------------------------------------------------------
// EPCD Result<int>
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline skl::epcd::Result<int> epcd_result_leaf(bool fail) noexcept {
    if (fail) return skl::epcd::make_error(bench_domain, bench_error_value);
    return 7;
}

EPCD_BENCH_NOINLINE inline skl::epcd::Result<int> epcd_result_chain(int depth, bool fail) noexcept {
    if (depth == 0) return epcd_result_leaf(fail);
    auto result = epcd_result_chain(depth - 1, fail);
    if (!result) return result.error();
    return result.value();
}

// ---------------------------------------------------------------------------
// Boost.Outcome result
// ---------------------------------------------------------------------------

using BoostResult = boost::outcome_v2::result<int, std::error_code>;

EPCD_BENCH_NOINLINE inline BoostResult boost_result_leaf(bool fail) noexcept {
    if (fail) return error_code();
    return 7;
}

EPCD_BENCH_NOINLINE inline BoostResult boost_result_chain(int depth, bool fail) noexcept {
    if (depth == 0) return boost_result_leaf(fail);
    auto result = boost_result_chain(depth - 1, fail);
    if (!result) return result.error();
    return result.value();
}

// ---------------------------------------------------------------------------
// Dynamic exceptions
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline int exception_leaf(bool fail) {
    if (fail) throw BenchException{bench_error_value};
    return 7;
}

EPCD_BENCH_NOINLINE inline int exception_chain(int depth, bool fail) {
    if (depth == 0) return exception_leaf(fail);
    return exception_chain(depth - 1, fail);
}

}   // namespace epcd_bench

#endif   // EPCD_BENCH_WORKLOADS_H
