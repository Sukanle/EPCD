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
#ifndef SKL_EPCD_CORE_ERASED_ERROR_H
#define SKL_EPCD_CORE_ERASED_ERROR_H

#include <cstdint>
#include <stdint.h>

#include <type_traits>

#include "SKL/EPCD/Core/Condition.h"
#include "SKL/EPCD/Core/Domain.h"
#include "SKL/EPCD/Core/Error.h"

// ErasedError is the optional middle layer between a typed static-domain error
// (BasicError<Domain>, 4 bytes) and the stable Error identity (16 bytes).
//
// It is process-local and non-owning: the domain object and any pointer payload
// must outlive the ErasedError. Its domain pointer is deliberately kept out of
// Error; to_error() is the only conversion into the persistent identity. This
// keeps serialization, shared memory and cross-DLL records pointer-free.

namespace skl::epcd {

using ErasedPayload = std::intptr_t;

inline constexpr uint32_t erased_domain_vtable_version = 1;

// A process-local domain contract for erased errors. The vtable is intentionally
// smaller than the provider ABI: it is a value-model bridge, not a dynamic
// module ABI. A custom payload is carried as an ErasedPayload (an integer or a
// pointer cast to std::intptr_t); ownership and lifetime remain the caller's.
struct ErasedDomainVTable final {
    uint32_t size{};
    uint32_t version{};

    DomainId (*domain_id)(const void *self) noexcept {};
    uint32_t (*name)(const void *self, char *buffer, uint32_t capacity) noexcept {};
    uint32_t (*message)(const void *self, ErasedPayload payload, char *buffer, uint32_t capacity) noexcept {};
    bool (*default_condition)(
        const void *self, ErasedPayload payload, DomainId *condition_domain, ErrorValue *condition_value) noexcept {};
    bool (*equivalent)(const void *self, ErasedPayload payload, ErrorCondition condition) noexcept {};
    Error (*to_error)(const void *self, ErasedPayload payload) noexcept {};
};

struct ErasedDomain final {
    const ErasedDomainVTable *vtable{};
    const void *self{};
};

[[nodiscard]] constexpr bool valid_erased_domain(const ErasedDomain &domain) noexcept {
    const ErasedDomainVTable *vtable = domain.vtable;
    return vtable != nullptr
        && vtable->size >= sizeof(ErasedDomainVTable)
        && vtable->version == erased_domain_vtable_version
        && vtable->domain_id != nullptr
        && vtable->name != nullptr
        && vtable->message != nullptr
        && vtable->default_condition != nullptr
        && vtable->equivalent != nullptr
        && vtable->to_error != nullptr;
}

class ErasedError final {
public:
    constexpr ErasedError() noexcept = default;

    constexpr ErasedError(const ErasedDomain &domain, ErasedPayload payload) noexcept
        : _domain{&domain}
        , _payload{payload} {}

    [[nodiscard]] constexpr bool valid() const noexcept { return _domain != nullptr && valid_erased_domain(*_domain); }

    [[nodiscard]] DomainId domain_id() const noexcept {
        return valid() ? _domain->vtable->domain_id(_domain->self) : invalid_domain;
    }

    [[nodiscard]] uint32_t name(char *buffer, uint32_t capacity) const noexcept {
        return valid() ? _domain->vtable->name(_domain->self, buffer, capacity) : 0;
    }

    [[nodiscard]] uint32_t message(char *buffer, uint32_t capacity) const noexcept {
        return valid() ? _domain->vtable->message(_domain->self, _payload, buffer, capacity) : 0;
    }

    [[nodiscard]] ErrorCondition condition() const noexcept {
        if (!valid()) return make_condition(GenericCondition::unknown);
        DomainId condition_domain = invalid_domain;
        ErrorValue condition_value = 0;
        if (!_domain->vtable->default_condition(_domain->self, _payload, &condition_domain, &condition_value))
            return make_condition(GenericCondition::unknown);
        return ErrorCondition{condition_domain, condition_value};
    }

    [[nodiscard]] bool equivalent(ErrorCondition condition) const noexcept {
        return valid() && _domain->vtable->equivalent(_domain->self, _payload, condition);
    }

    // The only conversion into the persistent Error identity. An invalid erased
    // value, or a domain that cannot provide a stable mapping, fails closed.
    [[nodiscard]] Error to_error() const noexcept {
        if (!valid()) return Error{};
        const Error error = _domain->vtable->to_error(_domain->self, _payload);
        return error.is_valid() ? error : Error{};
    }

    [[nodiscard]] ErasedPayload payload() const noexcept { return _payload; }

    friend bool operator==(const ErasedError &lhs, ErrorCondition rhs) noexcept { return lhs.equivalent(rhs); }
    friend bool operator!=(const ErasedError &lhs, ErrorCondition rhs) noexcept { return !lhs.equivalent(rhs); }
    friend bool operator==(ErrorCondition lhs, const ErasedError &rhs) noexcept { return rhs.equivalent(lhs); }
    friend bool operator!=(ErrorCondition lhs, const ErasedError &rhs) noexcept { return !rhs.equivalent(lhs); }
    friend bool operator==(const ErasedError &lhs, GenericCondition rhs) noexcept {
        return lhs.equivalent(make_condition(rhs));
    }
    friend bool operator!=(const ErasedError &lhs, GenericCondition rhs) noexcept {
        return !lhs.equivalent(make_condition(rhs));
    }
    friend bool operator==(GenericCondition lhs, const ErasedError &rhs) noexcept {
        return rhs.equivalent(make_condition(lhs));
    }
    friend bool operator!=(GenericCondition lhs, const ErasedError &rhs) noexcept {
        return !rhs.equivalent(make_condition(lhs));
    }

private:
    const ErasedDomain *_domain{};
    ErasedPayload _payload{};
};

static_assert(std::is_standard_layout_v<ErasedError>);
static_assert(std::is_trivially_copyable_v<ErasedError>);
static_assert(sizeof(ErasedError) == sizeof(void *) + sizeof(ErasedPayload), "erased error is two words");
static_assert(alignof(ErasedError) == alignof(void *), "erased error alignment is pointer alignment");

}   // namespace skl::epcd

#endif   // SKL_EPCD_CORE_ERASED_ERROR_H
