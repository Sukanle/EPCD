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
#ifndef SKL_EPCD_CORE_ERROR_H
#define SKL_EPCD_CORE_ERROR_H

#include <stddef.h>

#include <type_traits>

#include "SKL/EPCD/Core/Domain.h"

// Error is EPCD's stable failure identity: a DomainId plus a non-zero value.
//
// Error never represents success. There is no ok() and no success sentinel; a
// default-constructed or invalid Error is still a failure, it simply has no
// usable domain/value. Success belongs to Status and Result<T>, which carry an
// explicit status-domain discriminant. This keeps a forgotten assignment or a
// zero-initialized ABI record from silently becoming success.

namespace skl::epcd {

namespace detail {

[[nodiscard]] constexpr bool valid_error_fields(DomainId domain_id, ErrorValue error_value) noexcept {
    return domain_id != invalid_domain && domain_id != domain::status && error_value != 0;
}

}   // namespace detail

struct Error {
    DomainId domain{invalid_domain};
    ErrorValue value{0};

    constexpr Error() noexcept = default;

    // Invalid field combinations normalize to the uninitialized failure rather
    // than to success. In particular Error{domain, 0} is not a successful code.
    constexpr Error(DomainId domain_id, ErrorValue error_value) noexcept
        : domain{detail::valid_error_fields(domain_id, error_value) ? domain_id : invalid_domain}
        , value{detail::valid_error_fields(domain_id, error_value) ? error_value : 0} {}

    [[nodiscard]] constexpr bool is_valid() const noexcept { return detail::valid_error_fields(domain, value); }

    [[nodiscard]] constexpr bool is_uninitialized() const noexcept { return domain == invalid_domain && value == 0; }

    friend constexpr bool operator==(const Error &lhs, const Error &rhs) noexcept {
        return lhs.domain == rhs.domain && lhs.value == rhs.value;
    }

    friend constexpr bool operator!=(const Error &lhs, const Error &rhs) noexcept { return !(lhs == rhs); }
};

// A default Error is deliberately a failure. It is useful as a "not set yet"
// sentinel and as the zero-initialized C ABI state.
inline constexpr Error uninitialized_error{};

[[nodiscard]] constexpr Error make_error(DomainId domain_id, ErrorValue error_value) noexcept {
    return Error{domain_id, error_value};
}

static_assert(std::is_standard_layout_v<Error>);
static_assert(std::is_trivially_copyable_v<Error>);
static_assert(std::is_trivially_destructible_v<Error>);
static_assert(sizeof(Error) == 16, "Error layout is part of the identity protocol");
static_assert(alignof(Error) == 8, "Error alignment is part of the identity protocol");
static_assert(offsetof(Error, domain) == 0, "Error field order is fixed");
static_assert(offsetof(Error, value) == 8, "Error field order is fixed");

}   // namespace skl::epcd

#endif   // SKL_EPCD_CORE_ERROR_H
