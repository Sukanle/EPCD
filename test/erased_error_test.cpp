#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>
#include <type_traits>

#include "SKL/EPCD/EPCD.h"

namespace {

struct RichPayload final {
    skl::epcd::ErrorValue value;
    const char *text;
};

constexpr skl::epcd::DomainId rich_domain = skl::epcd::domain::usr_party_begin + 77;

skl::epcd::DomainId rich_domain_id(const void *) noexcept { return rich_domain; }

uint32_t rich_name(const void *, char *buffer, uint32_t capacity) noexcept {
    return skl::epcd::write_text("RICH", buffer, capacity);
}

uint32_t rich_message(const void *, skl::epcd::ErasedPayload payload, char *buffer, uint32_t capacity) noexcept {
    const auto *rich = reinterpret_cast<const RichPayload *>(payload);
    return skl::epcd::write_text(rich != nullptr ? rich->text : nullptr, buffer, capacity);
}

bool rich_condition(const void *, skl::epcd::ErasedPayload, skl::epcd::DomainId *condition_domain,
    skl::epcd::ErrorValue *condition_value) noexcept {
    const auto condition = skl::epcd::make_condition(skl::epcd::GenericCondition::timed_out);
    *condition_domain = condition.domain;
    *condition_value = condition.value;
    return true;
}

bool rich_equivalent(const void *, skl::epcd::ErasedPayload, skl::epcd::ErrorCondition condition) noexcept {
    return condition == skl::epcd::make_condition(skl::epcd::GenericCondition::timed_out);
}

skl::epcd::Error rich_to_error(const void *, skl::epcd::ErasedPayload payload) noexcept {
    const auto *rich = reinterpret_cast<const RichPayload *>(payload);
    return skl::epcd::make_error(rich_domain, rich != nullptr ? rich->value : 0);
}

const skl::epcd::ErasedDomainVTable rich_vtable{
    sizeof(skl::epcd::ErasedDomainVTable),
    skl::epcd::erased_domain_vtable_version,
    &rich_domain_id,
    &rich_name,
    &rich_message,
    &rich_condition,
    &rich_equivalent,
    &rich_to_error,
};

const skl::epcd::ErasedDomain rich_erased_domain{&rich_vtable, nullptr};

}   // namespace

using namespace skl::epcd;

TEST_CASE("erased errors carry process-local payload and map to stable identity", "[erased]") {
    RichPayload payload{42, "rich failure"};
    ErasedError error{rich_erased_domain, reinterpret_cast<ErasedPayload>(&payload)};

    REQUIRE(error.valid());
    REQUIRE(error.domain_id() == rich_domain);
    REQUIRE(error.payload() == reinterpret_cast<ErasedPayload>(&payload));

    char name[16] = {};
    REQUIRE(error.name(name, sizeof(name)) == std::strlen("RICH"));
    REQUIRE(std::string(name) == "RICH");

    char message[64] = {};
    REQUIRE(error.message(message, sizeof(message)) == std::strlen("rich failure"));
    REQUIRE(std::string(message) == "rich failure");

    REQUIRE(error.condition() == make_condition(GenericCondition::timed_out));
    REQUIRE(error == make_condition(GenericCondition::timed_out));
    REQUIRE_FALSE(error == make_condition(GenericCondition::permission_denied));

    REQUIRE(error.to_error() == make_error(rich_domain, 42));
    // The persistent identity never stores the domain pointer or payload pointer.
    STATIC_REQUIRE(sizeof(Error) == 16);
}

TEST_CASE("erased errors keep the two-word value layout", "[erased]") {
    STATIC_REQUIRE(std::is_standard_layout_v<ErasedError>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<ErasedError>);
    STATIC_REQUIRE(sizeof(ErasedError) == 2 * sizeof(void *));
}

TEST_CASE("a malformed erased domain fails closed", "[erased]") {
    const ErasedDomainVTable bad_vtable{
        sizeof(ErasedDomainVTable),
        999,
        &rich_domain_id,
        &rich_name,
        &rich_message,
        &rich_condition,
        &rich_equivalent,
        &rich_to_error,
    };
    const ErasedDomain bad_domain{&bad_vtable, nullptr};
    ErasedError error{bad_domain, 0};

    REQUIRE_FALSE(error.valid());
    REQUIRE(error.domain_id() == invalid_domain);
    REQUIRE(error.to_error() == uninitialized_error);
    REQUIRE_FALSE(error == make_condition(GenericCondition::unknown));
}
