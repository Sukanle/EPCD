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

#include <stddef.h>

import std.compat;
import skl.epcd;
import mcpplibs.mtest;

using mcpplibs::mtest::expect;
using mcpplibs::mtest::fatal;
using mcpplibs::mtest::tag;
using mcpplibs::mtest::UTest;

using namespace skl::epcd;

UTest frozen_identity{"generic conditions have a frozen numeric identity", tag{"[condition]"}, [] {
                          static_assert(static_cast<ErrorValue>(GenericCondition::unknown) == -1);
                          static_assert(static_cast<ErrorValue>(GenericCondition::none) == 0);
                          static_assert(static_cast<ErrorValue>(GenericCondition::address_family_not_supported) == 1);
                          static_assert(static_cast<ErrorValue>(GenericCondition::address_in_use) == 2);
                          static_assert(static_cast<ErrorValue>(GenericCondition::permission_denied) == 62);
                          static_assert(static_cast<ErrorValue>(GenericCondition::timed_out) == 72);
                          static_assert(static_cast<ErrorValue>(GenericCondition::wrong_protocol_type) == 78);
                          static_assert(generic_condition_max == 78);
                      }};

UTest normalized_none{"no condition normalizes to all-zero", tag{"[condition]"}, [] {
                          constexpr ErrorCondition none = make_condition(GenericCondition::none);
                          static_assert(none == no_condition);
                          static_assert(none.is_none());
                          static_assert(none.is_canonical());
                          static_assert(none.domain == invalid_domain);
                          static_assert(none.value == 0);
                          static_assert(to_generic_condition(none) == GenericCondition::none);
                      }};

UTest round_trip{"every generic condition round-trips through the condition category", tag{"[condition]"}, [] {
                     for (ErrorValue value = 1; value <= generic_condition_max; ++value) {
                         const auto condition = static_cast<GenericCondition>(value);
                         const ErrorCondition encoded = make_condition(condition);

                         expect(fatal(encoded.domain == domain::condition));
                         expect(fatal(encoded.value == value));
                         expect(fatal(!encoded.is_none()));
                         expect(fatal(encoded.is_canonical()));
                         expect(fatal(to_generic_condition(encoded) == condition));
                         expect(fatal(to_string(condition) != nullptr));
                         expect(fatal(std::string(to_string(condition)) != "unknown"));
                     }
                 }};

UTest unclassified{
    "unclassified values are never treated as no condition", tag{"[condition]"}, [] {
        static_assert(
            to_generic_condition(ErrorCondition{domain::condition, static_cast<ErrorValue>(GenericCondition::unknown)})
            == GenericCondition::unknown);
        static_assert(to_generic_condition(ErrorCondition{domain::condition, generic_condition_max + 1})
                      == GenericCondition::unknown);
        static_assert(to_generic_condition(ErrorCondition{domain::condition, -5}) == GenericCondition::unknown);

        // A condition from another category is not silently reinterpreted as a
        // generic one, even when its numeric value happens to match.
        static_assert(to_generic_condition(ErrorCondition{domain::usr_party_begin, 72}) == GenericCondition::unknown);

        expect(fatal(std::string(to_string(GenericCondition::unknown)) == "unknown"));
        expect(fatal(std::string(to_string(static_cast<GenericCondition>(generic_condition_max + 1))) == "unknown"));
    }};

UTest layout{"ErrorCondition is a plain fixed-layout value", tag{"[condition]"}, [] {
                 static_assert(std::is_standard_layout_v<ErrorCondition>);
                 static_assert(std::is_trivially_copyable_v<ErrorCondition>);
                 static_assert(std::is_trivially_destructible_v<ErrorCondition>);
                 static_assert(sizeof(ErrorCondition) == 16);
                 static_assert(alignof(ErrorCondition) == 8);
                 static_assert(offsetof(ErrorCondition, domain) == 0);
                 static_assert(offsetof(ErrorCondition, value) == 8);

                 constexpr ErrorCondition left = make_condition(GenericCondition::timed_out);
                 constexpr ErrorCondition right = make_condition(GenericCondition::timed_out);
                 constexpr ErrorCondition other = make_condition(GenericCondition::permission_denied);
                 static_assert(left == right);
                 static_assert(left != other);
             }};
