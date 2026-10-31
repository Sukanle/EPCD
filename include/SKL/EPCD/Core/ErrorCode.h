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
#ifndef SKL_EPCD_CORE_ERROR_CODE_H
#define SKL_EPCD_CORE_ERROR_CODE_H

#include <stddef.h>

#include <type_traits>

#include "SKL/EPCD/Core/Domain.h"

// ErrorCode is EPCD's equivalent of std::error_code: a value plus a stable
// domain identity. Unlike std::error_code it owns no category pointer, has no
// virtual dispatch and remains valid after the producing module is unloaded.
//
// A success code is canonical only when both fields are zero. `ok()` reports
// the value field alone so that a stray non-zero domain on a zero value can
// never turn success into failure; `is_canonical()` exposes the stricter
// invariant for serialization and boundary checks.

namespace skl::epcd {

struct ErrorCode {
    DomainId domain{};
    ErrorValue value{};

    [[nodiscard]] constexpr bool ok() const noexcept { return value == 0; }

    [[nodiscard]] constexpr bool failed() const noexcept { return value != 0; }

    // A canonical success is all-zero; a canonical failure names a real domain.
    // A non-canonical code is still comparable and storable, but it should be
    // normalized before it crosses a serialization or ABI boundary.
    [[nodiscard]] constexpr bool is_canonical() const noexcept {
        return value == 0 ? domain == invalid_domain : domain != invalid_domain;
    }

    [[nodiscard]] constexpr ErrorCode normalized() const noexcept { return value == 0 ? ErrorCode{} : *this; }

    friend constexpr bool operator==(const ErrorCode &lhs, const ErrorCode &rhs) noexcept {
        return lhs.domain == rhs.domain && lhs.value == rhs.value;
    }

    friend constexpr bool operator!=(const ErrorCode &lhs, const ErrorCode &rhs) noexcept { return !(lhs == rhs); }
};

inline constexpr ErrorCode success{};

// The only supported way to build a code from a domain and a value: a zero
// value is normalized to the canonical success code, whatever domain the caller
// supplied. The function deliberately does not "repair" a failure that names
// no domain; is_canonical() reports it instead.
[[nodiscard]] constexpr ErrorCode make_error_code(DomainId domain_id, ErrorValue error_value) noexcept {
    return error_value == 0 ? ErrorCode{} : ErrorCode{domain_id, error_value};
}

static_assert(std::is_standard_layout_v<ErrorCode>);
static_assert(std::is_trivially_copyable_v<ErrorCode>);
static_assert(std::is_trivially_destructible_v<ErrorCode>);
static_assert(sizeof(ErrorCode) == 16, "ErrorCode layout is part of the identity protocol");
static_assert(alignof(ErrorCode) == 8, "ErrorCode alignment is part of the identity protocol");
static_assert(offsetof(ErrorCode, domain) == 0, "ErrorCode field order is fixed");
static_assert(offsetof(ErrorCode, value) == 8, "ErrorCode field order is fixed");

}   // namespace skl::epcd

#endif   // SKL_EPCD_CORE_ERROR_CODE_H
