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

#ifndef EPCD_BENCH_WORKLOADS_HPP
#define EPCD_BENCH_WORKLOADS_HPP

#include <SKL/EPCD/Macros.h>
#include <errno.h>

#include "bench_compat.hpp"

// This header is included after `import std.compat;` and `import skl.epcd;`.
// It keeps the shared benchmark workloads header-only so the test-support
// package does not need a dependency on skl.epcd (which would form a
// dev-dependency cycle with the packages whose tests use it).

// Shared workloads for the error-path benchmark suite. Every scheme performs
// the same recursive propagation with an int payload; the leaf is the only
// place that decides success/failure. Keep the functions noinline so depth is
// not folded away by the optimizer.

namespace skl::epcd::test::workloads {

inline constexpr skl::epcd::DomainId bench_domain = skl::epcd::make_user_domain(2, 0, 0) + 0X123;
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

// Portable fault injection. The old suite had a libfiu variant; libfiu is not
// available in the mcpp index, so this rate-driven injector is the only path.
// The measured propagation code is identical.
inline std::atomic<std::uint32_t> fault_rate{0};
inline std::atomic<std::uint32_t> fault_counter{0};

inline void configure_fault(std::uint32_t rate) noexcept {
    fault_rate.store(rate > 100 ? 100 : rate, std::memory_order_relaxed);
    fault_counter.store(0, std::memory_order_relaxed);
}

inline bool portable_fault_fail(const char *point) noexcept {
    (void)point;
    const std::uint32_t rate = fault_rate.load(std::memory_order_relaxed);
    if (rate == 0) return false;
    if (rate >= 100) return true;
    return (fault_counter.fetch_add(1, std::memory_order_relaxed) % 100U) < rate;
}

inline bool injected_failure(const char *name) noexcept {
    return fault_rate.load(std::memory_order_relaxed) != 0 && portable_fault_fail(name);
}

// ---------------------------------------------------------------------------
// Plain return code (absolute lower bound)
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline int plain_leaf(int &out, bool fail) noexcept {
    if (fail || injected_failure("epcd/leaf")) return bench_error_value;
    out = 7;
    return 0;
}

EPCD_BENCH_NOINLINE inline int plain_chain(int depth, bool fail, int &out) noexcept {
    if (depth == 0) return plain_leaf(out, fail);
    return plain_chain(depth - 1, fail, out);
}

// ---------------------------------------------------------------------------
// Size-controlled value return (24 bytes, no error identity)
//
// Result<int> is a 24-byte value-or-error return. This POD has the same size,
// alignment and return convention but no variant/error machinery, so it
// separates "returning 24 bytes through the chain" from "using Result".
// ---------------------------------------------------------------------------

struct alignas(8) WidePlain final {
    int code;
    int value;
    std::uint32_t pad[4];
};

static_assert(sizeof(WidePlain) == 24, "wide plain must match Result<int> size");
static_assert(alignof(WidePlain) == 8, "wide plain must match Result<int> alignment");
static_assert(sizeof(skl::epcd::Result<int>) == sizeof(WidePlain), "size control must track Result<int>");
static_assert(alignof(skl::epcd::Result<int>) == alignof(WidePlain), "alignment control must track Result<int>");

EPCD_BENCH_NOINLINE inline WidePlain wide_plain_leaf(bool fail) noexcept {
    if (fail || injected_failure("epcd/leaf")) return WidePlain{bench_error_value, 0, {}};
    return WidePlain{0, 7, {}};
}

EPCD_BENCH_NOINLINE inline WidePlain wide_plain_chain(int depth, bool fail) noexcept {
    if (depth == 0) return wide_plain_leaf(fail);
    const WidePlain result = wide_plain_chain(depth - 1, fail);
    return result;
}

// ---------------------------------------------------------------------------
// Value-or-error API with a small payload (8 bytes, no error identity)
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline std::optional<int> optional_leaf(bool fail) noexcept {
    if (fail || injected_failure("epcd/leaf")) return std::nullopt;
    return 7;
}

EPCD_BENCH_NOINLINE inline std::optional<int> optional_chain(int depth, bool fail) noexcept {
    if (depth == 0) return optional_leaf(fail);
    const std::optional<int> result = optional_chain(depth - 1, fail);
    if (!result) return std::nullopt;
    return *result;
}

// ---------------------------------------------------------------------------
// errno
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline int errno_leaf(int &out, bool fail) noexcept {
    if (fail || injected_failure("epcd/leaf")) {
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
    if (fail || injected_failure("epcd/leaf")) return error_code();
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
    if (fail || injected_failure("epcd/leaf")) return skl::epcd::make_error(bench_domain, bench_error_value);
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
    if (fail || injected_failure("epcd/leaf")) return BenchError_status{make_basic_error(BenchError::failure)};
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
    if (fail || injected_failure("epcd/leaf")) return skl::epcd::make_error(bench_domain, bench_error_value);
    return 7;
}

EPCD_BENCH_NOINLINE inline skl::epcd::Result<int> epcd_result_chain(int depth, bool fail) noexcept {
    if (depth == 0) return epcd_result_leaf(fail);
    auto result = epcd_result_chain(depth - 1, fail);
    if (!result) return result.error();
    return result.value();
}

// ---------------------------------------------------------------------------
// std::expected result (the portable stand-in for Boost.Outcome)
// ---------------------------------------------------------------------------

using StdExpected = std::expected<int, std::error_code>;

EPCD_BENCH_NOINLINE inline StdExpected std_expected_leaf(bool fail) noexcept {
    if (fail || injected_failure("epcd/leaf")) return std::unexpected(error_code());
    return 7;
}

EPCD_BENCH_NOINLINE inline StdExpected std_expected_chain(int depth, bool fail) noexcept {
    if (depth == 0) return std_expected_leaf(fail);
    auto result = std_expected_chain(depth - 1, fail);
    if (!result) return std::unexpected(result.error());
    return *result;
}

// ---------------------------------------------------------------------------
// ErasedError with a rich pointer payload (failure-only)
// ---------------------------------------------------------------------------

struct RichPayload final {
    skl::epcd::ErrorValue value;
    const char *text;
};

inline constexpr skl::epcd::DomainId rich_domain = skl::epcd::make_user_domain(2, 0, 0) + 0X456;
inline RichPayload rich_payload{bench_error_value, "rich benchmark failure"};

inline skl::epcd::DomainId rich_domain_id(const void *) noexcept { return rich_domain; }

inline uint32_t rich_name(const void *, char *buffer, uint32_t capacity) noexcept {
    return skl::epcd::write_text("RICH", buffer, capacity);
}

inline uint32_t rich_message(const void *, skl::epcd::ErasedPayload payload, char *buffer, uint32_t capacity) noexcept {
    const auto *rich = reinterpret_cast<const RichPayload *>(payload);
    return skl::epcd::write_text(rich != nullptr ? rich->text : nullptr, buffer, capacity);
}

inline bool rich_condition(const void *, skl::epcd::ErasedPayload, skl::epcd::DomainId *condition_domain,
    skl::epcd::ErrorValue *condition_value) noexcept {
    const auto condition = skl::epcd::make_condition(skl::epcd::GenericCondition::timed_out);
    *condition_domain = condition.domain;
    *condition_value = condition.value;
    return true;
}

inline bool rich_equivalent(const void *, skl::epcd::ErasedPayload, skl::epcd::ErrorCondition condition) noexcept {
    return condition == skl::epcd::make_condition(skl::epcd::GenericCondition::timed_out);
}

inline skl::epcd::Error rich_to_error(const void *, skl::epcd::ErasedPayload payload) noexcept {
    const auto *rich = reinterpret_cast<const RichPayload *>(payload);
    return skl::epcd::make_error(rich_domain, rich != nullptr ? rich->value : 0);
}

inline const skl::epcd::ErasedDomainVTable rich_vtable{
    sizeof(skl::epcd::ErasedDomainVTable),
    skl::epcd::erased_domain_vtable_version,
    &rich_domain_id,
    &rich_name,
    &rich_message,
    &rich_condition,
    &rich_equivalent,
    &rich_to_error,
};

inline const skl::epcd::ErasedDomain rich_erased_domain{&rich_vtable, nullptr};

EPCD_BENCH_NOINLINE inline skl::epcd::ErasedError erased_rich_leaf() noexcept {
    return skl::epcd::ErasedError{rich_erased_domain, reinterpret_cast<skl::epcd::ErasedPayload>(&rich_payload)};
}

EPCD_BENCH_NOINLINE inline skl::epcd::ErasedError erased_rich_chain(int depth) noexcept {
    if (depth == 0) return erased_rich_leaf();
    return erased_rich_chain(depth - 1);
}

// ---------------------------------------------------------------------------
// Dynamic exceptions
// ---------------------------------------------------------------------------

EPCD_BENCH_NOINLINE inline int exception_leaf(bool fail) {
    if (fail || injected_failure("epcd/leaf")) throw BenchException{bench_error_value};
    return 7;
}

EPCD_BENCH_NOINLINE inline int exception_chain(int depth, bool fail) {
    if (depth == 0) return exception_leaf(fail);
    return exception_chain(depth - 1, fail);
}

}   // namespace skl::epcd::test::workloads

#endif   // EPCD_BENCH_WORKLOADS_HPP
