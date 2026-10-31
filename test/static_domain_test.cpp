#include <catch2/catch_test_macros.hpp>

#include <string>

#include "SKL/EPCD/EPCD.h"

namespace {

#define TEST_ERROR_LIST(X)                                                         \
    X(ok, 0, "Success", ::skl::epcd::GenericCondition::none)                       \
    X(timeout, 1, "Operation timed out", ::skl::epcd::GenericCondition::timed_out) \
    X(denied, 2, "Permission denied", ::skl::epcd::GenericCondition::permission_denied)

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::domain::usr_party_begin, "TEST", TEST_ERROR_LIST);

}   // namespace

using namespace skl::epcd;

TEST_CASE("static domain tables expose identity, names and messages", "[static_domain]") {
    STATIC_REQUIRE(TestError_domain.descriptor.domain == domain::usr_party_begin);
    STATIC_REQUIRE(TestError_domain.descriptor.interface_hash == 0);
    STATIC_REQUIRE(TestError_domain.descriptor.version == domain_descriptor_version);
    STATIC_REQUIRE(TestError_domain.error_count == 3);
    REQUIRE(std::string(TestError_domain.name) == "TEST");

    STATIC_REQUIRE(static_cast<ErrorValue>(TestError::ok) == 0);
    STATIC_REQUIRE(static_cast<ErrorValue>(TestError::timeout) == 1);
    STATIC_REQUIRE(static_cast<ErrorValue>(TestError::denied) == 2);

    REQUIRE(std::string(to_string(TestError::ok)) == "ok");
    REQUIRE(std::string(to_string(TestError::timeout)) == "timeout");
    REQUIRE(std::string(message(TestError::timeout)) == "Operation timed out");
    REQUIRE(find_error(TestError::denied) != nullptr);
    REQUIRE(std::string(find_error(TestError::denied)->name) == "denied");
}

TEST_CASE("static domain success normalizes and conditions stay generic", "[static_domain]") {
    STATIC_REQUIRE(make_error_code(TestError::ok) == success);
    STATIC_REQUIRE(make_error_code(TestError::timeout).domain == domain::usr_party_begin);
    STATIC_REQUIRE(make_error_code(TestError::timeout).value == 1);
    REQUIRE(default_condition(TestError::timeout) == make_condition(GenericCondition::timed_out));
    REQUIRE(default_condition(TestError::denied) == make_condition(GenericCondition::permission_denied));
}

TEST_CASE("unknown static codes fail closed", "[static_domain]") {
    constexpr auto unknown_code = static_cast<TestError>(99);
    REQUIRE(find_error(unknown_code) == nullptr);
    STATIC_REQUIRE(message(unknown_code) == nullptr);
    REQUIRE(std::string(to_string(unknown_code)) == "unknown");
    REQUIRE(default_condition(unknown_code) == make_condition(GenericCondition::unknown));
}

TEST_CASE("the built-in core domain declares EPCD's own codes", "[static_domain][core]") {
    STATIC_REQUIRE(CoreError_domain.descriptor.domain == domain::core);
    STATIC_REQUIRE(CoreError_domain.error_count == 8);
    REQUIRE(std::string(CoreError_domain.name) == "EPCD");

    STATIC_REQUIRE(make_error_code(CoreError::success) == success);
    STATIC_REQUIRE(make_error_code(CoreError::unknown_domain).value == 2);
    REQUIRE(std::string(to_string(CoreError::provider_unavailable)) == "provider_unavailable");
    REQUIRE(default_condition(CoreError::unsupported_version) == make_condition(GenericCondition::not_supported));
}
