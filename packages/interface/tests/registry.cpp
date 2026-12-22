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

#include <SKL/EPCD/Macros.h>

import std.compat;
import skl.epcd;
import skl.abix.interface;
import skl.epcd.interface;
import mcpplibs.mtest;

using mcpplibs::mtest::expect;
using mcpplibs::mtest::fatal;
using mcpplibs::mtest::tag;
using mcpplibs::mtest::UTest;

namespace {

#define TEST_ERROR_LIST(X)                                                         \
    X(timeout, 1, "Operation timed out", ::skl::epcd::GenericCondition::timed_out) \
    X(denied, 2, "Permission denied", ::skl::epcd::GenericCondition::permission_denied)

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::make_user_domain(2, 0, 0), "TEST", TEST_ERROR_LIST);

#define TEST_ERROR2_LIST(X) X(other, 1, "Other error", ::skl::epcd::GenericCondition::io_error)

EPCD_DEFINE_STATIC_DOMAIN(TestError2, ::skl::epcd::make_user_domain(2, 0, 0) + 1, "TEST2", TEST_ERROR2_LIST);

EPCD_DEFINE_STATIC_DOMAIN(UserOwnerError, ::skl::epcd::make_user_domain(3, 0, 0), "USER3", TEST_ERROR2_LIST);

EPCD_DEFINE_STATIC_DOMAIN(Owner15Error, ::skl::epcd::make_user_domain(15, 0, 0), "USER15", TEST_ERROR2_LIST);

constexpr skl::epcd::DomainId blocking_domain = ::skl::epcd::make_user_domain(2, 0, 0) + 2;

struct BlockingState final {
    std::atomic<bool> entered{false};
    std::atomic<bool> release{false};
};

void blocking_descriptor(const void *, skl::epcd::DomainDescriptor *out) noexcept {
    *out = skl::epcd::DomainDescriptor{blocking_domain, 0, skl::epcd::domain_descriptor_version, 0};
}

uint32_t blocking_name(const void *, char *buffer, uint32_t capacity) noexcept {
    return skl::epcd::write_text("BLOCKING", buffer, capacity);
}

uint32_t blocking_message(const void *self, skl::epcd::ErrorValue, char *buffer, uint32_t capacity) noexcept {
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
    expect(fatal(skl::abix::poly::activate_module(control)));
}

}   // namespace

using namespace skl::epcd;
using namespace skl::epcd::iface;
using skl::abix::poly::begin_unload;
using skl::abix::poly::ModuleState;
using skl::abix::poly::wait_for_idle;

UTest static_registration{
    "a static category is registered without a lease", tag{"[registry][static]"}, [] {
        CategoryRegistry<8> registry;

        expect(fatal(registry.add_static(TestError_domain) == CategoryStatus::ok));
        expect(fatal(registry.size() == 1));
        expect(fatal(registry.contains(make_user_domain(2, 0, 0))));

        CategoryHandle handle;
        expect(fatal(registry.acquire(make_user_domain(2, 0, 0), handle) == CategoryStatus::ok));
        expect(fatal(handle.valid()));
        expect(fatal(handle.module_instance_id() == skl::abix::poly::INVALID_MODULE_INSTANCE));
        expect(fatal(handle.domain_id() == make_user_domain(2, 0, 0)));

        char message[64] = {};
        expect(fatal(handle.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
                     == std::strlen("Operation timed out")));
        expect(fatal(std::string(message) == "Operation timed out"));
        expect(fatal(handle.default_condition(static_cast<ErrorValue>(TestError::timeout))
                     == make_condition(GenericCondition::timed_out)));
        expect(fatal(handle.equivalent(
            static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::timed_out))));
    }};

UTest duplicate{"duplicate domains are rejected; replacement is a DLL operation", tag{"[registry]"}, [] {
                    CategoryRegistry<8> registry;

                    expect(fatal(registry.add_static(TestError_domain) == CategoryStatus::ok));
                    expect(fatal(registry.add_static(TestError_domain) == CategoryStatus::duplicate_domain));
                    expect(fatal(registry.size() == 1));
                }};

UTest remove_registration{
    "remove stops new lookups while existing handles remain safe", tag{"[registry]"}, [] {
        CategoryRegistry<8> registry;
        skl::abix::poly::ModuleControl control;
        activate(control);

        const StaticCategory category{TestError_domain};
        const CategoryRegistration registration{category.provider(), &control};
        expect(fatal(registry.add(registration) == CategoryStatus::ok));

        CategoryHandle first;
        expect(fatal(registry.acquire(make_user_domain(2, 0, 0), first) == CategoryStatus::ok));
        expect(fatal(first.valid()));
        expect(fatal(skl::abix::poly::module_lease_count(control) == 1));
        expect(fatal(first.module_instance_id() == control.id));
        expect(fatal(first.instance_id() != 0));

        expect(fatal(registry.remove(make_user_domain(2, 0, 0), first.instance_id() + 1) == CategoryStatus::not_found));
        expect(fatal(registry.remove(make_user_domain(2, 0, 0), first.instance_id()) == CategoryStatus::ok));
        expect(fatal(!registry.contains(make_user_domain(2, 0, 0))));

        CategoryHandle denied;
        expect(fatal(registry.acquire(make_user_domain(2, 0, 0), denied) == CategoryStatus::not_found));
        expect(fatal(!denied.valid()));

        char message[64] = {};
        expect(fatal(first.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
                     == std::strlen("Operation timed out")));
        expect(fatal(std::string(message) == "Operation timed out"));

        first = CategoryHandle{};
        expect(fatal(skl::abix::poly::module_lease_count(control) == 0));
    }};

UTest remove_module{"remove_module removes all domains owned by one module instance", tag{"[registry]"}, [] {
                        CategoryRegistry<8> registry;
                        skl::abix::poly::ModuleControl control;
                        activate(control);

                        const StaticCategory first_category{TestError_domain};
                        const StaticCategory second_category{TestError2_domain};
                        expect(fatal(registry.add({first_category.provider(), &control}) == CategoryStatus::ok));
                        expect(fatal(registry.add({second_category.provider(), &control}) == CategoryStatus::ok));
                        expect(fatal(registry.size() == 2));

                        expect(fatal(registry.remove_module(control.id) == 2));
                        expect(fatal(registry.size() == 0));
                        expect(fatal(!registry.contains(make_user_domain(2, 0, 0))));
                        expect(fatal(!registry.contains(make_user_domain(2, 0, 0) + 1)));
                        expect(fatal(registry.remove_module(control.id) == 0));
                    }};

UTest draining{"a draining module refuses new acquisitions", tag{"[registry][unload]"}, [] {
                   CategoryRegistry<8> registry;
                   skl::abix::poly::ModuleControl control;
                   activate(control);

                   const StaticCategory category{TestError_domain};
                   expect(fatal(registry.add({category.provider(), &control}) == CategoryStatus::ok));

                   CategoryHandle handle;
                   expect(fatal(registry.acquire(make_user_domain(2, 0, 0), handle) == CategoryStatus::ok));
                   expect(fatal(skl::abix::poly::module_lease_count(control) == 1));

                   expect(fatal(begin_unload(control)));
                   expect(fatal(!wait_for_idle(control)));

                   CategoryHandle denied;
                   expect(fatal(registry.acquire(make_user_domain(2, 0, 0), denied) == CategoryStatus::unavailable));
                   expect(fatal(!denied.valid()));

                   handle = CategoryHandle{};
                   expect(fatal(wait_for_idle(control)));
                   skl::abix::poly::mark_unloaded(control);
                   expect(fatal(skl::abix::poly::module_state(control) == ModuleState::UNLOADED));
               }};

UTest in_flight{"a lease protects a provider call that is still in flight", tag{"[registry][unload][thread]"}, [] {
                    CategoryRegistry<8> registry;
                    skl::abix::poly::ModuleControl control;
                    activate(control);
                    BlockingState state;

                    const skl::epcd::ErrorCategoryProvider provider{&blocking_vtable, &state};
                    expect(fatal(registry.add({provider, &control}) == CategoryStatus::ok));

                    CategoryHandle handle;
                    expect(fatal(registry.acquire(blocking_domain, handle) == CategoryStatus::ok));
                    expect(fatal(skl::abix::poly::module_lease_count(control) == 1));

                    char message[32] = {};
                    std::atomic<uint32_t> written{0};
                    std::thread worker([&handle, &message, &written] {
                        written.store(handle.message(1, message, sizeof(message)), std::memory_order_release);
                    });

                    while (!state.entered.load(std::memory_order_acquire))
                        std::this_thread::yield();

                    expect(fatal(begin_unload(control)));
                    expect(fatal(!wait_for_idle(control)));

                    CategoryHandle denied;
                    expect(fatal(registry.acquire(blocking_domain, denied) == CategoryStatus::unavailable));

                    state.release.store(true, std::memory_order_release);
                    worker.join();
                    expect(fatal(written.load(std::memory_order_acquire) == 7));
                    expect(fatal(std::string(message) == "blocked"));

                    handle = CategoryHandle{};
                    expect(fatal(wait_for_idle(control)));
                    skl::abix::poly::mark_unloaded(control);
                    expect(fatal(skl::abix::poly::module_state(control) == ModuleState::UNLOADED));
                }};

UTest invalid{
    "invalid registrations fail closed", tag{"[registry][validation]"}, [] {
        CategoryRegistry<8> registry;
        skl::abix::poly::ModuleControl control;
        activate(control);
        const StaticCategory category{TestError_domain};

        expect(fatal(registry.add({}) == CategoryStatus::invalid_registration));

        CategoryRegistration mismatch{category.provider(), &control};
        mismatch.interface_version = 999;
        expect(fatal(registry.add(mismatch) == CategoryStatus::interface_mismatch));

        skl::abix::poly::ModuleControl inactive;
        inactive.id = skl::abix::poly::next_module_instance_id();
        expect(fatal(registry.add({category.provider(), &inactive}) == CategoryStatus::unavailable));

        const StaticCategory core_category{CoreError_domain};
        expect(fatal(registry.add({core_category.provider(), &control}) == CategoryStatus::invalid_registration));

        expect(fatal(registry.add_static(CoreError_domain) == CategoryStatus::invalid_registration));
    }};

UTest user_owner_domains{"static providers may use any user owner namespace", tag{"[registry][user_owner]"}, [] {
                             CategoryRegistry<8> registry;
                             expect(fatal(registry.add_static(UserOwnerError_domain) == CategoryStatus::ok));
                             expect(fatal(registry.add_static(Owner15Error_domain) == CategoryStatus::ok));
                             expect(fatal(registry.contains(::skl::epcd::make_user_domain(3, 0, 0))));
                             expect(fatal(registry.contains(::skl::epcd::make_user_domain(15, 0, 0))));

                             // Numeric identity is intentional: two owners are distinct namespaces, not
                             // provenance claims checked by EPCD.
                             expect(fatal(!registry.contains(::skl::epcd::make_user_domain(4, 0, 0))));
                         }};

UTest describe{
    "describe uses a live provider and falls back to numeric format", tag{"[registry][describe]"}, [] {
        CategoryRegistry<8> registry;
        char buffer[64] = {};
        const Error code = make_error(TestError::timeout);

        expect(
            fatal(registry.describe(code, buffer, sizeof(buffer)) == std::strlen("domain 0x2000000000000000 code 1")));
        expect(fatal(std::string(buffer) == "domain 0x2000000000000000 code 1"));

        expect(fatal(registry.add_static(TestError_domain) == CategoryStatus::ok));
        expect(fatal(registry.describe(code, buffer, sizeof(buffer)) == std::strlen("Operation timed out")));
        expect(fatal(std::string(buffer) == "Operation timed out"));

        const Error unknown = make_error(make_user_domain(2, 0, 0), 99);
        expect(fatal(
            registry.describe(unknown, buffer, sizeof(buffer)) == std::strlen("domain 0x2000000000000000 code 99")));
        expect(fatal(std::string(buffer) == "domain 0x2000000000000000 code 99"));

        expect(fatal(registry.remove(make_user_domain(2, 0, 0)) == CategoryStatus::ok));
        expect(
            fatal(registry.describe(code, buffer, sizeof(buffer)) == std::strlen("domain 0x2000000000000000 code 1")));
        expect(fatal(std::string(buffer) == "domain 0x2000000000000000 code 1"));

        expect(fatal(registry.describe(Error{}, buffer, sizeof(buffer)) == 0));
        expect(fatal(std::string(buffer).empty()));
    }};

UTest capacity{"capacity is enforced without overwriting a live entry", tag{"[registry][capacity]"}, [] {
                   CategoryRegistry<1> registry;

                   expect(fatal(registry.add_static(TestError_domain) == CategoryStatus::ok));
                   expect(fatal(registry.add_static(TestError2_domain) == CategoryStatus::capacity_exceeded));
                   expect(fatal(registry.size() == 1));
                   expect(fatal(registry.contains(make_user_domain(2, 0, 0))));
               }};

UTest format{"format_error_code follows the text-buffer contract", tag{"[registry][format]"}, [] {
                 const Error code = make_error(make_user_domain(2, 0, 0), -7);
                 char exact[64] = {};
                 const auto required = format_error_code(code, exact, sizeof(exact));
                 expect(fatal(required == std::strlen("domain 0x2000000000000000 code -7")));
                 expect(fatal(std::string(exact) == "domain 0x2000000000000000 code -7"));

                 char small[8] = {};
                 expect(fatal(format_error_code(code, small, sizeof(small)) == required));
                 expect(fatal(std::string(small) == "domain "));
                 expect(fatal(format_error_code(code, nullptr, 0) == required));
             }};
