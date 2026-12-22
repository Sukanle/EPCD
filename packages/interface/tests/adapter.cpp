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
import skl.abix.error;
import skl.abix.interface;
import skl.abix.model;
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

}   // namespace

using namespace skl::epcd;
using namespace skl::abix::poly;

UTest identity{"the ABIX interface identity and slot layout are frozen", tag{"[abix][contract]"}, [] {
                   static_assert(iface::ErrorCategoryTraits::version == 1);
                   static_assert(iface::ErrorCategoryTraits::signatures.size() == 5);
                   static_assert(iface::ErrorCategoryTraits::slots.descriptor == 0);
                   static_assert(iface::ErrorCategoryTraits::slots.name == 1);
                   static_assert(iface::ErrorCategoryTraits::slots.message == 2);
                   static_assert(iface::ErrorCategoryTraits::slots.default_condition == 3);
                   static_assert(iface::ErrorCategoryTraits::slots.equivalent == 4);

                   // A change here changes the cross-module contract identity.
                   static_assert(iface::ErrorCategoryTraits::id.lo == 0X604479A2F255FE80ULL);
                   static_assert(iface::ErrorCategoryTraits::id.hi == 0XCF8E85BDBEEC2AFDULL);
               }};

UTest binds{"ABIX proxy binds the provider ABI and dispatches every method", tag{"[abix][provider]"}, [] {
                const StaticCategory category{TestError_domain};
                const ErrorCategoryProvider provider = category.provider();

                iface::ErrorCategoryProxy proxy;
                expect(fatal(proxy.bind_provider(provider) == InterfaceStatus::OK));
                expect(fatal(proxy.valid()));

                const DomainDescriptor descriptor = proxy.descriptor();
                expect(fatal(descriptor.domain == make_user_domain(2, 0, 0)));
                expect(fatal(descriptor.version == domain_descriptor_version));

                char name[32] = {};
                expect(fatal(proxy.name(name, sizeof(name)) == 4));
                expect(fatal(std::string(name) == "TEST"));

                char message[64] = {};
                expect(fatal(proxy.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
                             == std::strlen("Operation timed out")));
                expect(fatal(std::string(message) == "Operation timed out"));

                expect(fatal(proxy.domain_id() == make_user_domain(2, 0, 0)));
                char described[64] = {};
                expect(fatal(proxy.describe(make_error(TestError::denied), described, sizeof(described))
                             == std::strlen("Permission denied")));
                expect(fatal(std::string(described) == "Permission denied"));
                expect(fatal(proxy.default_condition(static_cast<ErrorValue>(TestError::timeout))
                             == make_condition(GenericCondition::timed_out)));

                DomainId condition_domain = invalid_domain;
                ErrorValue condition_value = 0;
                expect(fatal(proxy.default_condition(
                    static_cast<ErrorValue>(TestError::timeout), condition_domain, condition_value)));
                expect(fatal(condition_domain == domain::condition));
                expect(fatal(condition_value == static_cast<ErrorValue>(GenericCondition::timed_out)));

                expect(fatal(proxy.equivalent(
                    static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::timed_out))));
                expect(fatal(!proxy.equivalent(
                    static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::permission_denied))));
            }};

UTest resolution{
    "ABIX registry resolution produces the same category behavior", tag{"[abix][provider]"}, [] {
        constexpr auto concrete_type = skl::abix::model::canonical_type_id("EPCD.TestCategory");

        const StaticCategory category{TestError_domain};
        const ErrorCategoryProvider provider = category.provider();

        InterfaceCatalog<4> registry;
        expect(fatal(registry.add(iface::make_error_category_implementation(concrete_type)) == InterfaceStatus::OK));
        expect(fatal(registry.add(iface::make_error_category_implementation(concrete_type))
                     == InterfaceStatus::DUPLICATE_IMPLEMENTATION));

        iface::ErrorCategoryProxy proxy;
        expect(fatal(proxy.bind(registry, const_cast<ErrorCategoryProvider *>(&provider), concrete_type)
                     == InterfaceStatus::OK));
        expect(fatal(proxy.valid()));
        expect(fatal(proxy.status() == InterfaceStatus::OK));

        char message[32] = {};
        expect(fatal(proxy.message(static_cast<ErrorValue>(TestError::denied), message, sizeof(message))
                     == std::strlen("Permission denied")));
        expect(fatal(std::string(message) == "Permission denied"));
    }};

UTest unbound{"an unbound ABIX proxy fails closed", tag{"[abix][provider]"}, [] {
                  iface::ErrorCategoryProxy proxy;
                  expect(fatal(!proxy.valid()));

                  const ErrorCategoryProvider invalid_provider{};
                  expect(fatal(proxy.bind_provider(invalid_provider) == InterfaceStatus::INVALID_TABLE));

                  expect(fatal(proxy.descriptor().domain == invalid_domain));
                  expect(fatal(proxy.name(nullptr, 0) == 0));
                  expect(fatal(proxy.message(1, nullptr, 0) == 0));

                  DomainId condition_domain = 123;
                  ErrorValue condition_value = 456;
                  expect(fatal(!proxy.default_condition(1, condition_domain, condition_value)));
                  expect(fatal(condition_domain == invalid_domain));
                  expect(fatal(condition_value == 0));
                  expect(fatal(!proxy.equivalent(1, make_condition(GenericCondition::unknown))));
              }};
