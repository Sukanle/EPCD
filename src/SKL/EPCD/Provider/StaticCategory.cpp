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
#include "SKL/EPCD/Provider/StaticCategory.h"

namespace skl::epcd {

namespace {

[[nodiscard]] const StaticDomainDescriptor *static_domain(const void *self) noexcept {
    return static_cast<const StaticDomainDescriptor *>(self);
}

void static_category_descriptor(const void *self, DomainDescriptor *out) noexcept {
    if (out == nullptr) return;
    const StaticDomainDescriptor *domain = static_domain(self);
    *out = domain != nullptr ? domain->descriptor : DomainDescriptor{};
}

uint32_t static_category_name(const void *self, char *buffer, uint32_t capacity) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    return write_text(domain != nullptr ? domain->name : nullptr, buffer, capacity);
}

uint32_t static_category_message(
    const void *self, ErrorValue value, char *buffer, uint32_t capacity) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    return write_text(domain != nullptr ? message(*domain, value) : nullptr, buffer, capacity);
}

bool static_category_default_condition(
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

bool static_category_equivalent(
    const void *self, ErrorValue value, DomainId condition_domain, ErrorValue condition_value) noexcept {
    const StaticDomainDescriptor *domain = static_domain(self);
    if (domain == nullptr) return false;

    const StaticErrorInfo *info = find_error(*domain, value);
    if (info == nullptr) return false;
    return make_condition(info->condition) == ErrorCondition{condition_domain, condition_value};
}

const ErrorCategoryVTable static_category_vtable{
    sizeof(ErrorCategoryVTable),
    error_category_provider_version,
    &static_category_descriptor,
    &static_category_name,
    &static_category_message,
    &static_category_default_condition,
    &static_category_equivalent,
};

}   // namespace

ErrorCategoryProvider StaticCategory::provider() const noexcept {
    return ErrorCategoryProvider{&static_category_vtable, _domain};
}

ErrorCategoryRef StaticCategory::ref() const noexcept { return ErrorCategoryRef{provider()}; }

}   // namespace skl::epcd
