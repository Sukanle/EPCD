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

#include <SKL/EPCD/CABI/Category.h>

module skl.epcd;

import std.compat;

namespace skl::epcd {

uint32_t write_text(const char *text, char *buffer, uint32_t capacity) noexcept {
    return epcd_write_text(text, buffer, capacity);
}

ErrorCategoryRef::ErrorCategoryRef(const ErrorCategoryProvider &provider) noexcept { (void)bind(provider); }

bool ErrorCategoryRef::bind(const ErrorCategoryProvider &provider) noexcept {
    _ref = epcd_category_ref{};
    _descriptor = DomainDescriptor{};

    epcd_error_category_provider cprovider{};
    cprovider.vtable = reinterpret_cast<const epcd_error_category_vtable *>(provider.vtable);
    cprovider.self = provider.self;
    if (!epcd_category_ref_bind(&_ref, cprovider)) return false;

    epcd_domain_descriptor descriptor{};
    epcd_category_ref_descriptor(&_ref, &descriptor);
    _descriptor = DomainDescriptor{descriptor.domain, descriptor.interface_hash, descriptor.version, descriptor.flags};
    return true;
}

uint32_t ErrorCategoryRef::name(char *buffer, uint32_t capacity) const noexcept {
    return epcd_category_ref_name(&_ref, buffer, capacity);
}

uint32_t ErrorCategoryRef::message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept {
    return epcd_category_ref_message(&_ref, value, buffer, capacity);
}

ErrorCondition ErrorCategoryRef::default_condition(ErrorValue value) const noexcept {
    DomainId condition_domain = invalid_domain;
    ErrorValue condition_value = 0;
    (void)epcd_category_ref_default_condition(&_ref, value, &condition_domain, &condition_value);
    return ErrorCondition{condition_domain, condition_value};
}

bool ErrorCategoryRef::equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
    return epcd_category_ref_equivalent(&_ref, value, epcd_error_condition{condition.domain, condition.value}) != 0;
}

uint32_t ErrorCategoryRef::describe(Error error, char *buffer, uint32_t capacity) const noexcept {
    return epcd_category_ref_describe(&_ref, epcd_error{error.domain, error.value}, buffer, capacity);
}

}   // namespace skl::epcd
