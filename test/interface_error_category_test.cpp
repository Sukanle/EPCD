#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

#include "SKL/EPCD/Interface/Interface.h"

namespace {

#define TEST_ERROR_LIST(X)                                                         \
    X(ok, 0, "Success", ::skl::epcd::GenericCondition::none)                       \
    X(timeout, 1, "Operation timed out", ::skl::epcd::GenericCondition::timed_out) \
    X(denied, 2, "Permission denied", ::skl::epcd::GenericCondition::permission_denied)

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::domain::usr_party_begin, "TEST", TEST_ERROR_LIST);

}   // namespace

using namespace skl::epcd;
using namespace skl::abix::poly;

TEST_CASE("the ABIX interface identity and slot layout are frozen", "[abix][contract]") {
    STATIC_REQUIRE(iface::ErrorCategoryTraits::version == 1);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::signatures.size() == 5);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::slots.descriptor == 0);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::slots.name == 1);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::slots.message == 2);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::slots.default_condition == 3);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::slots.equivalent == 4);

    // A change here changes the cross-module contract identity.
    STATIC_REQUIRE(iface::ErrorCategoryTraits::id.lo == 0x11CBE37CD6E70C33ULL);
    STATIC_REQUIRE(iface::ErrorCategoryTraits::id.hi == 0xD70E2858711EF901ULL);
}

TEST_CASE("ABIX proxy binds the provider ABI and dispatches every method", "[abix][provider]") {
    const StaticCategory category{TestError_domain};
    const ErrorCategoryProvider provider = category.provider();

    iface::ErrorCategoryProxy proxy;
    REQUIRE(proxy.bind_provider(provider) == InterfaceStatus::ok);
    REQUIRE(proxy.valid());

    const DomainDescriptor descriptor = proxy.descriptor();
    REQUIRE(descriptor.domain == domain::usr_party_begin);
    REQUIRE(descriptor.version == domain_descriptor_version);

    char name[32] = {};
    REQUIRE(proxy.name(name, sizeof(name)) == 4);
    REQUIRE(std::string(name) == "TEST");

    char message[64] = {};
    REQUIRE(proxy.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
            == std::strlen("Operation timed out"));
    REQUIRE(std::string(message) == "Operation timed out");

    REQUIRE(proxy.domain_id() == domain::usr_party_begin);
    char described[64] = {};
    REQUIRE(proxy.describe(make_error_code(TestError::denied), described, sizeof(described))
            == std::strlen("Permission denied"));
    REQUIRE(std::string(described) == "Permission denied");
    REQUIRE(proxy.default_condition(static_cast<ErrorValue>(TestError::timeout))
            == make_condition(GenericCondition::timed_out));

    DomainId condition_domain = invalid_domain;
    ErrorValue condition_value = 0;
    REQUIRE(proxy.default_condition(static_cast<ErrorValue>(TestError::timeout), condition_domain, condition_value));
    REQUIRE(condition_domain == domain::condition);
    REQUIRE(condition_value == static_cast<ErrorValue>(GenericCondition::timed_out));

    REQUIRE(proxy.equivalent(static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::timed_out)));
    REQUIRE_FALSE(proxy.equivalent(
        static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::permission_denied)));
}

TEST_CASE("ABIX registry resolution produces the same category behavior", "[abix][provider]") {
    constexpr auto concrete_type = skl::abix::model::canonical_type_id("EPCD.TestCategory");

    const StaticCategory category{TestError_domain};
    const ErrorCategoryProvider provider = category.provider();

    InterfaceRegistry<4> registry;
    REQUIRE(registry.add(iface::make_error_category_implementation(concrete_type)) == InterfaceStatus::ok);
    REQUIRE(registry.add(iface::make_error_category_implementation(concrete_type))
            == InterfaceStatus::duplicate_implementation);

    iface::ErrorCategoryProxy proxy;
    REQUIRE(proxy.bind(registry, const_cast<ErrorCategoryProvider *>(&provider), concrete_type) == InterfaceStatus::ok);
    REQUIRE(proxy.valid());
    REQUIRE(proxy.status() == InterfaceStatus::ok);

    char message[32] = {};
    REQUIRE(proxy.message(static_cast<ErrorValue>(TestError::denied), message, sizeof(message))
            == std::strlen("Permission denied"));
    REQUIRE(std::string(message) == "Permission denied");
}

TEST_CASE("an unbound ABIX proxy fails closed", "[abix][provider]") {
    iface::ErrorCategoryProxy proxy;
    REQUIRE_FALSE(proxy.valid());

    const ErrorCategoryProvider invalid_provider{};
    REQUIRE(proxy.bind_provider(invalid_provider) == InterfaceStatus::invalid_table);

    REQUIRE(proxy.descriptor().domain == invalid_domain);
    REQUIRE(proxy.name(nullptr, 0) == 0);
    REQUIRE(proxy.message(1, nullptr, 0) == 0);

    DomainId condition_domain = 123;
    ErrorValue condition_value = 456;
    REQUIRE_FALSE(proxy.default_condition(1, condition_domain, condition_value));
    REQUIRE(condition_domain == invalid_domain);
    REQUIRE(condition_value == 0);
    REQUIRE_FALSE(proxy.equivalent(1, make_condition(GenericCondition::unknown)));
}
