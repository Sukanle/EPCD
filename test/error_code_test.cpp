#include <catch2/catch_test_macros.hpp>

#include <stddef.h>

#include <type_traits>

#include "SKL/EPCD/EPCD.h"

using namespace skl::epcd;

TEST_CASE("default ErrorCode is a canonical success", "[error_code]") {
    constexpr ErrorCode code{};
    STATIC_REQUIRE(code.ok());
    STATIC_REQUIRE_FALSE(code.failed());
    STATIC_REQUIRE(code.is_canonical());
    STATIC_REQUIRE(code == success);
    STATIC_REQUIRE(code.normalized() == success);
}

TEST_CASE("make_error_code normalizes success and preserves failures", "[error_code]") {
    constexpr ErrorCode failure = make_error_code(domain::usr_party_begin, 42);
    STATIC_REQUIRE(failure.failed());
    STATIC_REQUIRE_FALSE(failure.ok());
    STATIC_REQUIRE(failure.domain == domain::usr_party_begin);
    STATIC_REQUIRE(failure.value == 42);
    STATIC_REQUIRE(failure.is_canonical());

    // A zero value is success even if the caller supplies a domain; the helper
    // discards that domain instead of storing a contradictory record.
    constexpr ErrorCode normalized = make_error_code(domain::usr_party_begin, 0);
    STATIC_REQUIRE(normalized.ok());
    STATIC_REQUIRE(normalized == success);
    STATIC_REQUIRE(normalized.domain == invalid_domain);
    STATIC_REQUIRE(normalized.is_canonical());

    // The helper cannot repair a failure with no domain. The record is storable
    // and comparable, but is_canonical() must expose the violation.
    constexpr ErrorCode domainless = make_error_code(invalid_domain, 7);
    STATIC_REQUIRE(domainless.failed());
    STATIC_REQUIRE_FALSE(domainless.is_canonical());

    // A brace-initialized zero value with a domain is success by value, but not
    // canonical until normalized.
    constexpr ErrorCode raw{domain::usr_party_begin, 0};
    STATIC_REQUIRE(raw.ok());
    STATIC_REQUIRE_FALSE(raw.is_canonical());
    STATIC_REQUIRE(raw.normalized() == success);
}

TEST_CASE("ErrorCode is a plain fixed-layout value", "[error_code]") {
    STATIC_REQUIRE(std::is_standard_layout_v<ErrorCode>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<ErrorCode>);
    STATIC_REQUIRE(std::is_trivially_destructible_v<ErrorCode>);
    STATIC_REQUIRE(sizeof(ErrorCode) == 16);
    STATIC_REQUIRE(alignof(ErrorCode) == 8);
    STATIC_REQUIRE(offsetof(ErrorCode, domain) == 0);
    STATIC_REQUIRE(offsetof(ErrorCode, value) == 8);

    constexpr ErrorCode left = make_error_code(domain::usr_party_begin, 3);
    constexpr ErrorCode right = make_error_code(domain::usr_party_begin, 3);
    constexpr ErrorCode same_value_other_domain = make_error_code(domain::usr_party_begin + 1, 3);
    STATIC_REQUIRE(left == right);
    STATIC_REQUIRE(left != same_value_other_domain);
}
