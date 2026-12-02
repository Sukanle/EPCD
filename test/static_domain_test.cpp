#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

#include "SKL/EPCD/EPCD.h"

namespace {

#define TEST_ERROR_LIST(X)                                                         \
    X(timeout, 1, "Operation timed out", ::skl::epcd::GenericCondition::timed_out) \
    X(denied, 2, "Permission denied", ::skl::epcd::GenericCondition::permission_denied)

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::domain::usr_party_begin, "TEST", TEST_ERROR_LIST);

}   // namespace

using namespace skl::epcd;

TEST_CASE("static domain tables expose identity, names and messages", "[static_domain]") {
    STATIC_REQUIRE(TestError_domain.descriptor.domain == domain::usr_party_begin);
    STATIC_REQUIRE(TestError_domain.descriptor.interface_hash == 0);
    STATIC_REQUIRE(TestError_domain.descriptor.version == domain_descriptor_version);
    STATIC_REQUIRE(TestError_domain.error_count == 2);
    REQUIRE(std::string(TestError_domain.name) == "TEST");

    STATIC_REQUIRE(static_cast<ErrorValue>(TestError::timeout) == 1);
    STATIC_REQUIRE(static_cast<ErrorValue>(TestError::denied) == 2);

    REQUIRE(std::string(to_string(TestError::timeout)) == "timeout");
    REQUIRE(std::string(message(TestError::timeout)) == "Operation timed out");
    REQUIRE(find_error(TestError::denied) != nullptr);
    REQUIRE(std::string(find_error(TestError::denied)->name) == "denied");
}

TEST_CASE("static domain errors stay errors and conditions stay generic", "[static_domain]") {
    constexpr Error error = make_error(TestError::timeout);
    STATIC_REQUIRE(error.is_valid());
    STATIC_REQUIRE(error.domain == domain::usr_party_begin);
    STATIC_REQUIRE(error.value == 1);
    STATIC_REQUIRE_FALSE(Status{error}.ok());
    STATIC_REQUIRE(Status::success().ok());
    REQUIRE(default_condition(TestError::timeout) == make_condition(GenericCondition::timed_out));
    REQUIRE(default_condition(TestError::denied) == make_condition(GenericCondition::permission_denied));
}

TEST_CASE("typed static errors are small and erase at the boundary", "[static_domain][typed]") {
    constexpr auto typed = make_basic_error(TestError::timeout);
    STATIC_REQUIRE(sizeof(TestError_error) == sizeof(ErrorValue));
    STATIC_REQUIRE(sizeof(TestError_error) == 4);
    STATIC_REQUIRE(TestError_error::domain_id == domain::usr_party_begin);
    STATIC_REQUIRE(typed.is_valid());
    STATIC_REQUIRE(typed.value() == 1);
    STATIC_REQUIRE(typed.erase() == make_error(TestError::timeout));
    STATIC_REQUIRE(typed == make_condition(GenericCondition::timed_out));
    STATIC_REQUIRE(typed == GenericCondition::timed_out);
    STATIC_REQUIRE_FALSE(typed == make_condition(GenericCondition::permission_denied));
    STATIC_REQUIRE(equivalent(TestError_domain, 1, make_condition(GenericCondition::timed_out)));
    STATIC_REQUIRE(
        equivalent(TestError_domain, make_error(TestError::timeout), make_condition(GenericCondition::timed_out)));

    constexpr auto unknown = make_basic_error(static_cast<TestError>(99));
    STATIC_REQUIRE_FALSE(unknown == make_condition(GenericCondition::unknown));

    constexpr auto typed_status = make_basic_status(TestError::denied);
    STATIC_REQUIRE(sizeof(TestError_status) == 4);
    STATIC_REQUIRE(typed_status.failed());
    STATIC_REQUIRE(typed_status.error() == make_basic_error(TestError::denied));
    STATIC_REQUIRE(typed_status.erase() == Status{make_error(TestError::denied)});

    STATIC_REQUIRE(TestError_status{}.is_uninitialized());
    STATIC_REQUIRE(TestError_status::success().ok());
}

TEST_CASE("typed static errors erase to process-local erased errors", "[static_domain][erased]") {
    constexpr auto typed = make_basic_error(TestError::timeout);
    const ErasedError erased = typed.erase_erased();

    REQUIRE(erased.valid());
    REQUIRE(erased.domain_id() == domain::usr_party_begin);
    REQUIRE(erased.payload() == static_cast<ErasedPayload>(typed.value()));

    char name[16] = {};
    REQUIRE(erased.name(name, sizeof(name)) == std::strlen("TEST"));
    REQUIRE(std::string(name) == "TEST");

    char message[64] = {};
    REQUIRE(erased.message(message, sizeof(message)) == std::strlen("Operation timed out"));
    REQUIRE(std::string(message) == "Operation timed out");

    REQUIRE(erased.condition() == make_condition(GenericCondition::timed_out));
    REQUIRE(erased == make_condition(GenericCondition::timed_out));
    REQUIRE(erased == GenericCondition::timed_out);
    REQUIRE_FALSE(erased == make_condition(GenericCondition::permission_denied));
    REQUIRE(erased.to_error() == make_error(TestError::timeout));

    const ErasedError invalid;
    REQUIRE_FALSE(invalid.valid());
    REQUIRE(invalid.domain_id() == invalid_domain);
    REQUIRE(invalid.name(nullptr, 0) == 0);
    REQUIRE(invalid.message(nullptr, 0) == 0);
    REQUIRE(invalid.condition() == make_condition(GenericCondition::unknown));
    REQUIRE_FALSE(invalid.equivalent(make_condition(GenericCondition::unknown)));
    REQUIRE(invalid.to_error() == uninitialized_error);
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
    STATIC_REQUIRE(CoreError_domain.error_count == 7);
    REQUIRE(std::string(CoreError_domain.name) == "EPCD");

    STATIC_REQUIRE(make_error(CoreError::unknown_domain).value == 2);
    REQUIRE(std::string(to_string(CoreError::provider_unavailable)) == "provider_unavailable");
    REQUIRE(default_condition(CoreError::unsupported_version) == make_condition(GenericCondition::not_supported));
}
