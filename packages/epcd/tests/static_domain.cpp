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

UTest tables{"static domain tables expose identity, names and messages", tag{"[static_domain]"}, [] {
                 static_assert(TestError_domain.descriptor.domain == make_user_domain(2, 0, 0));
                 static_assert(TestError_domain.descriptor.interface_hash == 0);
                 static_assert(TestError_domain.descriptor.version == domain_descriptor_version);
                 static_assert(TestError_domain.error_count == 2);
                 expect(fatal(std::string(TestError_domain.name) == "TEST"));

                 static_assert(static_cast<ErrorValue>(TestError::timeout) == 1);
                 static_assert(static_cast<ErrorValue>(TestError::denied) == 2);

                 expect(fatal(std::string(to_string(TestError::timeout)) == "timeout"));
                 expect(fatal(std::string(message(TestError::timeout)) == "Operation timed out"));
                 expect(fatal(find_error(TestError::denied) != nullptr));
                 expect(fatal(std::string(find_error(TestError::denied)->name) == "denied"));
             }};

UTest errors_and_conditions{
    "static domain errors stay errors and conditions stay generic", tag{"[static_domain]"}, [] {
        constexpr Error error = make_error(TestError::timeout);
        static_assert(error.is_valid());
        static_assert(error.domain == make_user_domain(2, 0, 0));
        static_assert(error.value == 1);
        static_assert(!Status{error}.ok());
        static_assert(Status::success().ok());
        expect(fatal(default_condition(TestError::timeout) == make_condition(GenericCondition::timed_out)));
        expect(fatal(default_condition(TestError::denied) == make_condition(GenericCondition::permission_denied)));
    }};

UTest typed{"typed static errors are small and erase at the boundary", tag{"[static_domain][typed]"}, [] {
                constexpr auto typed = make_basic_error(TestError::timeout);
                static_assert(sizeof(TestError_error) == sizeof(ErrorValue));
                static_assert(sizeof(TestError_error) == 4);
                static_assert(TestError_error::domain_id == make_user_domain(2, 0, 0));
                static_assert(typed.is_valid());
                static_assert(typed.value() == 1);
                static_assert(typed.erase() == make_error(TestError::timeout));
                static_assert(typed == make_condition(GenericCondition::timed_out));
                static_assert(typed == GenericCondition::timed_out);
                static_assert(!(typed == make_condition(GenericCondition::permission_denied)));
                static_assert(equivalent(TestError_domain, 1, make_condition(GenericCondition::timed_out)));
                static_assert(equivalent(
                    TestError_domain, make_error(TestError::timeout), make_condition(GenericCondition::timed_out)));

                constexpr auto unknown = make_basic_error(static_cast<TestError>(99));
                static_assert(!(unknown == make_condition(GenericCondition::unknown)));

                constexpr auto typed_status = make_basic_status(TestError::denied);
                static_assert(sizeof(TestError_status) == 4);
                static_assert(typed_status.failed());
                static_assert(typed_status.error() == make_basic_error(TestError::denied));
                static_assert(typed_status.erase() == Status{make_error(TestError::denied)});

                static_assert(TestError_status{}.is_uninitialized());
                static_assert(TestError_status::success().ok());
            }};

UTest erased{"typed static errors erase to process-local erased errors", tag{"[static_domain][erased]"}, [] {
                 constexpr auto typed = make_basic_error(TestError::timeout);
                 const ErasedError erased = typed.erase_erased();

                 expect(fatal(erased.valid()));
                 expect(fatal(erased.domain_id() == make_user_domain(2, 0, 0)));
                 expect(fatal(erased.payload() == static_cast<ErasedPayload>(typed.value())));

                 char name[16] = {};
                 expect(fatal(erased.name(name, sizeof(name)) == std::strlen("TEST")));
                 expect(fatal(std::string(name) == "TEST"));

                 char message[64] = {};
                 expect(fatal(erased.message(message, sizeof(message)) == std::strlen("Operation timed out")));
                 expect(fatal(std::string(message) == "Operation timed out"));

                 expect(fatal(erased.condition() == make_condition(GenericCondition::timed_out)));
                 expect(fatal(erased == make_condition(GenericCondition::timed_out)));
                 expect(fatal(erased == GenericCondition::timed_out));
                 expect(fatal(!(erased == make_condition(GenericCondition::permission_denied))));
                 expect(fatal(erased.to_error() == make_error(TestError::timeout)));

                 const ErasedError invalid;
                 expect(fatal(!invalid.valid()));
                 expect(fatal(invalid.domain_id() == invalid_domain));
                 expect(fatal(invalid.name(nullptr, 0) == 0));
                 expect(fatal(invalid.message(nullptr, 0) == 0));
                 expect(fatal(invalid.condition() == make_condition(GenericCondition::unknown)));
                 expect(fatal(!invalid.equivalent(make_condition(GenericCondition::unknown))));
                 expect(fatal(invalid.to_error() == uninitialized_error));
             }};

UTest unknown{"unknown static codes fail closed", tag{"[static_domain]"}, [] {
                  constexpr auto unknown_code = static_cast<TestError>(99);
                  expect(fatal(find_error(unknown_code) == nullptr));
                  static_assert(message(unknown_code) == nullptr);
                  expect(fatal(std::string(to_string(unknown_code)) == "unknown"));
                  expect(fatal(default_condition(unknown_code) == make_condition(GenericCondition::unknown)));
              }};

UTest core{"the built-in core domain declares EPCD's own codes", tag{"[static_domain][core]"}, [] {
               static_assert(CoreError_domain.descriptor.domain == domain::core);
               static_assert(CoreError_domain.error_count == 7);
               expect(fatal(std::string(CoreError_domain.name) == "EPCD"));

               static_assert(make_error(CoreError::unknown_domain).value == 2);
               expect(fatal(std::string(to_string(CoreError::provider_unavailable)) == "provider_unavailable"));
               expect(fatal(default_condition(CoreError::unsupported_version)
                            == make_condition(GenericCondition::not_supported)));
           }};
