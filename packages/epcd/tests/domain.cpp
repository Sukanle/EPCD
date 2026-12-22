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

UTest owners{"owner values partition into EPCD, SKL and user namespaces", tag{"[domain]"}, [] {
                 static_assert(owner_epcd == 0);
                 static_assert(owner_skl == 1);
                 static_assert(owner_user_begin == 2);
                 static_assert(owner_user_end == 15);
                 static_assert(domain::skl_party_begin == 0X1000000000000000ULL);
                 static_assert(domain::skl_party_end == 0X1FFFFFFFFFFFFFFFULL);

                 static_assert(!is_valid_domain(invalid_domain));
                 static_assert(!is_epcd_domain(invalid_domain));
                 static_assert(!is_skl_domain(invalid_domain));
                 static_assert(!is_user_domain(invalid_domain));
                 static_assert(!is_builtin_domain(invalid_domain));
                 static_assert(!is_allocatable_domain(invalid_domain));

                 static_assert(is_epcd_domain(domain::core));
                 static_assert(is_builtin_domain(domain::diagnostic));
                 static_assert(!is_skl_domain(domain::core));
                 static_assert(!is_user_domain(domain::core));
                 static_assert(!is_allocatable_domain(domain::core));
                 static_assert(!DomainDescriptor{domain::status, 0, domain_descriptor_version, 0}.is_valid());

                 static_assert(is_skl_domain(domain::skl_party_begin));
                 static_assert(is_skl_domain(domain::skl_party_end));
                 static_assert(!is_skl_domain(domain::skl_party_end + 1));
                 static_assert(!is_user_domain(domain::skl_party_begin));
                 static_assert(is_allocatable_domain(domain::skl_party_begin));

                 // Every owner from 2 through 15 is a user namespace, independent of
                 // the module/local bits.
                 constexpr auto partition = [] {
                     for (DomainId owner = 0; owner <= 15; ++owner) {
                         const DomainId id = (owner << domain_owner_shift) | 0X0ABC000000000123ULL;
                         if (is_epcd_domain(id) != (owner == 0)) return false;
                         if (is_skl_domain(id) != (owner == 1)) return false;
                         if (is_user_domain(id) != (owner >= 2)) return false;
                         if (is_allocatable_domain(id) != (owner >= 1)) return false;
                     }
                     return true;
                 }();
                 static_assert(partition);

                 static_assert(is_user_domain(make_user_domain(2, 0, 0)));
                 static_assert(is_user_domain(make_user_domain(3, 0X123, 0X456)));
                 static_assert(is_user_domain(make_user_domain(4, 0, 0)));
                 static_assert(is_user_domain(make_user_domain(15, 0XFFF, 0XFFFFFFFFFFFFULL)));
                 static_assert(is_allocatable_domain(make_user_domain(15, 0, 0)));
                 static_assert(!is_skl_domain(make_user_domain(3, 0, 0)));
             }};

UTest user_factory{"user domains require an assigned owner namespace", tag{"[domain]"}, [] {
                       static_assert(make_user_domain(0, 0, 0) == invalid_domain);
                       static_assert(make_user_domain(1, 0, 0) == invalid_domain);
                       static_assert(make_user_domain(16, 0, 0) == invalid_domain);
                       static_assert(make_user_domain(~DomainId{0}, 0, 0) == invalid_domain);

                       constexpr DomainId domain3 = make_user_domain(3, 0X0ABC, 0XDEF);
                       static_assert(domain_owner(domain3) == 3);
                       static_assert(domain_module(domain3) == 0X0ABC);
                       static_assert(domain_local(domain3) == 0XDEF);
                       static_assert(is_user_domain(domain3));

                       constexpr DomainId other = make_user_domain(4, 0X0ABC, 0XDEF);
                       static_assert(domain3 != other);
                       static_assert(domain_owner(other) == 4);

                       // Module ids are 12 bits; out-of-range bits are masked, never shifted into
                       // the owner field.
                       constexpr DomainId truncated = make_user_domain(3, 0XFFFF, 0);
                       static_assert(domain_owner(truncated) == 3);
                       static_assert(domain_module(truncated) == domain_module_max);
                       static_assert(domain_local(truncated) == 0);
                   }};

UTest mask_layout{"module and local ids are extracted from the mask layout", tag{"[domain]"}, [] {
                      constexpr DomainId skl = make_skl_domain(0X123, 0X456);
                      static_assert(domain_owner(skl) == owner_skl);
                      static_assert(domain_module(skl) == 0X123);
                      static_assert(domain_local(skl) == 0X456);
                      static_assert(is_skl_domain(skl));
                      static_assert(is_allocatable_domain(skl));

                      constexpr DomainId checked = make_skl_domain(0XFFFF, 0);
                      static_assert(domain_owner(checked) == owner_skl);
                      static_assert(domain_module(checked) == domain_module_max);
                      static_assert(domain_local(checked) == 0);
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

        constexpr DomainDescriptor described{make_user_domain(2, 0, 0), 0XDEADBEEFULL, domain_descriptor_version, 0};
        static_assert(described.is_valid());
        static_assert(described.domain == make_user_domain(2, 0, 0));
        static_assert(described.interface_hash == 0XDEADBEEFULL);
        static_assert(described.version == domain_descriptor_version);

        constexpr DomainDescriptor empty{};
        static_assert(!empty.is_valid());
        static_assert(!DomainDescriptor{domain::status, 0, domain_descriptor_version, 0}.is_valid());

        // User owner values are structural identities, not provider registrations.
        static_assert(DomainDescriptor{make_user_domain(3, 0, 0), 0, domain_descriptor_version, 0}.is_valid());
        static_assert(DomainDescriptor{make_user_domain(4, 0, 0), 0, domain_descriptor_version, 0}.is_valid());
        static_assert(DomainDescriptor{make_user_domain(15, 0, 0), 0, domain_descriptor_version, 0}.is_valid());

        // The same domain with a new contract hash is still the same domain, but the
        // descriptors are not equal: contract compatibility is checked separately.
        constexpr DomainDescriptor recontracted{make_user_domain(2, 0, 0), 0XCAFEBABEULL, domain_descriptor_version, 0};
        static_assert(described != recontracted);
        static_assert(described.domain == recontracted.domain);
    }};
