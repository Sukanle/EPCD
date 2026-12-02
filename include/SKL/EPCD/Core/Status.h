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
#ifndef SKL_EPCD_CORE_STATUS_H
#define SKL_EPCD_CORE_STATUS_H

#include <type_traits>

#include "SKL/EPCD/Core/Error.h"

// Status is success or failure for an operation that has no value to return.
//
// The default state is an uninitialized failure. Success is explicit:
// Status::success() stores the reserved domain::status discriminant. This means
// Status{}, a zero-initialized C record and a forgotten assignment are all
// failures, never accidental successes. Result<T> is the value-carrying form.

namespace skl::epcd {

class Status final {
public:
    constexpr Status() noexcept = default;   // {0,0}: uninitialized failure

    [[nodiscard]] static constexpr Status success() noexcept { return Status{domain::status, 0}; }

    constexpr Status(Error error) noexcept
        : _domain{error.is_valid() ? error.domain : invalid_domain}
        , _value{error.is_valid() ? error.value : 0} {}

    [[nodiscard]] constexpr bool ok() const noexcept { return _domain == domain::status && _value == 0; }

    [[nodiscard]] constexpr bool failed() const noexcept { return !ok(); }

    [[nodiscard]] constexpr bool is_uninitialized() const noexcept { return _domain == invalid_domain && _value == 0; }

    // Precondition: failed(). A success status has no Error payload.
    [[nodiscard]] constexpr Error error() const noexcept { return Error{_domain, _value}; }

    [[nodiscard]] constexpr explicit operator bool() const noexcept { return ok(); }

    friend constexpr bool operator==(const Status &lhs, const Status &rhs) noexcept {
        return lhs._domain == rhs._domain && lhs._value == rhs._value;
    }

    friend constexpr bool operator!=(const Status &lhs, const Status &rhs) noexcept { return !(lhs == rhs); }

private:
    constexpr Status(DomainId domain_id, ErrorValue status_value) noexcept
        : _domain{domain_id}
        , _value{status_value} {}

    DomainId _domain{invalid_domain};
    ErrorValue _value{0};
};

static_assert(std::is_standard_layout_v<Status>);
static_assert(std::is_trivially_copyable_v<Status>);
static_assert(std::is_trivially_destructible_v<Status>);
static_assert(sizeof(Status) == 16, "Status layout is part of the ABI contract");
static_assert(alignof(Status) == 8, "Status alignment is part of the ABI contract");

}   // namespace skl::epcd

#endif   // SKL_EPCD_CORE_STATUS_H
