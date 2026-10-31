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
#include "SKL/EPCD/Provider/ErrorCategory.h"

#include <string.h>
#include <limits>

namespace skl::epcd {

uint32_t write_text(const char *text, char *buffer, uint32_t capacity) noexcept {
    if (text == nullptr) text = "";

    const size_t length = strlen(text);
    const uint32_t required = length > std::numeric_limits<uint32_t>::max()
                                     ? std::numeric_limits<uint32_t>::max()
                                     : static_cast<uint32_t>(length);

    if (buffer != nullptr && capacity > 0) {
        const size_t writable =
            length < static_cast<size_t>(capacity - 1) ? length : static_cast<size_t>(capacity - 1);
        if (writable > 0) memcpy(buffer, text, writable);
        buffer[writable] = '\0';
    }
    return required;
}

ErrorCategoryRef::ErrorCategoryRef(const ErrorCategoryProvider &provider) noexcept { (void)bind(provider); }

bool ErrorCategoryRef::bind(const ErrorCategoryProvider &provider) noexcept {
    _provider = {};
    _descriptor = {};
    _valid = false;

    const ErrorCategoryVTable *vtable = provider.vtable;
    if (vtable == nullptr || provider.self == nullptr) return false;
    if (vtable->size < sizeof(ErrorCategoryVTable) || vtable->version != error_category_provider_version) return false;
    if (vtable->descriptor == nullptr
        || vtable->name == nullptr
        || vtable->message == nullptr
        || vtable->default_condition == nullptr
        || vtable->equivalent == nullptr)
        return false;

    DomainDescriptor descriptor{};
    vtable->descriptor(provider.self, &descriptor);
    if (!descriptor.is_valid()) return false;

    _provider = provider;
    _descriptor = descriptor;
    _valid = true;
    return true;
}

uint32_t ErrorCategoryRef::name(char *buffer, uint32_t capacity) const noexcept {
    if (!_valid) return 0;
    return _provider.vtable->name(_provider.self, buffer, capacity);
}

uint32_t ErrorCategoryRef::message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept {
    if (!_valid) return 0;
    return _provider.vtable->message(_provider.self, value, buffer, capacity);
}

ErrorCondition ErrorCategoryRef::default_condition(ErrorValue value) const noexcept {
    if (!_valid) return make_condition(GenericCondition::unknown);

    DomainId condition_domain = invalid_domain;
    ErrorValue condition_value = 0;
    if (!_provider.vtable->default_condition(_provider.self, value, &condition_domain, &condition_value))
        return make_condition(GenericCondition::unknown);
    return ErrorCondition{condition_domain, condition_value};
}

bool ErrorCategoryRef::equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
    if (!_valid) return false;
    return _provider.vtable->equivalent(_provider.self, value, condition.domain, condition.value);
}

uint32_t ErrorCategoryRef::describe(ErrorCode code, char *buffer, uint32_t capacity) const noexcept {
    if (!_valid || code.ok() || code.domain != _descriptor.domain) return 0;
    return message(code.value, buffer, capacity);
}

}   // namespace skl::epcd
