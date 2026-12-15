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

#include <stdint.h>

import std.compat;
import skl.epcd;
import mcpplibs.mtest;

using mcpplibs::mtest::expect;
using mcpplibs::mtest::fatal;
using mcpplibs::mtest::tag;
using mcpplibs::mtest::UTest;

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

UTest payload{"erased errors carry process-local payload and map to stable identity", tag{"[erased]"}, [] {
                  RichPayload payload{42, "rich failure"};
                  ErasedError error{rich_erased_domain, reinterpret_cast<ErasedPayload>(&payload)};

                  expect(fatal(error.valid()));
                  expect(fatal(error.domain_id() == rich_domain));
                  expect(fatal(error.payload() == reinterpret_cast<ErasedPayload>(&payload)));

                  char name[16] = {};
                  expect(fatal(error.name(name, sizeof(name)) == std::strlen("RICH")));
                  expect(fatal(std::string(name) == "RICH"));

                  char message[64] = {};
                  expect(fatal(error.message(message, sizeof(message)) == std::strlen("rich failure")));
                  expect(fatal(std::string(message) == "rich failure"));

                  expect(fatal(error.condition() == make_condition(GenericCondition::timed_out)));
                  expect(fatal(error == make_condition(GenericCondition::timed_out)));
                  expect(fatal(!(error == make_condition(GenericCondition::permission_denied))));

                  expect(fatal(error.to_error() == make_error(rich_domain, 42)));
                  // The persistent identity never stores the domain pointer or payload pointer.
                  static_assert(sizeof(Error) == 16);
              }};

UTest layout{"erased errors keep the two-word value layout", tag{"[erased]"}, [] {
                 static_assert(std::is_standard_layout_v<ErasedError>);
                 static_assert(std::is_trivially_copyable_v<ErasedError>);
                 static_assert(sizeof(ErasedError) == 2 * sizeof(void *));
             }};

UTest malformed{"a malformed erased domain fails closed", tag{"[erased]"}, [] {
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

                    expect(fatal(!error.valid()));
                    expect(fatal(error.domain_id() == invalid_domain));
                    expect(fatal(error.to_error() == uninitialized_error));
                    expect(fatal(!(error == make_condition(GenericCondition::unknown))));
                }};
