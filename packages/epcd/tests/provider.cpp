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

module;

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

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::domain::usr_party_begin, "TEST", TEST_ERROR_LIST);

void invalid_descriptor(const void *, ::skl::epcd::DomainDescriptor *out) noexcept { *out = {}; }

}   // namespace

using namespace skl::epcd;

UTest write_text_case{"write_text reports the full length and truncates safely", tag{"[provider][text]"}, [] {
                          char small[3] = {'x', 'x', 'x'};
                          expect(fatal(write_text("hello", small, sizeof(small)) == 5));
                          expect(fatal(std::string(small) == "he"));

                          char exact[6] = {};
                          expect(fatal(write_text("hello", exact, sizeof(exact)) == 5));
                          expect(fatal(std::string(exact) == "hello"));

                          expect(fatal(write_text("hello", nullptr, 0) == 5));
                          expect(fatal(write_text(nullptr, nullptr, 0) == 0));

                          char empty[1] = {'x'};
                          expect(fatal(write_text("", empty, sizeof(empty)) == 0));
                          expect(fatal(empty[0] == '\0'));
                      }};

UTest static_category{
    "a static category exposes its descriptor and text", tag{"[provider]"}, [] {
        const StaticCategory category{TestError_domain};
        const ErrorCategoryRef ref{category.provider()};

        expect(fatal(ref.valid()));
        expect(fatal(ref.domain_id() == domain::usr_party_begin));
        expect(fatal(ref.descriptor().version == domain_descriptor_version));

        char name[32] = {};
        expect(fatal(ref.name(name, sizeof(name)) == 4));
        expect(fatal(std::string(name) == "TEST"));

        char message[64] = {};
        expect(fatal(ref.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
                     == std::strlen("Operation timed out")));
        expect(fatal(std::string(message) == "Operation timed out"));

        char truncated[8] = {};
        expect(fatal(ref.message(static_cast<ErrorValue>(TestError::timeout), truncated, sizeof(truncated))
                     == std::strlen("Operation timed out")));
        expect(fatal(std::string(truncated) == "Operati"));
    }};

UTest conditions{"condition mapping and equivalence use the provider", tag{"[provider]"}, [] {
                     const StaticCategory category{TestError_domain};
                     const ErrorCategoryRef ref{category.provider()};

                     expect(fatal(ref.default_condition(static_cast<ErrorValue>(TestError::timeout))
                                  == make_condition(GenericCondition::timed_out)));
                     expect(fatal(ref.default_condition(static_cast<ErrorValue>(TestError::denied))
                                  == make_condition(GenericCondition::permission_denied)));

                     // An undeclared value is `unknown`, never `none`.
                     expect(fatal(ref.default_condition(99) == make_condition(GenericCondition::unknown)));

                     expect(fatal(ref.equivalent(
                         static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::timed_out))));
                     expect(fatal(!ref.equivalent(static_cast<ErrorValue>(TestError::timeout),
                         make_condition(GenericCondition::permission_denied))));
                     expect(fatal(!ref.equivalent(99, make_condition(GenericCondition::unknown))));
                 }};

UTest describe{"describe rejects invalid errors and foreign domains", tag{"[provider]"}, [] {
                   const StaticCategory category{TestError_domain};
                   const ErrorCategoryRef ref{category.provider()};

                   char buffer[64] = {};
                   expect(fatal(ref.describe(make_error(TestError::denied), buffer, sizeof(buffer))
                                == std::strlen("Permission denied")));
                   expect(fatal(std::string(buffer) == "Permission denied"));

                   buffer[0] = 'x';
                   expect(fatal(ref.describe(Error{}, buffer, sizeof(buffer)) == 0));
                   expect(fatal(buffer[0] == 'x'));

                   const Error foreign = make_error(domain::usr_party_begin + 1, 2);
                   expect(fatal(ref.describe(foreign, buffer, sizeof(buffer)) == 0));
                   expect(fatal(buffer[0] == 'x'));
               }};

UTest malformed{"invalid or malformed providers fail closed", tag{"[provider]"}, [] {
                    const StaticCategory category{TestError_domain};
                    const ErrorCategoryProvider valid = category.provider();
                    const ErrorCategoryVTable static_category_vtable = *valid.vtable;

                    const ErrorCategoryRef empty{ErrorCategoryProvider{}};
                    expect(fatal(!empty.valid()));
                    expect(fatal(empty.domain_id() == invalid_domain));
                    expect(fatal(empty.message(1, nullptr, 0) == 0));
                    expect(fatal(empty.default_condition(1) == make_condition(GenericCondition::unknown)));
                    expect(fatal(!empty.equivalent(1, make_condition(GenericCondition::unknown))));

                    const ErrorCategoryRef no_self{
                        ErrorCategoryProvider{&static_category_vtable, nullptr}
                    };
                    expect(fatal(!no_self.valid()));

                    ErrorCategoryVTable vtable = static_category_vtable;
                    vtable.size = 0;
                    expect(fatal(!ErrorCategoryRef{
                        ErrorCategoryProvider{&vtable, &TestError_domain}
                    }
                            .valid()));

                    vtable = static_category_vtable;
                    vtable.version = 999;
                    expect(fatal(!ErrorCategoryRef{
                        ErrorCategoryProvider{&vtable, &TestError_domain}
                    }
                            .valid()));

                    vtable = static_category_vtable;
                    vtable.message = nullptr;
                    expect(fatal(!ErrorCategoryRef{
                        ErrorCategoryProvider{&vtable, &TestError_domain}
                    }
                            .valid()));

                    vtable = static_category_vtable;
                    vtable.descriptor = &invalid_descriptor;
                    expect(fatal(!ErrorCategoryRef{
                        ErrorCategoryProvider{&vtable, &TestError_domain}
                    }
                            .valid()));
                }};
