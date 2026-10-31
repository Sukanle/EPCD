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
#ifndef SKL_EPCD_INTERFACE_CATEGORY_REGISTRY_H
#define SKL_EPCD_INTERFACE_CATEGORY_REGISTRY_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <utility>

#include "SKL/ABIX/Interface/Lease.h"
#include "SKL/EPCD/Interface/ErrorCategory.h"
#include "SKL/EPCD/Core/StaticDomain.h"
#include "SKL/EPCD/Provider/StaticCategory.h"

// Domain -> provider registry for dynamic error categories.
//
// The lifecycle rule is deliberately narrow: an error domain belongs to exactly
// one DLL instance, and errors are not hot-updated. A domain has at most one
// active registration; replacing a provider means unloading the whole DLL,
// loading the new one and registering the domain again. There is no
// provider-level replace operation.
//
// A dynamically bound CategoryHandle holds an ABIX ModuleLease, so the module
// cannot be unmapped while a call is in flight. The registry itself never calls
// dlclose/FreeLibrary and never waits for leases; that is the module loader's
// job through ABIX's begin_unload/wait_for_idle protocol.
//
// Lifetime: a non-null ModuleControl, the provider vtable and its self handle
// must outlive every registration and every CategoryHandle for that module. The
// loader must keep the ModuleControl alive until ABIX reports idle; EPCD does not
// own it.

namespace skl::epcd::iface {

enum class CategoryStatus : std::uint32_t {
    ok = 0,
    duplicate_domain = 1,
    not_found = 2,
    invalid_registration = 3,
    interface_mismatch = 4,
    unavailable = 5,   // module draining/unloaded, or no lease available
    capacity_exceeded = 6,
    busy = 7,   // reserved for a caller-coordinated unload/drain
};

static_assert(static_cast<std::uint32_t>(CategoryStatus::ok) == 0);
static_assert(static_cast<std::uint32_t>(CategoryStatus::busy) == 7);

[[nodiscard]] constexpr const char *to_string(CategoryStatus status) noexcept {
    switch (status) {
        case CategoryStatus::ok:                   return "ok";
        case CategoryStatus::duplicate_domain:     return "duplicate_domain";
        case CategoryStatus::not_found:            return "not_found";
        case CategoryStatus::invalid_registration: return "invalid_registration";
        case CategoryStatus::interface_mismatch:   return "interface_mismatch";
        case CategoryStatus::unavailable:          return "unavailable";
        case CategoryStatus::capacity_exceeded:    return "capacity_exceeded";
        case CategoryStatus::busy:                 return "busy";
    }
    return "unknown";
}

struct CategoryRegistration final {
    ErrorCategoryProvider provider{};
    skl::abix::poly::ModuleControl *module{};   // nullptr = process lifetime
    skl::abix::poly::InterfaceId interface_id = ErrorCategoryTraits::id;
    std::uint32_t interface_version = ErrorCategoryTraits::version;
};

// `module` is borrowed: the loader must keep it alive until the module is idle.
// `provider.self` and `provider.vtable` are likewise borrowed from the module (or
// have process lifetime when `module == nullptr`).

template<std::size_t Capacity>
class CategoryRegistry;

// Owning binding to a live provider. Dynamic handles hold a ModuleLease; static
// handles are process-lifetime and hold no lease. Copy is disabled so a lease is
// released exactly once.
class CategoryHandle final {
public:
    CategoryHandle() noexcept = default;

    CategoryHandle(const CategoryHandle &) = delete;
    CategoryHandle &operator=(const CategoryHandle &) = delete;

    CategoryHandle(CategoryHandle &&other) noexcept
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

    CategoryHandle &operator=(CategoryHandle &&other) noexcept {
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

    ~CategoryHandle() = default;

    [[nodiscard]] bool valid() const noexcept { return _ref.valid() && (_persistent || _lease.valid()); }

    [[nodiscard]] const ErrorCategoryRef &ref() const noexcept { return _ref; }
    // Do not store ref()/descriptor() beyond this handle's lifetime: they point
    // at the provider and the lease is what keeps the module mapped.
    [[nodiscard]] const DomainDescriptor &descriptor() const noexcept { return _ref.descriptor(); }
    [[nodiscard]] DomainId domain_id() const noexcept { return _ref.domain_id(); }
    [[nodiscard]] std::uint64_t instance_id() const noexcept { return _instance_id; }
    [[nodiscard]] skl::abix::poly::ModuleInstanceId module_instance_id() const noexcept { return _module_instance; }

    [[nodiscard]] std::uint32_t message(ErrorValue value, char *buffer, std::uint32_t capacity) const noexcept {
        return valid() ? _ref.message(value, buffer, capacity) : 0;
    }

    [[nodiscard]] std::uint32_t describe(ErrorCode code, char *buffer, std::uint32_t capacity) const noexcept {
        return valid() ? _ref.describe(code, buffer, capacity) : 0;
    }

    [[nodiscard]] ErrorCondition default_condition(ErrorValue value) const noexcept {
        return valid() ? _ref.default_condition(value) : make_condition(GenericCondition::unknown);
    }

    [[nodiscard]] bool equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
        return valid() && _ref.equivalent(value, condition);
    }

private:
    template<std::size_t>
    friend class CategoryRegistry;

    CategoryHandle(ErrorCategoryRef ref, skl::abix::poly::ModuleLease lease, std::uint64_t instance_id,
        skl::abix::poly::ModuleInstanceId module_instance, bool persistent) noexcept
        : _ref(ref)
        , _lease(std::move(lease))
        , _instance_id(instance_id)
        , _module_instance(module_instance)
        , _persistent(persistent) {}

    ErrorCategoryRef _ref{};
    skl::abix::poly::ModuleLease _lease{};
    std::uint64_t _instance_id = 0;
    skl::abix::poly::ModuleInstanceId _module_instance = skl::abix::poly::invalid_module_instance;
    bool _persistent = false;
};

// Fills a buffer with a stable diagnostic string when no provider is available.
// The return value follows write_text(): required bytes excluding the NUL.
[[nodiscard]] inline std::uint32_t format_error_code(ErrorCode code, char *buffer, std::uint32_t capacity) noexcept {
    const std::uint32_t limit = buffer != nullptr ? capacity : 0;
    const int written = std::snprintf(buffer, limit, "domain 0x%016llx code %d",
        static_cast<unsigned long long>(code.domain), static_cast<int>(code.value));
    if (written < 0) {
        if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
        return 0;
    }
    return static_cast<std::uint32_t>(written);
}

template<std::size_t Capacity = 64>
class CategoryRegistry final {
public:
    static constexpr std::size_t capacity = Capacity;

    CategoryRegistry() = default;
    CategoryRegistry(const CategoryRegistry &) = delete;
    CategoryRegistry &operator=(const CategoryRegistry &) = delete;

    // A duplicate domain is always an error. There is no replace parameter:
    // replacing an error provider is a whole-DLL operation.
    CategoryStatus add(const CategoryRegistration &registration) noexcept {
        if (registration.interface_id != ErrorCategoryTraits::id
            || registration.interface_version != ErrorCategoryTraits::version)
            return CategoryStatus::interface_mismatch;
        if (registration.module != nullptr && registration.module->id == skl::abix::poly::invalid_module_instance)
            return CategoryStatus::invalid_registration;

        // Keep the module mapped while we query the provider descriptor. This
        // guard is released before the entry is published; future calls take
        // their own lease.
        skl::abix::poly::ModuleLease guard;
        if (registration.module != nullptr) {
            guard = skl::abix::poly::acquire_lease(*registration.module);
            if (!guard.valid()) return CategoryStatus::unavailable;
        }

        ErrorCategoryRef ref{registration.provider};
        if (!ref.valid()) return CategoryStatus::invalid_registration;
        const DomainDescriptor descriptor = ref.descriptor();
        if (!is_epcd_domain(descriptor.domain)
            && !is_skl_party_domain(descriptor.domain)
            && !is_usr_party_domain(descriptor.domain))
            return CategoryStatus::invalid_registration;
        if (registration.module != nullptr && !is_allocatable_domain(descriptor.domain))
            return CategoryStatus::invalid_registration;
        if (registration.module != nullptr
            && skl::abix::poly::module_state(*registration.module) != skl::abix::poly::ModuleState::active)
            return CategoryStatus::unavailable;

        std::lock_guard<std::mutex> lock(_mutex);
        if (find_entry(descriptor.domain) != nullptr) return CategoryStatus::duplicate_domain;
        if (_count >= Capacity) return CategoryStatus::capacity_exceeded;

        Entry &entry = free_entry();
        entry.used = true;
        entry.ref = ref;
        entry.instance_id = next_instance_id();
        entry.module = registration.module;
        entry.module_instance =
            registration.module != nullptr ? registration.module->id : skl::abix::poly::invalid_module_instance;
        entry.interface_id = registration.interface_id;
        entry.interface_version = registration.interface_version;
        ++_count;
        return CategoryStatus::ok;
    }

    // A static table has process lifetime and never pins a module.
    CategoryStatus add_static(const StaticDomainDescriptor &domain) noexcept {
        const StaticCategory category{domain};
        return add(CategoryRegistration{category.provider(), nullptr});
    }

    // Stops future lookups. Existing handles continue to hold their lease and
    // keep working; module drain is handled by ABIX, not by this call.
    CategoryStatus remove(DomainId domain, std::uint64_t instance_id = 0) noexcept {
        std::lock_guard<std::mutex> lock(_mutex);
        Entry *entry = find_entry(domain);
        if (entry == nullptr) return CategoryStatus::not_found;
        if (instance_id != 0 && entry->instance_id != instance_id) return CategoryStatus::not_found;

        clear_entry(*entry);
        --_count;
        return CategoryStatus::ok;
    }

    // Removes every domain registered by one module instance. Returns the number
    // of registrations removed.
    std::size_t remove_module(skl::abix::poly::ModuleInstanceId module_instance) noexcept {
        if (module_instance == skl::abix::poly::invalid_module_instance) return 0;

        std::lock_guard<std::mutex> lock(_mutex);
        std::size_t removed = 0;
        for (Entry &entry : _entries) {
            if (!entry.used || entry.module_instance != module_instance) continue;
            clear_entry(entry);
            --_count;
            ++removed;
        }
        return removed;
    }

    // Looks up a domain and acquires a lease for the provider's module. The
    // registry lock is released before the lease is acquired, so ABIX's pin hook
    // can never run under our lock.
    CategoryStatus acquire(DomainId domain, CategoryHandle &out) const noexcept {
        ErrorCategoryRef ref{};
        skl::abix::poly::ModuleControl *module = nullptr;
        skl::abix::poly::ModuleInstanceId module_instance = skl::abix::poly::invalid_module_instance;
        std::uint64_t instance_id = 0;

        {
            std::lock_guard<std::mutex> lock(_mutex);
            const Entry *entry = find_entry(domain);
            if (entry == nullptr) return CategoryStatus::not_found;
            ref = entry->ref;
            module = entry->module;
            module_instance = entry->module_instance;
            instance_id = entry->instance_id;
        }

        skl::abix::poly::ModuleLease lease;
        if (module != nullptr) {
            lease = skl::abix::poly::acquire_lease(*module);
            if (!lease.valid()) return CategoryStatus::unavailable;
        }

        out = CategoryHandle(ref, std::move(lease), instance_id, module_instance, module == nullptr);
        return CategoryStatus::ok;
    }

    // One-shot description. It never leaves a lease pinned beyond this call and
    // falls back to a stable numeric format when the domain is unavailable or
    // the provider has no message for the code.
    [[nodiscard]] std::uint32_t describe(ErrorCode code, char *buffer, std::uint32_t capacity) const noexcept {
        if (code.ok()) {
            if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
            return 0;
        }

        CategoryHandle handle;
        if (acquire(code.domain, handle) == CategoryStatus::ok) {
            const std::uint32_t written = handle.describe(code, buffer, capacity);
            if (written != 0) return written;
        }
        return format_error_code(code, buffer, capacity);
    }

    [[nodiscard]] bool contains(DomainId domain) const noexcept {
        std::lock_guard<std::mutex> lock(_mutex);
        return find_entry(domain) != nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        std::lock_guard<std::mutex> lock(_mutex);
        return _count;
    }

private:
    struct Entry final {
        bool used = false;
        ErrorCategoryRef ref{};
        std::uint64_t instance_id = 0;
        skl::abix::poly::ModuleControl *module = nullptr;
        skl::abix::poly::ModuleInstanceId module_instance = skl::abix::poly::invalid_module_instance;
        skl::abix::poly::InterfaceId interface_id{};
        std::uint32_t interface_version = 0;
    };

    Entry &free_entry() noexcept {
        for (Entry &entry : _entries) {
            if (!entry.used) return entry;
        }
        return _entries[0];
    }

    Entry *find_entry(DomainId domain) noexcept {
        for (Entry &entry : _entries) {
            if (entry.used && entry.ref.domain_id() == domain) return &entry;
        }
        return nullptr;
    }

    const Entry *find_entry(DomainId domain) const noexcept {
        for (const Entry &entry : _entries) {
            if (entry.used && entry.ref.domain_id() == domain) return &entry;
        }
        return nullptr;
    }

    void clear_entry(Entry &entry) noexcept {
        entry.used = false;
        entry.ref = ErrorCategoryRef{};
        entry.instance_id = 0;
        entry.module = nullptr;
        entry.module_instance = skl::abix::poly::invalid_module_instance;
        entry.interface_id = {};
        entry.interface_version = 0;
    }

    std::uint64_t next_instance_id() noexcept {
        ++_next_instance_id;
        if (_next_instance_id == 0) ++_next_instance_id;
        return _next_instance_id;
    }

    mutable std::mutex _mutex;
    Entry _entries[Capacity == 0 ? 1 : Capacity]{};
    std::size_t _count = 0;
    std::uint64_t _next_instance_id = 0;
};

}   // namespace skl::epcd::iface

#endif   // SKL_EPCD_INTERFACE_CATEGORY_REGISTRY_H
