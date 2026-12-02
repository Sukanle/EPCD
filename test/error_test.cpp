#include <catch2/catch_test_macros.hpp>

#include <stddef.h>

#include <type_traits>
#include <utility>

#include "SKL/EPCD/EPCD.h"

using namespace skl::epcd;

TEST_CASE("Error is always a failure", "[error]") {
    constexpr Error unset{};
    STATIC_REQUIRE_FALSE(unset.is_valid());
    STATIC_REQUIRE(unset.is_uninitialized());
    STATIC_REQUIRE(unset == uninitialized_error);

    constexpr Error failure = make_error(domain::usr_party_begin, 42);
    STATIC_REQUIRE(failure.is_valid());
    STATIC_REQUIRE(failure.domain == domain::usr_party_begin);
    STATIC_REQUIRE(failure.value == 42);
    STATIC_REQUIRE(failure != uninitialized_error);

    // A zero value, an invalid domain or the status discriminant never becomes
    // a success code; invalid input normalizes to the uninitialized failure.
    STATIC_REQUIRE_FALSE(make_error(domain::usr_party_begin, 0).is_valid());
    STATIC_REQUIRE_FALSE(make_error(invalid_domain, 7).is_valid());
    STATIC_REQUIRE_FALSE(make_error(domain::status, 7).is_valid());
    STATIC_REQUIRE(make_error(domain::usr_party_begin, 0) == uninitialized_error);
}

TEST_CASE("Error keeps the fixed identity layout", "[error]") {
    STATIC_REQUIRE(std::is_standard_layout_v<Error>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<Error>);
    STATIC_REQUIRE(std::is_trivially_destructible_v<Error>);
    STATIC_REQUIRE(sizeof(Error) == 16);
    STATIC_REQUIRE(alignof(Error) == 8);
    STATIC_REQUIRE(offsetof(Error, domain) == 0);
    STATIC_REQUIRE(offsetof(Error, value) == 8);

    constexpr Error left = make_error(domain::usr_party_begin, 3);
    constexpr Error right = make_error(domain::usr_party_begin, 3);
    constexpr Error same_value_other_domain = make_error(domain::usr_party_begin + 1, 3);
    STATIC_REQUIRE(left == right);
    STATIC_REQUIRE(left != same_value_other_domain);
}

TEST_CASE("Status requires an explicit success", "[status]") {
    constexpr Status unset{};
    STATIC_REQUIRE(unset.failed());
    STATIC_REQUIRE(unset.is_uninitialized());
    STATIC_REQUIRE_FALSE(unset.ok());
    STATIC_REQUIRE_FALSE(static_cast<bool>(unset));

    constexpr Status success = Status::success();
    STATIC_REQUIRE(success.ok());
    STATIC_REQUIRE_FALSE(success.failed());
    STATIC_REQUIRE_FALSE(success.is_uninitialized());
    STATIC_REQUIRE(static_cast<bool>(success));

    constexpr Error failure = make_error(domain::usr_party_begin, 42);
    constexpr Status failed = failure;
    STATIC_REQUIRE(failed.failed());
    STATIC_REQUIRE(failed.error() == failure);
    STATIC_REQUIRE_FALSE(failed.is_uninitialized());

    constexpr Status invalid = Error{};
    STATIC_REQUIRE(invalid.failed());
    STATIC_REQUIRE(invalid.is_uninitialized());
}

TEST_CASE("Status keeps the fixed ABI layout", "[status]") {
    STATIC_REQUIRE(std::is_standard_layout_v<Status>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<Status>);
    STATIC_REQUIRE(std::is_trivially_destructible_v<Status>);
    STATIC_REQUIRE(sizeof(Status) == 16);
    STATIC_REQUIRE(alignof(Status) == 8);
}

TEST_CASE("Result<T> carries a value or an error", "[result]") {
    Result<int> ok{42};
    REQUIRE(ok.has_value());
    REQUIRE(static_cast<bool>(ok));
    REQUIRE(ok.value() == 42);
    REQUIRE(ok.value_or(7) == 42);

    Result<int> bad{make_error(domain::usr_party_begin, 42)};
    REQUIRE_FALSE(bad.has_value());
    REQUIRE_FALSE(static_cast<bool>(bad));
    REQUIRE(bad.error() == make_error(domain::usr_party_begin, 42));
    REQUIRE(bad.value_or(7) == 7);
}

TEST_CASE("Result<void> is Status with explicit success", "[result]") {
    Result<void> unset;
    REQUIRE_FALSE(unset.has_value());
    REQUIRE(unset.error() == uninitialized_error);

    Result<void> ok = Result<void>::success();
    REQUIRE(ok.has_value());
    REQUIRE(static_cast<bool>(ok));
    REQUIRE(static_cast<Status>(ok).ok());

    Result<void> bad{make_error(domain::usr_party_begin, 42)};
    REQUIRE_FALSE(bad.has_value());
    REQUIRE(bad.error() == make_error(domain::usr_party_begin, 42));
}

namespace {

Result<int> parse(bool fail) {
    if (fail) return make_error(domain::usr_party_begin, 42);
    return 42;
}

Result<int> twice(bool fail) {
    Result<int> value = parse(fail);
    EPCD_TRY(auto parsed, std::move(value));
    return parsed * 2;
}

Result<void> check(bool fail) {
    Result<int> value = parse(fail);
    EPCD_TRY_VOID(std::move(value));
    return Result<void>::success();
}

}   // namespace

TEST_CASE("EPCD_TRY and EPCD_TRY_VOID propagate errors", "[result]") {
    const Result<int> ok = twice(false);
    REQUIRE(ok.has_value());
    REQUIRE(ok.value() == 84);

    const Result<int> bad = twice(true);
    REQUIRE_FALSE(bad.has_value());
    REQUIRE(bad.error() == make_error(domain::usr_party_begin, 42));

    REQUIRE(check(false).has_value());
    REQUIRE_FALSE(check(true).has_value());
}

TEST_CASE("Result map and and_then are monadic", "[result]") {
    const Result<int> ok = Result<int>{21}.map([](int value) { return value * 2; });
    REQUIRE(ok.has_value());
    REQUIRE(ok.value() == 42);

    const Result<int> bad =
        Result<int>{make_error(domain::usr_party_begin, 7)}.map([](int value) { return value * 2; });
    REQUIRE_FALSE(bad.has_value());
    REQUIRE(bad.error() == make_error(domain::usr_party_begin, 7));

    const Result<int> chained = Result<int>{21}.and_then([](int value) { return Result<int>{value * 2}; });
    REQUIRE(chained.has_value());
    REQUIRE(chained.value() == 42);

    const Result<int> chained_bad =
        Result<int>{make_error(domain::usr_party_begin, 8)}.and_then([](int value) { return Result<int>{value * 2}; });
    REQUIRE_FALSE(chained_bad.has_value());
    REQUIRE(chained_bad.error() == make_error(domain::usr_party_begin, 8));

    const Result<int> from_void = Result<void>::success().map([] { return 9; });
    REQUIRE(from_void.has_value());
    REQUIRE(from_void.value() == 9);

    const Result<void> void_map = Result<void>::success().map([] {});
    REQUIRE(void_map.has_value());

    const Result<void> discarded = Result<int>{1}.map([](int) {});
    REQUIRE(discarded.has_value());

    const Result<int> and_then_void = Result<void>::success().and_then([] { return Result<int>{10}; });
    REQUIRE(and_then_void.has_value());
    REQUIRE(and_then_void.value() == 10);
}
