#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstring>
#include <string>
#include <thread>

#include "SKL/EPCD/Interface/Interface.h"

namespace {

#define TEST_ERROR_LIST(X)                                                         \
    X(ok, 0, "Success", ::skl::epcd::GenericCondition::none)                       \
    X(timeout, 1, "Operation timed out", ::skl::epcd::GenericCondition::timed_out) \
    X(denied, 2, "Permission denied", ::skl::epcd::GenericCondition::permission_denied)

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::domain::usr_party_begin, "TEST", TEST_ERROR_LIST);

#define TEST_ERROR2_LIST(X) X(other, 1, "Other error", ::skl::epcd::GenericCondition::io_error)

EPCD_DEFINE_STATIC_DOMAIN(TestError2, ::skl::epcd::domain::usr_party_begin + 1, "TEST2", TEST_ERROR2_LIST);

EPCD_DEFINE_STATIC_DOMAIN(ReservedError, ::skl::epcd::domain::reserved_begin, "RESERVED", TEST_ERROR2_LIST);

constexpr skl::epcd::DomainId blocking_domain = ::skl::epcd::domain::usr_party_begin + 2;

struct BlockingState final {
    std::atomic<bool> entered{false};
    std::atomic<bool> release{false};
};

void blocking_descriptor(const void *, skl::epcd::DomainDescriptor *out) noexcept {
    *out = skl::epcd::DomainDescriptor{blocking_domain, 0, skl::epcd::domain_descriptor_version, 0};
}

std::uint32_t blocking_name(const void *, char *buffer, std::uint32_t capacity) noexcept {
    return skl::epcd::write_text("BLOCKING", buffer, capacity);
}

std::uint32_t blocking_message(const void *self, skl::epcd::ErrorValue, char *buffer, std::uint32_t capacity) noexcept {
    auto *state = static_cast<BlockingState *>(const_cast<void *>(self));
    state->entered.store(true, std::memory_order_release);
    while (!state->release.load(std::memory_order_acquire))
        std::this_thread::yield();
    return skl::epcd::write_text("blocked", buffer, capacity);
}

bool blocking_default_condition(const void *, skl::epcd::ErrorValue, skl::epcd::DomainId *condition_domain,
    skl::epcd::ErrorValue *condition_value) noexcept {
    const auto condition = skl::epcd::make_condition(skl::epcd::GenericCondition::io_error);
    *condition_domain = condition.domain;
    *condition_value = condition.value;
    return true;
}

bool blocking_equivalent(const void *, skl::epcd::ErrorValue, skl::epcd::DomainId condition_domain,
    skl::epcd::ErrorValue condition_value) noexcept {
    return skl::epcd::make_condition(skl::epcd::GenericCondition::io_error)
        == skl::epcd::ErrorCondition{condition_domain, condition_value};
}

inline const skl::epcd::ErrorCategoryVTable blocking_vtable{
    sizeof(skl::epcd::ErrorCategoryVTable),
    skl::epcd::error_category_provider_version,
    &blocking_descriptor,
    &blocking_name,
    &blocking_message,
    &blocking_default_condition,
    &blocking_equivalent,
};

void activate(skl::abix::poly::ModuleControl &control) {
    control.id = skl::abix::poly::next_module_instance_id();
    control.state.store(static_cast<std::uint32_t>(skl::abix::poly::ModuleState::active));
}

}   // namespace

using namespace skl::epcd;
using namespace skl::epcd::iface;
using skl::abix::poly::begin_unload;
using skl::abix::poly::ModuleState;
using skl::abix::poly::wait_for_idle;

TEST_CASE("a static category is registered without a lease", "[registry][static]") {
    CategoryRegistry<8> registry;

    REQUIRE(registry.add_static(TestError_domain) == CategoryStatus::ok);
    REQUIRE(registry.size() == 1);
    REQUIRE(registry.contains(domain::usr_party_begin));

    CategoryHandle handle;
    REQUIRE(registry.acquire(domain::usr_party_begin, handle) == CategoryStatus::ok);
    REQUIRE(handle.valid());
    REQUIRE(handle.module_instance_id() == skl::abix::poly::invalid_module_instance);
    REQUIRE(handle.domain_id() == domain::usr_party_begin);

    char message[64] = {};
    REQUIRE(handle.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
            == std::strlen("Operation timed out"));
    REQUIRE(std::string(message) == "Operation timed out");
    REQUIRE(handle.default_condition(static_cast<ErrorValue>(TestError::timeout))
            == make_condition(GenericCondition::timed_out));
    REQUIRE(
        handle.equivalent(static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::timed_out)));
}

TEST_CASE("duplicate domains are rejected; replacement is a DLL operation", "[registry]") {
    CategoryRegistry<8> registry;

    REQUIRE(registry.add_static(TestError_domain) == CategoryStatus::ok);
    REQUIRE(registry.add_static(TestError_domain) == CategoryStatus::duplicate_domain);
    REQUIRE(registry.size() == 1);
}

TEST_CASE("remove stops new lookups while existing handles remain safe", "[registry]") {
    CategoryRegistry<8> registry;
    skl::abix::poly::ModuleControl control;
    activate(control);

    const StaticCategory category{TestError_domain};
    const CategoryRegistration registration{category.provider(), &control};
    REQUIRE(registry.add(registration) == CategoryStatus::ok);

    CategoryHandle first;
    REQUIRE(registry.acquire(domain::usr_party_begin, first) == CategoryStatus::ok);
    REQUIRE(first.valid());
    REQUIRE(control.leases.load(std::memory_order_acquire) == 1);
    REQUIRE(first.module_instance_id() == control.id);
    REQUIRE(first.instance_id() != 0);

    REQUIRE(registry.remove(domain::usr_party_begin, first.instance_id() + 1) == CategoryStatus::not_found);
    REQUIRE(registry.remove(domain::usr_party_begin, first.instance_id()) == CategoryStatus::ok);
    REQUIRE_FALSE(registry.contains(domain::usr_party_begin));

    CategoryHandle denied;
    REQUIRE(registry.acquire(domain::usr_party_begin, denied) == CategoryStatus::not_found);
    REQUIRE_FALSE(denied.valid());

    char message[64] = {};
    REQUIRE(first.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
            == std::strlen("Operation timed out"));
    REQUIRE(std::string(message) == "Operation timed out");

    first = CategoryHandle{};
    REQUIRE(control.leases.load(std::memory_order_acquire) == 0);
}

TEST_CASE("remove_module removes all domains owned by one module instance", "[registry]") {
    CategoryRegistry<8> registry;
    skl::abix::poly::ModuleControl control;
    activate(control);

    const StaticCategory first_category{TestError_domain};
    const StaticCategory second_category{TestError2_domain};
    REQUIRE(registry.add({first_category.provider(), &control}) == CategoryStatus::ok);
    REQUIRE(registry.add({second_category.provider(), &control}) == CategoryStatus::ok);
    REQUIRE(registry.size() == 2);

    REQUIRE(registry.remove_module(control.id) == 2);
    REQUIRE(registry.size() == 0);
    REQUIRE_FALSE(registry.contains(domain::usr_party_begin));
    REQUIRE_FALSE(registry.contains(domain::usr_party_begin + 1));
    REQUIRE(registry.remove_module(control.id) == 0);
}

TEST_CASE("a draining module refuses new acquisitions", "[registry][unload]") {
    CategoryRegistry<8> registry;
    skl::abix::poly::ModuleControl control;
    activate(control);

    const StaticCategory category{TestError_domain};
    REQUIRE(registry.add({category.provider(), &control}) == CategoryStatus::ok);

    CategoryHandle handle;
    REQUIRE(registry.acquire(domain::usr_party_begin, handle) == CategoryStatus::ok);
    REQUIRE(control.leases.load(std::memory_order_acquire) == 1);

    REQUIRE(begin_unload(control));
    REQUIRE_FALSE(wait_for_idle(control));

    CategoryHandle denied;
    REQUIRE(registry.acquire(domain::usr_party_begin, denied) == CategoryStatus::unavailable);
    REQUIRE_FALSE(denied.valid());

    handle = CategoryHandle{};
    REQUIRE(wait_for_idle(control));
    skl::abix::poly::mark_unloaded(control);
    REQUIRE(skl::abix::poly::module_state(control) == ModuleState::unloaded);
}

TEST_CASE("a lease protects a provider call that is still in flight", "[registry][unload][thread]") {
    CategoryRegistry<8> registry;
    skl::abix::poly::ModuleControl control;
    activate(control);
    BlockingState state;

    const skl::epcd::ErrorCategoryProvider provider{&blocking_vtable, &state};
    REQUIRE(registry.add({provider, &control}) == CategoryStatus::ok);

    CategoryHandle handle;
    REQUIRE(registry.acquire(blocking_domain, handle) == CategoryStatus::ok);
    REQUIRE(control.leases.load(std::memory_order_acquire) == 1);

    char message[32] = {};
    std::atomic<std::uint32_t> written{0};
    std::thread worker([&handle, &message, &written] {
        written.store(handle.message(1, message, sizeof(message)), std::memory_order_release);
    });

    while (!state.entered.load(std::memory_order_acquire))
        std::this_thread::yield();

    REQUIRE(begin_unload(control));
    REQUIRE_FALSE(wait_for_idle(control));

    CategoryHandle denied;
    REQUIRE(registry.acquire(blocking_domain, denied) == CategoryStatus::unavailable);

    state.release.store(true, std::memory_order_release);
    worker.join();
    REQUIRE(written.load(std::memory_order_acquire) == 7);
    REQUIRE(std::string(message) == "blocked");

    handle = CategoryHandle{};
    REQUIRE(wait_for_idle(control));
    skl::abix::poly::mark_unloaded(control);
    REQUIRE(skl::abix::poly::module_state(control) == ModuleState::unloaded);
}

TEST_CASE("invalid registrations fail closed", "[registry][validation]") {
    CategoryRegistry<8> registry;
    skl::abix::poly::ModuleControl control;
    activate(control);
    const StaticCategory category{TestError_domain};

    REQUIRE(registry.add({}) == CategoryStatus::invalid_registration);

    CategoryRegistration mismatch{category.provider(), &control};
    mismatch.interface_version = 999;
    REQUIRE(registry.add(mismatch) == CategoryStatus::interface_mismatch);

    skl::abix::poly::ModuleControl inactive;
    activate(inactive);
    inactive.state.store(static_cast<std::uint32_t>(ModuleState::loading));
    REQUIRE(registry.add({category.provider(), &inactive}) == CategoryStatus::unavailable);

    const StaticCategory core_category{CoreError_domain};
    REQUIRE(registry.add({core_category.provider(), &control}) == CategoryStatus::invalid_registration);

    REQUIRE(registry.add_static(ReservedError_domain) == CategoryStatus::invalid_registration);
}

TEST_CASE("describe uses a live provider and falls back to numeric format", "[registry][describe]") {
    CategoryRegistry<8> registry;
    char buffer[64] = {};
    const ErrorCode code = make_error_code(TestError::timeout);

    REQUIRE(registry.describe(code, buffer, sizeof(buffer)) == std::strlen("domain 0x2000000000000000 code 1"));
    REQUIRE(std::string(buffer) == "domain 0x2000000000000000 code 1");

    REQUIRE(registry.add_static(TestError_domain) == CategoryStatus::ok);
    REQUIRE(registry.describe(code, buffer, sizeof(buffer)) == std::strlen("Operation timed out"));
    REQUIRE(std::string(buffer) == "Operation timed out");

    const ErrorCode unknown = make_error_code(domain::usr_party_begin, 99);
    REQUIRE(registry.describe(unknown, buffer, sizeof(buffer)) == std::strlen("domain 0x2000000000000000 code 99"));
    REQUIRE(std::string(buffer) == "domain 0x2000000000000000 code 99");

    REQUIRE(registry.remove(domain::usr_party_begin) == CategoryStatus::ok);
    REQUIRE(registry.describe(code, buffer, sizeof(buffer)) == std::strlen("domain 0x2000000000000000 code 1"));
    REQUIRE(std::string(buffer) == "domain 0x2000000000000000 code 1");

    REQUIRE(registry.describe(success, buffer, sizeof(buffer)) == 0);
    REQUIRE(std::string(buffer).empty());
}

TEST_CASE("capacity is enforced without overwriting a live entry", "[registry][capacity]") {
    CategoryRegistry<1> registry;

    REQUIRE(registry.add_static(TestError_domain) == CategoryStatus::ok);
    REQUIRE(registry.add_static(TestError2_domain) == CategoryStatus::capacity_exceeded);
    REQUIRE(registry.size() == 1);
    REQUIRE(registry.contains(domain::usr_party_begin));
}

TEST_CASE("format_error_code follows the text-buffer contract", "[registry][format]") {
    const ErrorCode code = make_error_code(domain::usr_party_begin, -7);
    char exact[64] = {};
    const auto required = format_error_code(code, exact, sizeof(exact));
    REQUIRE(required == std::strlen("domain 0x2000000000000000 code -7"));
    REQUIRE(std::string(exact) == "domain 0x2000000000000000 code -7");

    char small[8] = {};
    REQUIRE(format_error_code(code, small, sizeof(small)) == required);
    REQUIRE(std::string(small) == "domain ");
    REQUIRE(format_error_code(code, nullptr, 0) == required);
}
