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
#ifndef SKL_EPCD_CORE_STATIC_DOMAIN_H
#define SKL_EPCD_CORE_STATIC_DOMAIN_H

#include <stdint.h>

#include <limits>
#include <type_traits>

#include "SKL/EPCD/Core/Condition.h"
#include "SKL/EPCD/Core/Domain.h"
#include "SKL/EPCD/Core/ErasedError.h"
#include "SKL/EPCD/Core/Error.h"
#include "SKL/EPCD/Core/Status.h"
#include "SKL/EPCD/Provider/ErrorCategory.h"

// Statically declared error domains.
//
// A domain table is immutable and lives in read-only storage. It contains the
// stable numeric code, a stable identifier spelling, an untranslated English
// message and the generic condition mapping. It contains no allocation, no
// provider object and no translated text.
//
/*
 *   #define EXAMPLE_ERRORS(X)                                            \
 *       X(address_in_use, 1, "Address already in use",                   \
 *         ::skl::epcd::GenericCondition::address_in_use)                 \
 *       X(permission_denied, 2, "Permission denied",                     \
 *         ::skl::epcd::GenericCondition::permission_denied)
 *
 *   EPCD_DEFINE_STATIC_DOMAIN(ExampleError,
 *       ::skl::epcd::make_skl_domain(0x001, 0x0001), "EXAMPLE", EXAMPLE_ERRORS);
 *
 * The module id and local id above are illustrative: the owning SKL module
 * allocates them. EPCD only reserves the SKL mask.
 */
//
// The generated enum is scoped, the `make_error` / `default_condition` /
// `message` / `to_string` overloads select it by type, and `ExampleError_domain`
// is the static descriptor. Existing numeric values must never be renumbered.
// Zero is reserved for Status success and is rejected at compile time.

namespace skl::epcd {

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

// One table entry. The message is an untranslated English fallback; the
// identifier is diagnostic spelling, never a comparison key.
#define EPCD_STATIC_ERROR_ENUM_ENTRY(identifier, value, message, condition) \
    identifier = static_cast<::skl::epcd::ErrorValue>(value),

#define EPCD_STATIC_ERROR_INFO_ENTRY(identifier, value, message, condition) \
    {static_cast<::skl::epcd::ErrorValue>(value), #identifier, message, condition},

#define EPCD_DEFINE_STATIC_DOMAIN(Type, domain_id, domain_name, list)                                                 \
    enum class Type : ::skl::epcd::ErrorValue {                                                                       \
        list(EPCD_STATIC_ERROR_ENUM_ENTRY)                                                                            \
    };                                                                                                                \
                                                                                                                      \
    [[maybe_unused]] inline constexpr ::skl::epcd::StaticErrorInfo Type##_errors[] = {                                \
        list(EPCD_STATIC_ERROR_INFO_ENTRY)};                                                                          \
                                                                                                                      \
    static_assert(                                                                                                    \
        []() constexpr {                                                                                              \
            for (const auto &entry : Type##_errors) {                                                                 \
                if (entry.value == 0) return false;                                                                   \
            }                                                                                                         \
            return true;                                                                                              \
        }(),                                                                                                          \
        "zero is reserved for status success and is not an error code");                                              \
                                                                                                                      \
    [[maybe_unused]] inline constexpr ::skl::epcd::StaticDomainDescriptor Type##_domain{                              \
        ::skl::epcd::DomainDescriptor{domain_id, 0, ::skl::epcd::domain_descriptor_version, 0}, \
        domain_name,   \
        Type##_errors, static_cast<uint32_t>(sizeof(Type##_errors) / sizeof(Type##_errors[0])) \
    };                  \
                                                                                                                      \
    struct Type##_tag final {                                                                                         \
        static constexpr ::skl::epcd::DomainId id = domain_id;                                                        \
        static constexpr const ::skl::epcd::StaticDomainDescriptor &descriptor = Type##_domain;                       \
    };                                                                                                                \
                                                                                                                      \
    using Type##_error = ::skl::epcd::BasicError<Type##_tag>;                                                         \
    using Type##_error_code = Type##_error;                                                                           \
    using Type##_status = ::skl::epcd::BasicStatus<Type##_tag>;                                                       \
    using Type##_erased_domain = ::skl::epcd::StaticErasedDomain<Type##_tag>;                                         \
    static_assert(sizeof(Type##_error) == sizeof(::skl::epcd::ErrorValue), "typed error must be one word");           \
    static_assert(sizeof(Type##_status) == sizeof(::skl::epcd::ErrorValue), "typed status must be one word");         \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr Type##_error make_basic_error(Type value) noexcept {                     \
        return Type##_error{static_cast<::skl::epcd::ErrorValue>(value)};                                             \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr Type##_status make_basic_status(Type value) noexcept {                   \
        return Type##_status{make_basic_error(value)};                                                                \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr ::skl::epcd::Error make_error(Type value) noexcept {                     \
        return ::skl::epcd::make_error(Type##_domain.descriptor.domain, static_cast<::skl::epcd::ErrorValue>(value)); \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr ::skl::epcd::ErrorCondition default_condition(Type value) noexcept {     \
        return ::skl::epcd::default_condition(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));            \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr const char *message(Type value) noexcept {                               \
        return ::skl::epcd::message(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                      \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr const char *to_string(Type value) noexcept {                             \
        return ::skl::epcd::to_string(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                    \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr const ::skl::epcd::StaticErrorInfo *find_error(Type value) noexcept {    \
        return ::skl::epcd::find_error(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                   \
    }

#endif   // SKL_EPCD_CORE_STATIC_DOMAIN_H
