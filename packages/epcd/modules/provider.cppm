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

#include <stddef.h>
#include <stdint.h>
#include <SKL/EPCD/CABI/Category.h>
#include <SKL/EPCD/CABI/Types.h>

export module skl.epcd:provider;

import std.compat;
import :condition;
import :domain;
import :error;

export namespace skl::epcd {

inline constexpr uint32_t error_category_provider_version = 1;

using CategoryDescriptorFn = void (*)(const void *self, DomainDescriptor *out) noexcept;
using CategoryNameFn = uint32_t (*)(const void *self, char *buffer, uint32_t capacity) noexcept;
using CategoryMessageFn = uint32_t (*)(const void *self, ErrorValue value, char *buffer, uint32_t capacity) noexcept;
using CategoryDefaultConditionFn = bool (*)(
    const void *self, ErrorValue value, DomainId *condition_domain, ErrorValue *condition_value) noexcept;
using CategoryEquivalentFn = bool (*)(
    const void *self, ErrorValue code, DomainId condition_domain, ErrorValue condition_value) noexcept;

struct ErrorCategoryVTable final {
    // `size` lets a newer provider extend the table after these fields without
    // breaking an older consumer. `version` is the contract version above.
    uint32_t size{};
    uint32_t version{};

    CategoryDescriptorFn descriptor{};
    CategoryNameFn name{};
    CategoryMessageFn message{};
    CategoryDefaultConditionFn default_condition{};
    CategoryEquivalentFn equivalent{};
};

struct ErrorCategoryProvider final {
    const ErrorCategoryVTable *vtable{};
    const void *self{};
};

// Copies `text` into a caller-owned UTF-8 buffer and returns the full length.
// Capacity counts the terminating NUL. This is the only text-writing helper a
// provider needs; it performs no allocation.
[[nodiscard]] uint32_t write_text(const char *text, char *buffer, uint32_t capacity) noexcept;

// Non-owning, validated handle to one provider. Binding checks the vtable
// version, size, required entries and the domain descriptor. An invalid handle
// fails closed: text queries return 0, the default condition is `unknown` and
// equivalence is false. It never calls through a missing entry.
class ErrorCategoryRef final {
public:
    constexpr ErrorCategoryRef() noexcept = default;

    explicit ErrorCategoryRef(const ErrorCategoryProvider &provider) noexcept;

    bool bind(const ErrorCategoryProvider &provider) noexcept;

    [[nodiscard]] bool valid() const noexcept { return _ref.valid != 0; }
    [[nodiscard]] const DomainDescriptor &descriptor() const noexcept { return _descriptor; }
    [[nodiscard]] DomainId domain_id() const noexcept { return _descriptor.domain; }

    [[nodiscard]] uint32_t name(char *buffer, uint32_t capacity) const noexcept;
    [[nodiscard]] uint32_t message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept;

    // Returns the provider's mapping, or the generic `unknown` condition when it
    // has no mapping for this value. A missing mapping is never `none`.
    [[nodiscard]] ErrorCondition default_condition(ErrorValue value) const noexcept;
    [[nodiscard]] bool equivalent(ErrorValue value, ErrorCondition condition) const noexcept;

    // Convenience for an error that belongs to this category. An error from
    // another domain, an invalid error or an invalid handle yields 0 and writes
    // nothing.
    [[nodiscard]] uint32_t describe(Error error, char *buffer, uint32_t capacity) const noexcept;

private:
    epcd_category_ref _ref{};
    DomainDescriptor _descriptor{};
};

static_assert(std::is_standard_layout_v<ErrorCategoryVTable>);
static_assert(std::is_trivially_copyable_v<ErrorCategoryVTable>);
static_assert(std::is_standard_layout_v<ErrorCategoryProvider>);
static_assert(std::is_trivially_copyable_v<ErrorCategoryProvider>);

static_assert(sizeof(ErrorCategoryVTable) == sizeof(epcd_error_category_vtable), "C ABI vtable layout changed");
static_assert(alignof(ErrorCategoryVTable) == alignof(epcd_error_category_vtable), "C ABI vtable alignment changed");
static_assert(sizeof(ErrorCategoryProvider) == sizeof(epcd_error_category_provider), "C ABI provider layout changed");
static_assert(
    alignof(ErrorCategoryProvider) == alignof(epcd_error_category_provider), "C ABI provider alignment changed");
static_assert(offsetof(ErrorCategoryVTable, size) == offsetof(epcd_error_category_vtable, size));
static_assert(offsetof(ErrorCategoryVTable, descriptor) == offsetof(epcd_error_category_vtable, descriptor));
static_assert(offsetof(ErrorCategoryVTable, name) == offsetof(epcd_error_category_vtable, name));
static_assert(offsetof(ErrorCategoryVTable, message) == offsetof(epcd_error_category_vtable, message));
static_assert(
    offsetof(ErrorCategoryVTable, default_condition) == offsetof(epcd_error_category_vtable, default_condition));
static_assert(offsetof(ErrorCategoryVTable, equivalent) == offsetof(epcd_error_category_vtable, equivalent));
static_assert(offsetof(ErrorCategoryProvider, vtable) == offsetof(epcd_error_category_provider, vtable));
static_assert(offsetof(ErrorCategoryProvider, self) == offsetof(epcd_error_category_provider, self));

}   // namespace skl::epcd
