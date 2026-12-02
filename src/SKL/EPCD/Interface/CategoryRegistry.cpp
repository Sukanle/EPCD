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
#include <stdio.h>

#include "SKL/EPCD/Interface/CategoryRegistry.h"

namespace skl::epcd::iface {

CategoryHandle::CategoryHandle(CategoryHandle &&other) noexcept
    : _ref(other._ref)
    , _lease(std::move(other._lease))
    , _instance_id(other._instance_id)
    , _module_instance(other._module_instance)
    , _persistent(other._persistent) {
    other._ref = ErrorCategoryRef{};
    other._instance_id = 0;
    other._module_instance = skl::abix::poly::invalid_module_instance;
    other._persistent = false;
}

CategoryHandle &CategoryHandle::operator=(CategoryHandle &&other) noexcept {
    if (this != &other) {
        _lease = std::move(other._lease);
        _ref = other._ref;
        _instance_id = other._instance_id;
        _module_instance = other._module_instance;
        _persistent = other._persistent;

        other._ref = ErrorCategoryRef{};
        other._instance_id = 0;
        other._module_instance = skl::abix::poly::invalid_module_instance;
        other._persistent = false;
    }
    return *this;
}

bool CategoryHandle::valid() const noexcept { return _ref.valid() && (_persistent || _lease.valid()); }

uint32_t CategoryHandle::message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept {
    return valid() ? _ref.message(value, buffer, capacity) : 0;
}

uint32_t CategoryHandle::describe(Error error, char *buffer, uint32_t capacity) const noexcept {
    return valid() ? _ref.describe(error, buffer, capacity) : 0;
}

ErrorCondition CategoryHandle::default_condition(ErrorValue value) const noexcept {
    return valid() ? _ref.default_condition(value) : make_condition(GenericCondition::unknown);
}

bool CategoryHandle::equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
    return valid() && _ref.equivalent(value, condition);
}

CategoryHandle::CategoryHandle(ErrorCategoryRef ref, skl::abix::poly::ModuleLease lease, uint64_t instance_id,
    skl::abix::poly::ModuleInstanceId module_instance, bool persistent) noexcept
    : _ref(ref)
    , _lease(std::move(lease))
    , _instance_id(instance_id)
    , _module_instance(module_instance)
    , _persistent(persistent) {}

uint32_t format_error_code(Error error, char *buffer, uint32_t capacity) noexcept {
    if (!error.is_valid()) {
        if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
        return 0;
    }

    const uint32_t limit = buffer != nullptr ? capacity : 0;
    const int written = snprintf(buffer, limit, "domain 0x%016llx code %d",
        static_cast<unsigned long long>(error.domain), static_cast<int>(error.value));
    if (written < 0) {
        if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
        return 0;
    }
    return static_cast<uint32_t>(written);
}

}   // namespace skl::epcd::iface
