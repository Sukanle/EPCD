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
#include <stdint.h>
#include <SKL/EPCD/CABI/Types.h>

export module skl.epcd:static_domain;

import std.compat;
import :condition;
import :domain;
import :erased;
import :error;
import :provider;
import :status;

export namespace skl::epcd {

struct StaticErrorInfo final {
    ErrorValue value{};
    const char *name{};
    const char *message{};
    GenericCondition condition{GenericCondition::unknown};
};

struct StaticDomainDescriptor final {
    DomainDescriptor descriptor{};
    const char *name{};
    const StaticErrorInfo *errors{};
    uint32_t error_count{};
};

static_assert(sizeof(StaticErrorInfo) == sizeof(epcd_static_error_info), "C ABI static entry layout changed");
static_assert(alignof(StaticErrorInfo) == alignof(epcd_static_error_info), "C ABI static entry alignment changed");
static_assert(
    sizeof(StaticDomainDescriptor) == sizeof(epcd_static_domain_descriptor), "C ABI static domain layout changed");
static_assert(
    alignof(StaticDomainDescriptor) == alignof(epcd_static_domain_descriptor), "C ABI static domain alignment changed");
static_assert(offsetof(StaticErrorInfo, value) == offsetof(epcd_static_error_info, value));
static_assert(offsetof(StaticErrorInfo, name) == offsetof(epcd_static_error_info, name));
static_assert(offsetof(StaticErrorInfo, message) == offsetof(epcd_static_error_info, message));
static_assert(offsetof(StaticErrorInfo, condition) == offsetof(epcd_static_error_info, condition));
static_assert(offsetof(StaticDomainDescriptor, descriptor) == offsetof(epcd_static_domain_descriptor, descriptor));
static_assert(offsetof(StaticDomainDescriptor, name) == offsetof(epcd_static_domain_descriptor, name));
static_assert(offsetof(StaticDomainDescriptor, errors) == offsetof(epcd_static_domain_descriptor, errors));
static_assert(offsetof(StaticDomainDescriptor, error_count) == offsetof(epcd_static_domain_descriptor, error_count));
static_assert(sizeof(DomainDescriptor) == sizeof(epcd_domain_descriptor), "C ABI domain descriptor layout changed");
static_assert(
    alignof(DomainDescriptor) == alignof(epcd_domain_descriptor), "C ABI domain descriptor alignment changed");

[[nodiscard]] constexpr const StaticErrorInfo *find_error(
    const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    if (domain.errors == nullptr) return nullptr;
    for (uint32_t i = 0; i < domain.error_count; ++i) {
        if (domain.errors[i].value == value) return &domain.errors[i];
    }
    return nullptr;
}

[[nodiscard]] constexpr Error make_error(const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    return make_error(domain.descriptor.domain, value);
}

// Unknown codes map to the generic `unknown` condition rather than to `none`.
[[nodiscard]] constexpr ErrorCondition default_condition(
    const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    const StaticErrorInfo *info = find_error(domain, value);
    return info != nullptr ? make_condition(info->condition) : make_condition(GenericCondition::unknown);
}

// Untranslated English message, or nullptr when the code is not declared.
[[nodiscard]] constexpr const char *message(const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    const StaticErrorInfo *info = find_error(domain, value);
    return info != nullptr ? info->message : nullptr;
}

[[nodiscard]] constexpr const char *to_string(const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    const StaticErrorInfo *info = find_error(domain, value);
    return info != nullptr ? info->name : "unknown";
}

// Static-domain equivalence without a provider. The domain descriptor and its
// table are compile-time constants, so a typed error can answer
// `code == condition` directly in Core. An unknown or invalid value is never
// equivalent to a condition; the comparison fails closed.
[[nodiscard]] constexpr bool equivalent(
    const StaticDomainDescriptor &domain, ErrorValue value, ErrorCondition condition) noexcept {
    const StaticErrorInfo *info = find_error(domain, value);
    return info != nullptr && make_condition(info->condition) == condition;
}

[[nodiscard]] constexpr bool equivalent(
    const StaticDomainDescriptor &domain, Error error, ErrorCondition condition) noexcept {
    return error.domain == domain.descriptor.domain && equivalent(domain, error.value, condition);
}

// A typed error identity. Domain is a tag type with `static constexpr DomainId
// id` and a `StaticDomainDescriptor descriptor`; the domain id is not stored in
// the value. Size is one ErrorValue (4 bytes). Use erase() at an API/ABI
// boundary to produce the stable 16-byte Error.
template<class Domain>
class BasicError final {
public:
    using domain_type = Domain;
    static constexpr DomainId domain_id = Domain::id;
    static constexpr const StaticDomainDescriptor &descriptor = Domain::descriptor;

    constexpr BasicError() noexcept = default;

    constexpr explicit BasicError(ErrorValue value) noexcept
        : _value{value} {}

    [[nodiscard]] constexpr ErrorValue value() const noexcept { return _value; }

    [[nodiscard]] constexpr bool is_valid() const noexcept { return _value != 0; }

    [[nodiscard]] constexpr Error erase() const noexcept { return make_error(Domain::id, _value); }

    [[nodiscard]] ErasedError erase_erased() const noexcept;

    [[nodiscard]] constexpr const char *message() const noexcept {
        return ::skl::epcd::message(Domain::descriptor, _value);
    }

    [[nodiscard]] constexpr const char *to_string() const noexcept {
        return ::skl::epcd::to_string(Domain::descriptor, _value);
    }

    [[nodiscard]] constexpr ErrorCondition condition() const noexcept {
        return default_condition(Domain::descriptor, _value);
    }

    [[nodiscard]] constexpr bool equivalent(ErrorCondition condition) const noexcept {
        return ::skl::epcd::equivalent(Domain::descriptor, _value, condition);
    }

    friend constexpr bool operator==(BasicError lhs, ErrorCondition rhs) noexcept { return lhs.equivalent(rhs); }

    friend constexpr bool operator!=(BasicError lhs, ErrorCondition rhs) noexcept { return !lhs.equivalent(rhs); }

    friend constexpr bool operator==(ErrorCondition lhs, BasicError rhs) noexcept { return rhs.equivalent(lhs); }

    friend constexpr bool operator!=(ErrorCondition lhs, BasicError rhs) noexcept { return !rhs.equivalent(lhs); }

    friend constexpr bool operator==(BasicError lhs, GenericCondition rhs) noexcept {
        return lhs.equivalent(make_condition(rhs));
    }

    friend constexpr bool operator!=(BasicError lhs, GenericCondition rhs) noexcept {
        return !lhs.equivalent(make_condition(rhs));
    }

    friend constexpr bool operator==(GenericCondition lhs, BasicError rhs) noexcept {
        return rhs.equivalent(make_condition(lhs));
    }

    friend constexpr bool operator!=(GenericCondition lhs, BasicError rhs) noexcept {
        return !rhs.equivalent(make_condition(lhs));
    }

    friend constexpr bool operator==(BasicError lhs, BasicError rhs) noexcept { return lhs._value == rhs._value; }

    friend constexpr bool operator!=(BasicError lhs, BasicError rhs) noexcept { return lhs._value != rhs._value; }

private:
    ErrorValue _value{0};
};


template<class Domain>
using BasicErrorCode = BasicError<Domain>;

// Adapts a static domain to the process-local erased domain ABI. The payload is
// the domain's 32-bit ErrorValue; custom domains can provide their own vtable
// for richer payloads.
template<class Domain>
struct StaticErasedDomain final {
    static constexpr const StaticDomainDescriptor &descriptor = Domain::descriptor;

    static DomainId domain_id(const void *) noexcept { return Domain::id; }

    static uint32_t name(const void *, char *buffer, uint32_t capacity) noexcept {
        return write_text(descriptor.name, buffer, capacity);
    }

    static uint32_t message(const void *, ErasedPayload payload, char *buffer, uint32_t capacity) noexcept {
        return write_text(::skl::epcd::message(descriptor, static_cast<ErrorValue>(payload)), buffer, capacity);
    }

    static bool default_condition(
        const void *, ErasedPayload payload, DomainId *condition_domain, ErrorValue *condition_value) noexcept {
        const StaticErrorInfo *info = find_error(descriptor, static_cast<ErrorValue>(payload));
        if (info == nullptr) return false;
        const ErrorCondition condition = make_condition(info->condition);
        if (condition_domain != nullptr) *condition_domain = condition.domain;
        if (condition_value != nullptr) *condition_value = condition.value;
        return true;
    }

    static bool equivalent(const void *, ErasedPayload payload, ErrorCondition condition) noexcept {
        return ::skl::epcd::equivalent(descriptor, static_cast<ErrorValue>(payload), condition);
    }

    static Error to_error(const void *, ErasedPayload payload) noexcept {
        return make_error(Domain::id, static_cast<ErrorValue>(payload));
    }

    static const ErasedDomainVTable vtable;
    static const ErasedDomain domain;
};

template<class Domain>
inline constexpr ErasedDomainVTable StaticErasedDomain<Domain>::vtable{
    sizeof(ErasedDomainVTable),
    erased_domain_vtable_version,
    &StaticErasedDomain<Domain>::domain_id,
    &StaticErasedDomain<Domain>::name,
    &StaticErasedDomain<Domain>::message,
    &StaticErasedDomain<Domain>::default_condition,
    &StaticErasedDomain<Domain>::equivalent,
    &StaticErasedDomain<Domain>::to_error,
};

template<class Domain>
inline constexpr ErasedDomain StaticErasedDomain<Domain>::domain{
    &StaticErasedDomain<Domain>::vtable, &StaticErasedDomain<Domain>::descriptor};

template<class Domain>
[[nodiscard]] ErasedError BasicError<Domain>::erase_erased() const noexcept {
    return ErasedError{StaticErasedDomain<Domain>::domain, static_cast<ErasedPayload>(_value)};
}

// The typed counterpart of Status. It is one ErrorValue (4 bytes): 0 is
// success, the minimum ErrorValue is the uninitialized failure, and any other
// value is a typed error. Success is explicit; the default is failure.
template<class Domain>
class BasicStatus final {
public:
    using domain_type = Domain;
    static constexpr ErrorValue uninitialized = std::numeric_limits<ErrorValue>::min();

    constexpr BasicStatus() noexcept = default;

    [[nodiscard]] static constexpr BasicStatus success() noexcept { return BasicStatus{0}; }

    constexpr BasicStatus(BasicError<Domain> error) noexcept
        : _value{error.is_valid() ? error.value() : uninitialized} {}

    [[nodiscard]] constexpr bool ok() const noexcept { return _value == 0; }

    [[nodiscard]] constexpr bool failed() const noexcept { return !ok(); }

    [[nodiscard]] constexpr bool is_uninitialized() const noexcept { return _value == uninitialized; }

    // Precondition: failed().
    [[nodiscard]] constexpr BasicError<Domain> error() const noexcept {
        return BasicError<Domain>{_value == uninitialized ? 0 : _value};
    }

    [[nodiscard]] constexpr Status erase() const noexcept { return ok() ? Status::success() : Status{error().erase()}; }

private:
    constexpr explicit BasicStatus(ErrorValue value) noexcept
        : _value{value} {}

    ErrorValue _value{uninitialized};
};


}   // namespace skl::epcd
