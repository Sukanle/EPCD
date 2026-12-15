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

#include <SKL/EPCD/CABI/Registry.h>

module skl.epcd.interface;

import std.compat;

namespace skl::epcd::iface {

CategoryHandle::CategoryHandle(epcd_category_handle *handle) noexcept
    : _handle(handle) {
    if (_handle != nullptr) {
        epcd_category_ref cref{};
        epcd_category_handle_ref(_handle, &cref);
        const ErrorCategoryProvider provider{
            reinterpret_cast<const ErrorCategoryVTable *>(cref.provider.vtable), cref.provider.self};
        (void)_ref.bind(provider);
    }
}

CategoryHandle::~CategoryHandle() {
    if (_handle != nullptr) epcd_category_handle_release(_handle);
}

CategoryHandle::CategoryHandle(CategoryHandle &&other) noexcept
    : _handle(other._handle)
    , _ref(other._ref) {
    other._handle = nullptr;
    other._ref = ErrorCategoryRef{};
}

CategoryHandle &CategoryHandle::operator=(CategoryHandle &&other) noexcept {
    if (this != &other) {
        if (_handle != nullptr) epcd_category_handle_release(_handle);
        _handle = other._handle;
        _ref = other._ref;
        other._handle = nullptr;
        other._ref = ErrorCategoryRef{};
    }
    return *this;
}

bool CategoryHandle::valid() const noexcept { return _handle != nullptr && epcd_category_handle_valid(_handle) != 0; }

uint64_t CategoryHandle::instance_id() const noexcept {
    return _handle != nullptr ? epcd_category_handle_instance_id(_handle) : 0;
}

skl::abix::poly::ModuleInstanceId CategoryHandle::module_instance_id() const noexcept {
    return _handle != nullptr ? epcd_category_handle_module_instance_id(_handle)
                              : skl::abix::poly::INVALID_MODULE_INSTANCE;
}

uint32_t CategoryHandle::message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept {
    return _handle != nullptr ? epcd_category_handle_message(_handle, value, buffer, capacity) : 0;
}

uint32_t CategoryHandle::describe(Error error, char *buffer, uint32_t capacity) const noexcept {
    return _handle != nullptr
             ? epcd_category_handle_describe(_handle, epcd_error{error.domain, error.value}, buffer, capacity)
             : 0;
}

ErrorCondition CategoryHandle::default_condition(ErrorValue value) const noexcept {
    DomainId condition_domain = invalid_domain;
    ErrorValue condition_value = 0;
    (void)epcd_category_handle_default_condition(_handle, value, &condition_domain, &condition_value);
    return ErrorCondition{condition_domain, condition_value};
}

bool CategoryHandle::equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
    return _handle != nullptr
        && epcd_category_handle_equivalent(_handle, value, epcd_error_condition{condition.domain, condition.value})
               != 0;
}

uint32_t format_error_code(Error error, char *buffer, uint32_t capacity) noexcept {
    return epcd_format_error_code(epcd_error{error.domain, error.value}, buffer, capacity);
}

}   // namespace skl::epcd::iface
