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

using mcpplibs::mtest::fatal;
using mcpplibs::mtest::tag;
using mcpplibs::mtest::UTest;

using namespace skl::epcd;

UTest error_value{"ErrorValue is a frozen 32-bit enumerated code", tag{"[domain][error_value]"}, [] {
                      static_assert(sizeof(ErrorValue) == 4);
                      static_assert(error_value_bits == 32);
                  }};

UTest builtins{"built-in domain identities are stable and distinct", tag{"[domain]"}, [] {
                   static_assert(domain::core == 0X1);
                   static_assert(domain::condition == 0X2);
                   static_assert(domain::std_compat == 0X3);
                   static_assert(domain::diagnostic == 0X4);
                   static_assert(domain::status == 0X5);

                   static_assert(domain::core != domain::condition);
                   static_assert(domain::condition != domain::std_compat);
                   static_assert(domain::std_compat != domain::diagnostic);
                   static_assert(domain::diagnostic != domain::status);
               }};

UTest masks{"owner masks reserve the SKL and user ranges", tag{"[domain]"}, [] {
                static_assert(domain::skl_party_begin == 0X1000000000000000ULL);
                static_assert(domain::skl_party_end == 0X1FFFFFFFFFFFFFFFULL);
                static_assert(domain::usr_party_begin == 0X2000000000000000ULL);
                static_assert(domain::usr_party_end == 0X2FFFFFFFFFFFFFFFULL);
                static_assert(domain::reserved_begin == 0X8000000000000000ULL);

                static_assert(!is_valid_domain(invalid_domain));
                static_assert(!is_epcd_domain(invalid_domain));
                static_assert(!is_builtin_domain(invalid_domain));
                static_assert(!is_allocatable_domain(invalid_domain));

                static_assert(is_epcd_domain(domain::core));
                static_assert(is_builtin_domain(domain::core));
                static_assert(is_builtin_domain(domain::diagnostic));
                static_assert(is_builtin_domain(domain::status));
                static_assert(!DomainDescriptor{domain::status, 0, domain_descriptor_version, 0}.is_valid());
                static_assert(!is_builtin_domain(domain::skl_party_begin));
                static_assert(!is_allocatable_domain(domain::core));

                static_assert(is_skl_party_domain(domain::skl_party_begin));
                static_assert(is_skl_party_domain(domain::skl_party_end));
                static_assert(!is_skl_party_domain(domain::skl_party_end + 1));

                static_assert(is_usr_party_domain(domain::usr_party_begin));
                static_assert(is_usr_party_domain(domain::usr_party_end));
                static_assert(!is_usr_party_domain(domain::usr_party_end + 1));

                static_assert(is_allocatable_domain(domain::skl_party_begin));
                static_assert(is_allocatable_domain(domain::usr_party_begin));
                static_assert(!is_allocatable_domain(domain::reserved_begin));
                static_assert(is_valid_domain(0XFFFFFFFFFFFFFFFFULL));
                static_assert(is_reserved_domain(0XFFFFFFFFFFFFFFFFULL));
                static_assert(!is_allocatable_domain(0XFFFFFFFFFFFFFFFFULL));
            }};

UTest mask_layout{"module and local ids are extracted from the mask layout", tag{"[domain]"}, [] {
                      constexpr DomainId skl = make_skl_domain(0X123, 0X456);
                      static_assert(domain_owner(skl) == owner_skl);
                      static_assert(domain_module(skl) == 0X123);
                      static_assert(domain_local(skl) == 0X456);
                      static_assert(is_skl_party_domain(skl));
                      static_assert(is_allocatable_domain(skl));

                      constexpr DomainId usr = make_usr_domain(0X0ABC, 0XDEF);
                      static_assert(domain_owner(usr) == owner_usr);
                      static_assert(domain_module(usr) == 0X0ABC);
                      static_assert(domain_local(usr) == 0XDEF);
                      static_assert(is_usr_party_domain(usr));
                      static_assert(is_allocatable_domain(usr));

                      // Module ids are 12 bits; out-of-range bits are masked, never shifted into
                      // the owner field.
                      constexpr DomainId truncated = make_skl_domain(0XFFFF, 0);
                      static_assert(domain_owner(truncated) == owner_skl);
                      static_assert(domain_module(truncated) == domain_module_max);
                      static_assert(domain_local(truncated) == 0);
                  }};

UTest descriptor{
    "DomainDescriptor keeps identity, contract and version separate", tag{"[domain]"}, [] {
        static_assert(std::is_standard_layout_v<DomainDescriptor>);
        static_assert(std::is_trivially_copyable_v<DomainDescriptor>);
        static_assert(sizeof(DomainDescriptor) == 24);
        static_assert(offsetof(DomainDescriptor, domain) == 0);
        static_assert(offsetof(DomainDescriptor, interface_hash) == 8);
        static_assert(offsetof(DomainDescriptor, version) == 16);
        static_assert(offsetof(DomainDescriptor, flags) == 20);

        constexpr DomainDescriptor described{domain::usr_party_begin, 0XDEADBEEFULL, domain_descriptor_version, 0};
        static_assert(described.is_valid());
        static_assert(described.domain == domain::usr_party_begin);
        static_assert(described.interface_hash == 0XDEADBEEFULL);
        static_assert(described.version == domain_descriptor_version);

        constexpr DomainDescriptor empty{};
        static_assert(!empty.is_valid());

        // The same domain with a new contract hash is still the same domain, but the
        // descriptors are not equal: contract compatibility is checked separately.
        constexpr DomainDescriptor recontracted{domain::usr_party_begin, 0XCAFEBABEULL, domain_descriptor_version, 0};
        static_assert(described != recontracted);
        static_assert(described.domain == recontracted.domain);
    }};
