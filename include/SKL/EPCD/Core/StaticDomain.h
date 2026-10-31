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

#include <cstdint>

#include "SKL/EPCD/Core/Condition.h"
#include "SKL/EPCD/Core/Domain.h"
#include "SKL/EPCD/Core/ErrorCode.h"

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
// The generated enum is scoped, the `make_error_code` / `default_condition` /
// `message` / `to_string` overloads select it by type, and `ExampleError_domain`
// is the static descriptor. Existing numeric values must never be renumbered.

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
    std::uint32_t error_count{};
};

[[nodiscard]] constexpr const StaticErrorInfo *find_error(
    const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    if (domain.errors == nullptr) return nullptr;
    for (std::uint32_t i = 0; i < domain.error_count; ++i) {
        if (domain.errors[i].value == value) return &domain.errors[i];
    }
    return nullptr;
}

[[nodiscard]] constexpr ErrorCode make_error_code(const StaticDomainDescriptor &domain, ErrorValue value) noexcept {
    return make_error_code(domain.descriptor.domain, value);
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

}   // namespace skl::epcd

// One table entry. The message is an untranslated English fallback; the
// identifier is diagnostic spelling, never a comparison key.
#define EPCD_STATIC_ERROR_ENUM_ENTRY(identifier, value, message, condition) \
    identifier = static_cast<::skl::epcd::ErrorValue>(value),

#define EPCD_STATIC_ERROR_INFO_ENTRY(identifier, value, message, condition) \
    {static_cast<::skl::epcd::ErrorValue>(value), #identifier, message, condition},

#define EPCD_DEFINE_STATIC_DOMAIN(Type, domain_id, domain_name, list)                                              \
    enum class Type : ::skl::epcd::ErrorValue {                                                                    \
        list(EPCD_STATIC_ERROR_ENUM_ENTRY)                                                                         \
    };                                                                                                             \
                                                                                                                   \
    [[maybe_unused]] inline constexpr ::skl::epcd::StaticErrorInfo Type##_errors[] = {                             \
        list(EPCD_STATIC_ERROR_INFO_ENTRY)};                                                                       \
                                                                                                                   \
    [[maybe_unused]] inline constexpr ::skl::epcd::StaticDomainDescriptor Type##_domain{                           \
        ::skl::epcd::DomainDescriptor{domain_id, 0, ::skl::epcd::domain_descriptor_version, 0}, \
        domain_name, \
        Type##_errors, static_cast<std::uint32_t>(sizeof(Type##_errors) / sizeof(Type##_errors[0])) \
    };          \
                                                                                                                   \
    [[nodiscard]] [[maybe_unused]] constexpr ::skl::epcd::ErrorCode make_error_code(Type value) noexcept {         \
        return ::skl::epcd::make_error_code(                                                                       \
            Type##_domain.descriptor.domain, static_cast<::skl::epcd::ErrorValue>(value));                         \
    }                                                                                                              \
                                                                                                                   \
    [[nodiscard]] [[maybe_unused]] constexpr ::skl::epcd::ErrorCondition default_condition(Type value) noexcept {  \
        return ::skl::epcd::default_condition(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));         \
    }                                                                                                              \
                                                                                                                   \
    [[nodiscard]] [[maybe_unused]] constexpr const char *message(Type value) noexcept {                            \
        return ::skl::epcd::message(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                   \
    }                                                                                                              \
                                                                                                                   \
    [[nodiscard]] [[maybe_unused]] constexpr const char *to_string(Type value) noexcept {                          \
        return ::skl::epcd::to_string(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                 \
    }                                                                                                              \
                                                                                                                   \
    [[nodiscard]] [[maybe_unused]] constexpr const ::skl::epcd::StaticErrorInfo *find_error(Type value) noexcept { \
        return ::skl::epcd::find_error(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                \
    }

#endif   // SKL_EPCD_CORE_STATIC_DOMAIN_H
