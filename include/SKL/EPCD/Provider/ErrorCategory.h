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
#ifndef SKL_EPCD_PROVIDER_ERROR_CATEGORY_H
#define SKL_EPCD_PROVIDER_ERROR_CATEGORY_H

#include <stdint.h>

#include <type_traits>

#include "SKL/EPCD/Core/Condition.h"
#include "SKL/EPCD/Core/Domain.h"
#include "SKL/EPCD/Core/ErrorCode.h"

// The ABI-facing error-category contract.
//
// This is the plain C-compatible half of EPCD's ErrorCategory: a provider vtable
// plus an opaque self handle. It deliberately contains no C++ vtable, no
// std::string, no exception and no allocator. The ABIX adapter binds these
// methods into an ABIX Interface table; code that does not use ABIX can call the
// vtable directly through ErrorCategoryRef.
//
// Text methods use a caller-owned UTF-8 buffer:
//   * the return value is the required length in bytes, excluding the NUL;
//   * a non-null buffer with capacity > 0 receives a NUL-terminated,
//     possibly truncated copy;
//   * a null buffer or capacity 0 performs a size query only.
//
// The provider owns the vtable and self for as long as the category is callable.
// EPCD never calls into an unloaded provider; lifecycle enforcement is the
// module's job (Phase 3) and a saved ErrorCode never keeps a provider alive.

namespace skl::epcd {

inline constexpr uint32_t error_category_provider_version = 1;

using CategoryDescriptorFn = void (*)(const void *self, DomainDescriptor *out) noexcept;
using CategoryNameFn = uint32_t (*)(const void *self, char *buffer, uint32_t capacity) noexcept;
using CategoryMessageFn = uint32_t (*)(
    const void *self, ErrorValue value, char *buffer, uint32_t capacity) noexcept;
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

    [[nodiscard]] bool valid() const noexcept { return _valid; }
    [[nodiscard]] const DomainDescriptor &descriptor() const noexcept { return _descriptor; }
    [[nodiscard]] DomainId domain_id() const noexcept { return _descriptor.domain; }

    [[nodiscard]] uint32_t name(char *buffer, uint32_t capacity) const noexcept;
    [[nodiscard]] uint32_t message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept;

    // Returns the provider's mapping, or the generic `unknown` condition when it
    // has no mapping for this value. A missing mapping is never `none`.
    [[nodiscard]] ErrorCondition default_condition(ErrorValue value) const noexcept;
    [[nodiscard]] bool equivalent(ErrorValue value, ErrorCondition condition) const noexcept;

    // Convenience for a code that belongs to this category. A code from another
    // domain, a success code or an invalid handle yields 0 and writes nothing.
    [[nodiscard]] uint32_t describe(ErrorCode code, char *buffer, uint32_t capacity) const noexcept;

private:
    ErrorCategoryProvider _provider{};
    DomainDescriptor _descriptor{};
    bool _valid = false;
};

static_assert(std::is_standard_layout_v<ErrorCategoryVTable>);
static_assert(std::is_trivially_copyable_v<ErrorCategoryVTable>);
static_assert(std::is_standard_layout_v<ErrorCategoryProvider>);
static_assert(std::is_trivially_copyable_v<ErrorCategoryProvider>);

}   // namespace skl::epcd

#endif   // SKL_EPCD_PROVIDER_ERROR_CATEGORY_H
