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
#ifndef SKL_EPCD_PROVIDER_STATIC_CATEGORY_H
#define SKL_EPCD_PROVIDER_STATIC_CATEGORY_H

#include "SKL/EPCD/Core/StaticDomain.h"
#include "SKL/EPCD/Provider/ErrorCategory.h"

// Adapts an X-macro static domain to the provider ABI. The adapter is a single
// shared vtable; each StaticCategory carries only a pointer to its immutable
// domain table, so no allocation or per-instance function table is required.

namespace skl::epcd {

namespace detail {

[[nodiscard]] inline const StaticDomainDescriptor *static_domain(const void *self) noexcept {
    return static_cast<const StaticDomainDescriptor *>(self);
}

inline void static_category_descriptor(const void *self, DomainDescriptor *out) noexcept {
    if (out == nullptr) return;
    const StaticDomainDescriptor *domain = static_domain(self);
    *out = domain != nullptr ? domain->descriptor : DomainDescriptor{};
}

inline std::uint32_t static_category_name(const void *self, char *buffer, std::uint32_t capacity) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    return write_text(domain != nullptr ? domain->name : nullptr, buffer, capacity);
}

inline std::uint32_t static_category_message(
    const void *self, ErrorValue value, char *buffer, std::uint32_t capacity) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    return write_text(domain != nullptr ? message(*domain, value) : nullptr, buffer, capacity);
}

inline bool static_category_default_condition(
    const void *self, ErrorValue value, DomainId *condition_domain, ErrorValue *condition_value) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    if (domain == nullptr) return false;

    const StaticErrorInfo *info = find_error(*domain, value);
    if (info == nullptr) return false;

    const ErrorCondition condition = make_condition(info->condition);
    if (condition_domain != nullptr) *condition_domain = condition.domain;
    if (condition_value != nullptr) *condition_value = condition.value;
    return true;
}

inline bool static_category_equivalent(
    const void *self, ErrorValue value, DomainId condition_domain, ErrorValue condition_value) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    if (domain == nullptr) return false;

    const StaticErrorInfo *info = find_error(*domain, value);
    if (info == nullptr) return false;
    return make_condition(info->condition) == ErrorCondition{condition_domain, condition_value};
}

}   // namespace detail

inline constexpr ErrorCategoryVTable static_category_vtable{
    sizeof(ErrorCategoryVTable),
    error_category_provider_version,
    &detail::static_category_descriptor,
    &detail::static_category_name,
    &detail::static_category_message,
    &detail::static_category_default_condition,
    &detail::static_category_equivalent,
};

class StaticCategory final {
public:
    // The descriptor must have static storage duration: the provider keeps a
    // pointer to it and never copies the table.
    explicit constexpr StaticCategory(const StaticDomainDescriptor &domain) noexcept
        : _domain(&domain) {}

    [[nodiscard]] constexpr ErrorCategoryProvider provider() const noexcept {
        return ErrorCategoryProvider{&static_category_vtable, _domain};
    }

    [[nodiscard]] ErrorCategoryRef ref() const noexcept { return ErrorCategoryRef{provider()}; }

private:
    const StaticDomainDescriptor *_domain;
};

}   // namespace skl::epcd

#endif   // SKL_EPCD_PROVIDER_STATIC_CATEGORY_H
