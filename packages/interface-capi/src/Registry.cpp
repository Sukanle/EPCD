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

#include <new>

#include <SKL/EPCD/CABI/Allocator.h>
#include <SKL/EPCD/CABI/Registry.h>

import std.compat;
import skl.abix.interface;

namespace {

namespace poly = ::skl::abix::poly;

constexpr uint64_t domain_owner_mask = 0XF000000000000000ULL;
constexpr unsigned domain_owner_shift = 60;
constexpr uint64_t owner_skl = 1;
constexpr uint64_t owner_usr = 2;

bool allocatable_domain(uint64_t id) noexcept {
    if (id == 0) return false;
    const uint64_t owner = (id & domain_owner_mask) >> domain_owner_shift;
    return owner == owner_skl || owner == owner_usr;
}

struct Entry final {
    bool used = false;
    epcd_category_ref ref{};
    uint64_t instance_id = 0;
    poly::ModuleControl *module = nullptr;
    poly::ModuleInstanceId module_instance = poly::INVALID_MODULE_INSTANCE;
};

}   // namespace

struct epcd_registry {
    explicit epcd_registry(uint32_t requested)
        : capacity(requested == 0 ? 1 : requested) {}

    std::mutex mutex;
    uint32_t capacity = 0;
    uint32_t count = 0;
    uint64_t next_instance_id = 0;
    Entry *entries = nullptr;
};

struct epcd_category_handle {
    epcd_category_ref ref{};
    poly::ModuleLease lease{};
    uint64_t instance_id = 0;
    poly::ModuleInstanceId module_instance = poly::INVALID_MODULE_INSTANCE;
    bool persistent = false;
};

namespace {

Entry *find_entry(epcd_registry &registry, epcd_domain_id domain) noexcept {
    for (uint32_t i = 0; i < registry.capacity; ++i) {
        Entry &entry = registry.entries[i];
        if (entry.used && entry.ref.descriptor.domain == domain) return &entry;
    }
    return nullptr;
}

uint64_t next_instance(epcd_registry &registry) noexcept {
    ++registry.next_instance_id;
    if (registry.next_instance_id == 0) ++registry.next_instance_id;
    return registry.next_instance_id;
}

void clear_entry(Entry &entry) noexcept {
    entry.used = false;
    entry.ref = epcd_category_ref{};
    entry.instance_id = 0;
    entry.module = nullptr;
    entry.module_instance = poly::INVALID_MODULE_INSTANCE;
}

bool handle_valid(const epcd_category_handle *handle) noexcept {
    return handle != nullptr && handle->ref.valid != 0 && (handle->persistent || handle->lease.valid());
}

}   // namespace

extern "C" {

epcd_registry *epcd_registry_create(uint32_t capacity) {
    auto *registry = static_cast<epcd_registry *>(epcd_allocator_alloc(sizeof(epcd_registry), alignof(epcd_registry)));
    if (registry == nullptr) return nullptr;
    new (registry) epcd_registry(capacity);

    registry->entries = static_cast<Entry *>(epcd_allocator_alloc(sizeof(Entry) * registry->capacity, alignof(Entry)));
    if (registry->entries == nullptr) {
        registry->~epcd_registry();
        epcd_allocator_free(registry);
        return nullptr;
    }
    for (uint32_t i = 0; i < registry->capacity; ++i)
        new (&registry->entries[i]) Entry{};
    return registry;
}

void epcd_registry_destroy(epcd_registry *registry) {
    if (registry == nullptr) return;
    for (uint32_t i = 0; i < registry->capacity; ++i)
        registry->entries[i].~Entry();
    epcd_allocator_free(registry->entries);
    registry->~epcd_registry();
    epcd_allocator_free(registry);
}

epcd_category_status epcd_registry_add(epcd_registry *registry, const epcd_category_registration *registration) {
    if (registry == nullptr || registration == nullptr) return EPCD_CATEGORY_INVALID_REGISTRATION;

    auto *control = static_cast<poly::ModuleControl *>(registration->module);

    poly::ModuleLease guard;
    if (control != nullptr) {
        if (control->id == poly::INVALID_MODULE_INSTANCE) return EPCD_CATEGORY_INVALID_REGISTRATION;
        guard = poly::acquire_lease(*control);
        if (!guard.valid()) return EPCD_CATEGORY_UNAVAILABLE;
    }

    epcd_category_ref ref{};
    if (!epcd_category_ref_bind(&ref, registration->provider)) return EPCD_CATEGORY_INVALID_REGISTRATION;
    if (control != nullptr && !allocatable_domain(ref.descriptor.domain)) return EPCD_CATEGORY_INVALID_REGISTRATION;
    if (control != nullptr && poly::module_state(*control) != poly::ModuleState::ACTIVE)
        return EPCD_CATEGORY_UNAVAILABLE;

    std::lock_guard<std::mutex> lock(registry->mutex);
    if (find_entry(*registry, ref.descriptor.domain) != nullptr) return EPCD_CATEGORY_DUPLICATE_DOMAIN;
    if (registry->count >= registry->capacity) return EPCD_CATEGORY_CAPACITY_EXCEEDED;

    for (uint32_t i = 0; i < registry->capacity; ++i) {
        Entry &entry = registry->entries[i];
        if (entry.used) continue;
        entry.used = true;
        entry.ref = ref;
        entry.instance_id = next_instance(*registry);
        entry.module = control;
        entry.module_instance = control != nullptr ? control->id : poly::INVALID_MODULE_INSTANCE;
        ++registry->count;
        return EPCD_CATEGORY_OK;
    }
    return EPCD_CATEGORY_CAPACITY_EXCEEDED;
}

epcd_category_status epcd_registry_add_static(epcd_registry *registry, const epcd_static_domain_descriptor *domain) {
    if (registry == nullptr || domain == nullptr) return EPCD_CATEGORY_INVALID_REGISTRATION;

    epcd_error_category_provider provider{};
    if (!epcd_static_category_provider(domain, &provider)) return EPCD_CATEGORY_INVALID_REGISTRATION;

    const epcd_category_registration registration{provider, nullptr};
    return epcd_registry_add(registry, &registration);
}

epcd_category_status epcd_registry_remove(epcd_registry *registry, epcd_domain_id domain, uint64_t instance_id) {
    if (registry == nullptr) return EPCD_CATEGORY_NOT_FOUND;

    std::lock_guard<std::mutex> lock(registry->mutex);
    Entry *entry = find_entry(*registry, domain);
    if (entry == nullptr) return EPCD_CATEGORY_NOT_FOUND;
    if (instance_id != 0 && entry->instance_id != instance_id) return EPCD_CATEGORY_NOT_FOUND;

    clear_entry(*entry);
    if (registry->count > 0) --registry->count;
    return EPCD_CATEGORY_OK;
}

uint64_t epcd_registry_remove_module(epcd_registry *registry, uint64_t module_instance) {
    if (registry == nullptr || module_instance == poly::INVALID_MODULE_INSTANCE) return 0;

    std::lock_guard<std::mutex> lock(registry->mutex);
    uint64_t removed = 0;
    for (uint32_t i = 0; i < registry->capacity; ++i) {
        Entry &entry = registry->entries[i];
        if (!entry.used || entry.module_instance != module_instance) continue;
        clear_entry(entry);
        if (registry->count > 0) --registry->count;
        ++removed;
    }
    return removed;
}

epcd_category_status epcd_registry_acquire(epcd_registry *registry, epcd_domain_id domain, epcd_category_handle **out) {
    if (out == nullptr) return EPCD_CATEGORY_INVALID_REGISTRATION;
    *out = nullptr;
    if (registry == nullptr) return EPCD_CATEGORY_NOT_FOUND;

    epcd_category_ref ref{};
    poly::ModuleControl *control = nullptr;
    poly::ModuleInstanceId module_instance = poly::INVALID_MODULE_INSTANCE;
    uint64_t instance_id = 0;

    {
        std::lock_guard<std::mutex> lock(registry->mutex);
        Entry *entry = find_entry(*registry, domain);
        if (entry == nullptr) return EPCD_CATEGORY_NOT_FOUND;
        ref = entry->ref;
        control = entry->module;
        module_instance = entry->module_instance;
        instance_id = entry->instance_id;
    }

    poly::ModuleLease lease;
    if (control != nullptr) {
        lease = poly::acquire_lease(*control);
        if (!lease.valid()) return EPCD_CATEGORY_UNAVAILABLE;
    }

    auto *storage = epcd_allocator_alloc(sizeof(epcd_category_handle), alignof(epcd_category_handle));
    if (storage == nullptr) return EPCD_CATEGORY_UNAVAILABLE;
    auto *handle =
        new (storage) epcd_category_handle{ref, std::move(lease), instance_id, module_instance, control == nullptr};
    *out = handle;
    return EPCD_CATEGORY_OK;
}

uint32_t epcd_registry_describe(epcd_registry *registry, epcd_error error, char *buffer, uint32_t capacity) {
    epcd_category_handle *handle = nullptr;
    if (epcd_registry_acquire(registry, error.domain, &handle) == EPCD_CATEGORY_OK && handle != nullptr) {
        const uint32_t written = epcd_category_handle_describe(handle, error, buffer, capacity);
        epcd_category_handle_release(handle);
        if (written != 0) return written;
    }
    return epcd_format_error_code(error, buffer, capacity);
}

int epcd_registry_contains(const epcd_registry *registry, epcd_domain_id domain) {
    if (registry == nullptr) return 0;
    auto *self = const_cast<epcd_registry *>(registry);
    std::lock_guard<std::mutex> lock(self->mutex);
    return find_entry(*self, domain) != nullptr;
}

uint64_t epcd_registry_size(const epcd_registry *registry) {
    if (registry == nullptr) return 0;
    auto *self = const_cast<epcd_registry *>(registry);
    std::lock_guard<std::mutex> lock(self->mutex);
    return self->count;
}

void epcd_category_handle_release(epcd_category_handle *handle) {
    if (handle == nullptr) return;
    handle->~epcd_category_handle();
    epcd_allocator_free(handle);
}

int epcd_category_handle_valid(const epcd_category_handle *handle) { return handle_valid(handle) ? 1 : 0; }

void epcd_category_handle_ref(const epcd_category_handle *handle, epcd_category_ref *out) {
    if (out == nullptr) return;
    *out = handle != nullptr ? handle->ref : epcd_category_ref{};
}

uint64_t epcd_category_handle_instance_id(const epcd_category_handle *handle) {
    return handle != nullptr ? handle->instance_id : 0;
}

uint64_t epcd_category_handle_module_instance_id(const epcd_category_handle *handle) {
    return handle != nullptr ? handle->module_instance : poly::INVALID_MODULE_INSTANCE;
}

uint32_t epcd_category_handle_message(
    const epcd_category_handle *handle, epcd_error_value value, char *buffer, uint32_t capacity) {
    if (!handle_valid(handle)) return 0;
    return epcd_category_ref_message(&handle->ref, value, buffer, capacity);
}

uint32_t epcd_category_handle_describe(
    const epcd_category_handle *handle, epcd_error error, char *buffer, uint32_t capacity) {
    if (!handle_valid(handle)) return 0;
    return epcd_category_ref_describe(&handle->ref, error, buffer, capacity);
}

int epcd_category_handle_default_condition(const epcd_category_handle *handle, epcd_error_value value,
    epcd_domain_id *condition_domain, epcd_error_value *condition_value) {
    if (!handle_valid(handle)) {
        if (condition_domain != nullptr) *condition_domain = EPCD_DOMAIN_CONDITION;
        if (condition_value != nullptr) *condition_value = EPCD_CONDITION_unknown;
        return 0;
    }
    return epcd_category_ref_default_condition(&handle->ref, value, condition_domain, condition_value);
}

int epcd_category_handle_equivalent(
    const epcd_category_handle *handle, epcd_error_value value, epcd_error_condition condition) {
    if (!handle_valid(handle)) return 0;
    return epcd_category_ref_equivalent(&handle->ref, value, condition);
}

}   // extern "C"
