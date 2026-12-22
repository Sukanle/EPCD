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

export module skl.epcd:domain;

import std.compat;

// EPCD core — stable error identity.
//
// A domain is an independently versioned family of error values. Its identity
// is an explicitly assigned DomainId, never a DLL address, a load order, a
// registry index or a mutable string.
//
// DomainId layout (64 bits):
//
//   63..60   owner: 0 = EPCD, 1 = SKL, 2..15 = user-defined namespaces
//   59..48   module id: 12 bits, allocated by the owner, not by EPCD
//   47..0    local domain id: 48 bits, owned by the module
//
// EPCD defines only this layout, the EPCD built-in domains, and the structural
// owner classification. It does not assign user owner values or define SKL
// module ids: each owner namespace allocates its own module/local ids. Numeric
// identity is intentional; EPCD does not authenticate the origin of an error.
// The previous flat ranges and the current SKL error tables are archived under
// tmp/skl-error-migration for migration.
//
// A released DomainId is permanent. Withdrawing one requires a new id, and a
// registration that collides with an existing domain is an error rather than a
// silent replacement.

export namespace skl::epcd {

// Set by the module and checked by SKL/EPCD/Macros.h expansions. A translation
// unit that includes the macro header without importing skl.epcd cannot use
// the static-domain or propagation macros.
inline constexpr bool macros_ready = true;

using DomainId = uint64_t;

// ErrorValue is a 32-bit enumerated code, not a payload. Rich context (file,
// line, backtrace, arguments) belongs to the Diagnostic layer and must not be
// packed into the stable error identity.
using ErrorValue = int32_t;

inline constexpr unsigned error_value_bits = 32;
static_assert(sizeof(ErrorValue) == 4, "ErrorValue is a 32-bit enumerated code");

// The only value the protocol assigns to "no domain". It is not an allocatable
// domain and is never a valid Error domain; an Error with this domain is
// invalid/uninitialized and still represents failure.
inline constexpr DomainId invalid_domain = 0;

inline constexpr DomainId domain_owner_mask = 0XF000000000000000ULL;
inline constexpr DomainId domain_module_mask = 0X0FFF000000000000ULL;
inline constexpr DomainId domain_local_mask = 0X0000FFFFFFFFFFFFULL;
inline constexpr unsigned domain_owner_shift = 60;
inline constexpr unsigned domain_module_shift = 48;
inline constexpr DomainId domain_module_max = 0X0FFF;

inline constexpr DomainId owner_epcd = 0;
inline constexpr DomainId owner_skl = 1;
inline constexpr DomainId owner_user_begin = 2;
inline constexpr DomainId owner_user_end = 0XF;

inline constexpr DomainId skl_domain_mask = owner_skl << domain_owner_shift;

namespace domain {

// EPCD built-ins. These identities are part of the core protocol, so they must
// stay valid even when no provider is loaded.
inline constexpr DomainId core = 0X0000000000000001;
inline constexpr DomainId condition = 0X0000000000000002;
inline constexpr DomainId std_compat = 0X0000000000000003;
inline constexpr DomainId diagnostic = 0X0000000000000004;

// Reserved discriminator for Status success. It is not an error domain and an
// Error must never use it; Status::success() stores it so that zero-initialized
// or default-constructed values are failures, not accidental successes.
inline constexpr DomainId status = 0X0000000000000005;

inline constexpr DomainId builtin_end = 0X00000000000000FF;

// SKL owns this contiguous range. EPCD does not allocate its module or local
// ids. The user owner namespaces are not represented by one mask: callers pass
// the assigned owner value to make_user_domain.
inline constexpr DomainId skl_party_begin = skl_domain_mask;
inline constexpr DomainId skl_party_end = skl_domain_mask | domain_module_mask | domain_local_mask;

}   // namespace domain

[[nodiscard]] constexpr bool is_valid_domain(DomainId id) noexcept { return id != invalid_domain; }

[[nodiscard]] constexpr DomainId domain_owner(DomainId id) noexcept {
    return (id & domain_owner_mask) >> domain_owner_shift;
}

[[nodiscard]] constexpr DomainId domain_module(DomainId id) noexcept {
    return (id & domain_module_mask) >> domain_module_shift;
}

[[nodiscard]] constexpr DomainId domain_local(DomainId id) noexcept { return id & domain_local_mask; }

// Build a domain id inside the SKL mask. The module chooses both the 12-bit
// module id and the 48-bit local id; EPCD only supplies the mask.
[[nodiscard]] constexpr DomainId make_skl_domain(uint16_t module_id, uint64_t local_id) noexcept {
    return skl_domain_mask
         | ((static_cast<DomainId>(module_id) & domain_module_max) << domain_module_shift)
         | (local_id & domain_local_mask);
}

// Build a domain id inside a user-defined owner namespace. The factory keeps
// accidental use of the EPCD/SKL owners out of normal construction; it is not
// an ownership check or an authentication mechanism.
[[nodiscard]] constexpr DomainId make_user_domain(DomainId owner, uint16_t module_id, uint64_t local_id) noexcept {
    if (owner < owner_user_begin || owner > owner_user_end) return invalid_domain;
    return (owner << domain_owner_shift)
         | ((static_cast<DomainId>(module_id) & domain_module_max) << domain_module_shift)
         | (local_id & domain_local_mask);
}

[[nodiscard]] constexpr bool is_epcd_domain(DomainId id) noexcept {
    return is_valid_domain(id) && domain_owner(id) == owner_epcd;
}

[[nodiscard]] constexpr bool is_builtin_domain(DomainId id) noexcept {
    return is_epcd_domain(id) && domain_module(id) == 0 && domain_local(id) <= domain::builtin_end;
}

[[nodiscard]] constexpr bool is_skl_domain(DomainId id) noexcept {
    return is_valid_domain(id) && domain_owner(id) == owner_skl;
}

// True for every owner from 2 through 15. The owner value is an allocated
// namespace, not a statement about who created the value.
[[nodiscard]] constexpr bool is_user_domain(DomainId id) noexcept {
    return is_valid_domain(id) && domain_owner(id) >= owner_user_begin;
}

// True for domains that may be handed to a registry. EPCD-owned identities are
// built in and are not registered as providers.
[[nodiscard]] constexpr bool is_allocatable_domain(DomainId id) noexcept {
    return is_skl_domain(id) || is_user_domain(id);
}

// The descriptor a provider publishes for its domain. `interface_hash` is a
// 64-bit compatibility tag for the provider contract; it is related to, but not
// the same as, the stable domain identity. ABIX's authoritative InterfaceId is
// 128-bit and is validated separately when a binding is resolved, so this field
// must never be used as a substitute for that check. Zero means "no dynamic
// provider contract" (the normal case for a purely static domain table).
//
// A contract change therefore does not silently rename the domain, and two
// providers cannot claim one domain with different contracts.
//
// `is_valid()` checks the identity shape: every owner value is structurally
// valid, except for the uninitialized domain and the Status discriminator.
// Provider registration separately requires an allocatable domain.
inline constexpr uint32_t domain_descriptor_version = 1;

struct DomainDescriptor final {
    DomainId domain{};
    uint64_t interface_hash{};
    uint32_t version{};
    uint32_t flags{};

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return is_valid_domain(domain) && domain != domain::status;
    }

    friend constexpr bool operator==(const DomainDescriptor &lhs, const DomainDescriptor &rhs) noexcept {
        return lhs.domain == rhs.domain
            && lhs.interface_hash == rhs.interface_hash
            && lhs.version == rhs.version
            && lhs.flags == rhs.flags;
    }

    friend constexpr bool operator!=(const DomainDescriptor &lhs, const DomainDescriptor &rhs) noexcept {
        return !(lhs == rhs);
    }
};

static_assert(sizeof(DomainDescriptor) == 24, "DomainDescriptor layout is part of the identity protocol");
static_assert(alignof(DomainDescriptor) == 8, "DomainDescriptor alignment is part of the identity protocol");

}   // namespace skl::epcd
