#include <catch2/catch_test_macros.hpp>

#include <stddef.h>

#include <string>
#include <type_traits>

#include "SKL/EPCD/EPCD.h"

using namespace skl::epcd;

TEST_CASE("generic conditions have a frozen numeric identity", "[condition]") {
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::unknown) == -1);
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::none) == 0);
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::address_family_not_supported) == 1);
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::address_in_use) == 2);
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::permission_denied) == 62);
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::timed_out) == 72);
    STATIC_REQUIRE(static_cast<ErrorValue>(GenericCondition::wrong_protocol_type) == 78);
    STATIC_REQUIRE(generic_condition_max == 78);
}

TEST_CASE("no condition normalizes to all-zero", "[condition]") {
    constexpr ErrorCondition none = make_condition(GenericCondition::none);
    STATIC_REQUIRE(none == no_condition);
    STATIC_REQUIRE(none.is_none());
    STATIC_REQUIRE(none.is_canonical());
    STATIC_REQUIRE(none.domain == invalid_domain);
    STATIC_REQUIRE(none.value == 0);
    STATIC_REQUIRE(to_generic_condition(none) == GenericCondition::none);
}

TEST_CASE("every generic condition round-trips through the condition category", "[condition]") {
    for (ErrorValue value = 1; value <= generic_condition_max; ++value) {
        const auto condition = static_cast<GenericCondition>(value);
        const ErrorCondition encoded = make_condition(condition);

        REQUIRE(encoded.domain == domain::condition);
        REQUIRE(encoded.value == value);
        REQUIRE_FALSE(encoded.is_none());
        REQUIRE(encoded.is_canonical());
        REQUIRE(to_generic_condition(encoded) == condition);
        REQUIRE(to_string(condition) != nullptr);
        REQUIRE(std::string(to_string(condition)) != "unknown");
    }
}

TEST_CASE("unclassified values are never treated as no condition", "[condition]") {
    STATIC_REQUIRE(
        to_generic_condition(ErrorCondition{domain::condition, static_cast<ErrorValue>(GenericCondition::unknown)})
        == GenericCondition::unknown);
    STATIC_REQUIRE(to_generic_condition(ErrorCondition{domain::condition, generic_condition_max + 1})
                   == GenericCondition::unknown);
    STATIC_REQUIRE(to_generic_condition(ErrorCondition{domain::condition, -5}) == GenericCondition::unknown);

    // A condition from another category is not silently reinterpreted as a
    // generic one, even when its numeric value happens to match.
    STATIC_REQUIRE(to_generic_condition(ErrorCondition{domain::usr_party_begin, 72}) == GenericCondition::unknown);

    REQUIRE(std::string(to_string(GenericCondition::unknown)) == "unknown");
    REQUIRE(std::string(to_string(static_cast<GenericCondition>(generic_condition_max + 1))) == "unknown");
}

TEST_CASE("ErrorCondition is a plain fixed-layout value", "[condition]") {
    STATIC_REQUIRE(std::is_standard_layout_v<ErrorCondition>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<ErrorCondition>);
    STATIC_REQUIRE(std::is_trivially_destructible_v<ErrorCondition>);
    STATIC_REQUIRE(sizeof(ErrorCondition) == 16);
    STATIC_REQUIRE(alignof(ErrorCondition) == 8);
    STATIC_REQUIRE(offsetof(ErrorCondition, domain) == 0);
    STATIC_REQUIRE(offsetof(ErrorCondition, value) == 8);

    constexpr ErrorCondition left = make_condition(GenericCondition::timed_out);
    constexpr ErrorCondition right = make_condition(GenericCondition::timed_out);
    constexpr ErrorCondition other = make_condition(GenericCondition::permission_denied);
    STATIC_REQUIRE(left == right);
    STATIC_REQUIRE(left != other);
}
