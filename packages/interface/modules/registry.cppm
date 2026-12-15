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

#include <stdint.h>

#include <SKL/EPCD/CABI/Registry.h>

export module skl.epcd.interface:registry;

import std.compat;
import skl.abix.interface;
import :adapter;
import skl.epcd;

export namespace skl::epcd::iface {

enum class CategoryStatus : uint32_t {
    ok = 0,
    duplicate_domain = 1,
    not_found = 2,
    invalid_registration = 3,
    interface_mismatch = 4,
    unavailable = 5,   // module draining/unloaded, or no lease available
    capacity_exceeded = 6,
    busy = 7,   // reserved for a caller-coordinated unload/drain
};

static_assert(static_cast<uint32_t>(CategoryStatus::ok) == EPCD_CATEGORY_OK);
static_assert(static_cast<uint32_t>(CategoryStatus::duplicate_domain) == EPCD_CATEGORY_DUPLICATE_DOMAIN);
static_assert(static_cast<uint32_t>(CategoryStatus::not_found) == EPCD_CATEGORY_NOT_FOUND);
static_assert(static_cast<uint32_t>(CategoryStatus::invalid_registration) == EPCD_CATEGORY_INVALID_REGISTRATION);
static_assert(static_cast<uint32_t>(CategoryStatus::interface_mismatch) == EPCD_CATEGORY_INTERFACE_MISMATCH);
static_assert(static_cast<uint32_t>(CategoryStatus::unavailable) == EPCD_CATEGORY_UNAVAILABLE);
static_assert(static_cast<uint32_t>(CategoryStatus::capacity_exceeded) == EPCD_CATEGORY_CAPACITY_EXCEEDED);
static_assert(static_cast<uint32_t>(CategoryStatus::busy) == EPCD_CATEGORY_BUSY);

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
    uint32_t interface_version = ErrorCategoryTraits::version;
};

// `module` is borrowed: the loader must keep it alive until the module is idle.
// `provider.self` and `provider.vtable` are likewise borrowed from the module (or
// have process lifetime when `module == nullptr`).

template<size_t Capacity>
class CategoryRegistry;

// Owning binding to a live provider. The stable C ABI owns the lease and the
// handle; this class is a thin C++ wrapper.
class CategoryHandle final {
public:
    CategoryHandle() noexcept = default;

    CategoryHandle(const CategoryHandle &) = delete;
    CategoryHandle &operator=(const CategoryHandle &) = delete;

    CategoryHandle(CategoryHandle &&other) noexcept;
    CategoryHandle &operator=(CategoryHandle &&other) noexcept;

    ~CategoryHandle();

    [[nodiscard]] bool valid() const noexcept;

    [[nodiscard]] const ErrorCategoryRef &ref() const noexcept { return _ref; }
    // Do not store ref()/descriptor() beyond this handle's lifetime: they point
    // at the provider and the lease is what keeps the module mapped.
    [[nodiscard]] const DomainDescriptor &descriptor() const noexcept { return _ref.descriptor(); }
    [[nodiscard]] DomainId domain_id() const noexcept { return _ref.domain_id(); }
    [[nodiscard]] uint64_t instance_id() const noexcept;
    [[nodiscard]] skl::abix::poly::ModuleInstanceId module_instance_id() const noexcept;

    [[nodiscard]] uint32_t message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept;
    [[nodiscard]] uint32_t describe(Error error, char *buffer, uint32_t capacity) const noexcept;
    [[nodiscard]] ErrorCondition default_condition(ErrorValue value) const noexcept;
    [[nodiscard]] bool equivalent(ErrorValue value, ErrorCondition condition) const noexcept;

private:
    template<size_t>
    friend class CategoryRegistry;

    explicit CategoryHandle(epcd_category_handle *handle) noexcept;

    epcd_category_handle *_handle = nullptr;
    ErrorCategoryRef _ref{};
};

// Fills a buffer with a stable diagnostic string when no provider is available.
// The return value follows write_text(): required bytes excluding the NUL.
[[nodiscard]] uint32_t format_error_code(Error error, char *buffer, uint32_t capacity) noexcept;

template<size_t Capacity = 64>
class CategoryRegistry final {
public:
    static constexpr size_t capacity = Capacity;

    CategoryRegistry() noexcept
        : _registry(epcd_registry_create(static_cast<uint32_t>(Capacity == 0 ? 1 : Capacity))) {}

    ~CategoryRegistry() { epcd_registry_destroy(_registry); }

    CategoryRegistry(const CategoryRegistry &) = delete;
    CategoryRegistry &operator=(const CategoryRegistry &) = delete;
    CategoryRegistry(CategoryRegistry &&) = delete;
    CategoryRegistry &operator=(CategoryRegistry &&) = delete;

    // A duplicate domain is always an error. There is no replace parameter:
    // replacing an error provider is a whole-DLL operation.
    CategoryStatus add(const CategoryRegistration &registration) noexcept {
        if (registration.interface_id != ErrorCategoryTraits::id
            || registration.interface_version != ErrorCategoryTraits::version)
            return CategoryStatus::interface_mismatch;

        epcd_category_registration cregistration{};
        cregistration.provider.vtable =
            reinterpret_cast<const epcd_error_category_vtable *>(registration.provider.vtable);
        cregistration.provider.self = registration.provider.self;
        cregistration.module = registration.module;
        return static_cast<CategoryStatus>(epcd_registry_add(_registry, &cregistration));
    }

    // A static table has process lifetime and never pins a module.
    CategoryStatus add_static(const StaticDomainDescriptor &domain) noexcept {
        return static_cast<CategoryStatus>(
            epcd_registry_add_static(_registry, reinterpret_cast<const epcd_static_domain_descriptor *>(&domain)));
    }

    // Stops future lookups. Existing handles continue to hold their lease and
    // keep working; module drain is handled by ABIX, not by this call.
    CategoryStatus remove(DomainId domain, uint64_t instance_id = 0) noexcept {
        return static_cast<CategoryStatus>(epcd_registry_remove(_registry, domain, instance_id));
    }

    // Removes every domain registered by one module instance. Returns the number
    // of registrations removed.
    size_t remove_module(skl::abix::poly::ModuleInstanceId module_instance) noexcept {
        return static_cast<size_t>(epcd_registry_remove_module(_registry, module_instance));
    }

    // Looks up a domain and acquires a lease for the provider's module. The
    // registry lock is released before the lease is acquired, so ABIX's pin hook
    // can never run under our lock.
    CategoryStatus acquire(DomainId domain, CategoryHandle &out) const noexcept {
        epcd_category_handle *handle = nullptr;
        const auto status = static_cast<CategoryStatus>(epcd_registry_acquire(_registry, domain, &handle));
        if (status != CategoryStatus::ok) return status;
        out = CategoryHandle(handle);
        return CategoryStatus::ok;
    }

    // One-shot description. It never leaves a lease pinned beyond this call and
    // falls back to a stable numeric format when the domain is unavailable or
    // the provider has no message for the code.
    [[nodiscard]] uint32_t describe(Error error, char *buffer, uint32_t capacity) const noexcept {
        return epcd_registry_describe(_registry, epcd_error{error.domain, error.value}, buffer, capacity);
    }

    [[nodiscard]] bool contains(DomainId domain) const noexcept {
        return epcd_registry_contains(_registry, domain) != 0;
    }

    [[nodiscard]] size_t size() const noexcept { return static_cast<size_t>(epcd_registry_size(_registry)); }

private:
    epcd_registry *_registry = nullptr;
};

}   // namespace skl::epcd::iface
