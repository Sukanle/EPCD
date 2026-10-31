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
#ifndef SKL_EPCD_INTERFACE_ERROR_CATEGORY_H
#define SKL_EPCD_INTERFACE_ERROR_CATEGORY_H

#include <cstdint>

#include "SKL/ABIX/Interface/Proxy.h"
#include "SKL/ABIX/Model/ABI.h"
#include "SKL/EPCD/Core/Condition.h"
#include "SKL/EPCD/Core/Domain.h"
#include "SKL/EPCD/Core/ErrorCode.h"
#include "SKL/EPCD/Provider/ErrorCategory.h"

// ABIX Interface adapter for the EPCD error-category provider.
//
// The provider ABI is the ErrorCategoryVTable in Provider/ErrorCategory.h. This
// header binds its entries into an ABIX method table, so a consumer can resolve
// an ErrorCategoryProxy through InterfaceRegistry or bind a discovered adapter
// table directly. No C++ vtable and no STL type crosses the boundary.
//
// Type keys for pointer parameters are EPCD contract keys (`epcd:...-out`),
// not AMC primitive keys. A non-C++ producer must use the same keys and the
// declarations in Provider/ErrorCategory.h.

namespace skl::epcd::iface {

namespace detail {

inline constexpr auto v0 = ::skl::abix::model::v0;
inline constexpr auto b8 = ::skl::abix::model::b8;
inline constexpr auto i32 = ::skl::abix::model::i32;
inline constexpr auto u32 = ::skl::abix::model::u32;
inline constexpr auto u64 = ::skl::abix::model::u64;

inline constexpr auto descriptor_out = ::skl::abix::model::canonical_type_id("epcd:DomainDescriptor-out");
inline constexpr auto utf8_out = ::skl::abix::model::canonical_type_id("epcd:utf8-out");
inline constexpr auto domain_id_out = ::skl::abix::model::canonical_type_id("epcd:DomainId-out");
inline constexpr auto error_value_out = ::skl::abix::model::canonical_type_id("epcd:ErrorValue-out");

}   // namespace detail

struct ErrorCategoryTraits final {
    static constexpr auto signatures = ::skl::mics::util::array{
        ::skl::abix::poly::method_signature("descriptor", detail::v0, detail::descriptor_out),
        ::skl::abix::poly::method_signature("name", detail::u32, detail::utf8_out, detail::u32),
        ::skl::abix::poly::method_signature("message", detail::u32, detail::i32, detail::utf8_out, detail::u32),
        ::skl::abix::poly::method_signature(
            "default_condition", detail::b8, detail::i32, detail::domain_id_out, detail::error_value_out),
        ::skl::abix::poly::method_signature("equivalent", detail::b8, detail::i32, detail::u64, detail::i32),
    };

    static constexpr ::skl::abix::poly::InterfaceId id =
        ::skl::abix::poly::interface_id("EPCD.ErrorCategory", 1, signatures);
    static constexpr std::uint32_t version = 1;

    struct alignas(8) Slots {
        std::uint32_t descriptor;
        std::uint32_t name;
        std::uint32_t message;
        std::uint32_t default_condition;
        std::uint32_t equivalent;
    };

    alignas(8) static constexpr Slots slots = ::skl::mics::util::make_iota<Slots, signatures.size(), 0>();
};

static_assert(ErrorCategoryTraits::signatures.size() == 5, "the provider contract has five methods");

namespace detail {

[[nodiscard]] inline const ErrorCategoryProvider *category_provider(const void *self) noexcept {
    return static_cast<const ErrorCategoryProvider *>(self);
}

inline void abix_category_descriptor(const void *self, DomainDescriptor *out) noexcept {
    if (out == nullptr) return;
    *out = DomainDescriptor{};

    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->descriptor == nullptr) return;
    provider->vtable->descriptor(provider->self, out);
}

inline std::uint32_t abix_category_name(const void *self, char *buffer, std::uint32_t capacity) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->name == nullptr) return 0;
    return provider->vtable->name(provider->self, buffer, capacity);
}

inline std::uint32_t abix_category_message(
    const void *self, ErrorValue value, char *buffer, std::uint32_t capacity) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->message == nullptr) return 0;
    return provider->vtable->message(provider->self, value, buffer, capacity);
}

inline bool abix_category_default_condition(
    const void *self, ErrorValue value, DomainId *condition_domain, ErrorValue *condition_value) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->default_condition == nullptr)
        return false;
    return provider->vtable->default_condition(provider->self, value, condition_domain, condition_value);
}

inline bool abix_category_equivalent(
    const void *self, ErrorValue value, DomainId condition_domain, ErrorValue condition_value) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->equivalent == nullptr) return false;
    return provider->vtable->equivalent(provider->self, value, condition_domain, condition_value);
}

}   // namespace detail

inline constexpr std::uint32_t error_category_method_count = 5;

inline const ::skl::abix::poly::InterfaceMethod *error_category_methods() noexcept {
    // Function-local static: the entries call interface_entry(), which is not a
    // constant expression, so this avoids a cross-TU static-initialization
    // dependency.
    static const ::skl::abix::poly::InterfaceMethod methods[error_category_method_count] = {
        {       ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.descriptor],
         ::skl::abix::poly::interface_entry(&detail::abix_category_descriptor),
         ErrorCategoryTraits::slots.descriptor, 0                                                                 },
        {             ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.name],
         ::skl::abix::poly::interface_entry(&detail::abix_category_name),    ErrorCategoryTraits::slots.name, 0   },
        {          ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.message],
         ::skl::abix::poly::interface_entry(&detail::abix_category_message), ErrorCategoryTraits::slots.message, 0},
        {ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.default_condition],
         ::skl::abix::poly::interface_entry(&detail::abix_category_default_condition),
         ErrorCategoryTraits::slots.default_condition, 0                                                          },
        {       ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.equivalent],
         ::skl::abix::poly::interface_entry(&detail::abix_category_equivalent),
         ErrorCategoryTraits::slots.equivalent, 0                                                                 },
    };
    return methods;
}

[[nodiscard]] inline ::skl::abix::poly::InterfaceImplementation make_error_category_implementation(
    ::skl::abix::model::TypeId concrete_type, std::uint32_t flags = 0) noexcept {
    return ::skl::abix::poly::InterfaceImplementation{ErrorCategoryTraits::id, concrete_type, error_category_methods(),
        error_category_method_count, ErrorCategoryTraits::version, flags};
}

class ErrorCategoryProxy final : public ::skl::abix::poly::UniqueInterfaceProxy<ErrorCategoryTraits> {
    using Base = ::skl::abix::poly::UniqueInterfaceProxy<ErrorCategoryTraits>;

public:
    using Base::Base;

    // The provider record must outlive this proxy. A discovered module must keep
    // its lease for the same period; this proxy does not extend it.
    [[nodiscard]] ::skl::abix::poly::InterfaceStatus bind_provider(const ErrorCategoryProvider &provider) noexcept {
        if (!ErrorCategoryRef{provider}.valid()) return ::skl::abix::poly::InterfaceStatus::invalid_table;
        return this->bind_methods(ErrorCategoryTraits::id, ErrorCategoryTraits::version, error_category_methods(),
            error_category_method_count, const_cast<ErrorCategoryProvider *>(&provider));
    }

    // The proxy stores the provider address, so binding a temporary would leave
    // a dangling object handle.
    ::skl::abix::poly::InterfaceStatus bind_provider(ErrorCategoryProvider &&) = delete;

    [[nodiscard]] DomainDescriptor descriptor() const noexcept {
        DomainDescriptor out{};
        if (!this->valid()) return out;
        this->template call<void (*)(const void *, DomainDescriptor *)>(ErrorCategoryTraits::slots.descriptor, &out);
        return out;
    }

    [[nodiscard]] std::uint32_t name(char *buffer, std::uint32_t capacity) const noexcept {
        if (!this->valid()) return 0;
        return this->template call<std::uint32_t (*)(const void *, char *, std::uint32_t)>(
            ErrorCategoryTraits::slots.name, buffer, capacity);
    }

    [[nodiscard]] std::uint32_t message(ErrorValue value, char *buffer, std::uint32_t capacity) const noexcept {
        if (!this->valid()) return 0;
        return this->template call<std::uint32_t (*)(const void *, ErrorValue, char *, std::uint32_t)>(
            ErrorCategoryTraits::slots.message, value, buffer, capacity);
    }

    [[nodiscard]] DomainId domain_id() const noexcept { return descriptor().domain; }

    [[nodiscard]] std::uint32_t describe(ErrorCode code, char *buffer, std::uint32_t capacity) const noexcept {
        if (!this->valid() || code.ok() || code.domain != domain_id()) return 0;
        return message(code.value, buffer, capacity);
    }

    [[nodiscard]] bool default_condition(
        ErrorValue value, DomainId &condition_domain, ErrorValue &condition_value) const noexcept {
        condition_domain = invalid_domain;
        condition_value = 0;
        if (!this->valid()) return false;
        return this->template call<bool (*)(const void *, ErrorValue, DomainId *, ErrorValue *)>(
            ErrorCategoryTraits::slots.default_condition, value, &condition_domain, &condition_value);
    }

    [[nodiscard]] ErrorCondition default_condition(ErrorValue value) const noexcept {
        DomainId condition_domain = invalid_domain;
        ErrorValue condition_value = 0;
        if (!default_condition(value, condition_domain, condition_value))
            return make_condition(GenericCondition::unknown);
        return ErrorCondition{condition_domain, condition_value};
    }

    [[nodiscard]] bool equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
        if (!this->valid()) return false;
        return this->template call<bool (*)(const void *, ErrorValue, DomainId, ErrorValue)>(
            ErrorCategoryTraits::slots.equivalent, value, condition.domain, condition.value);
    }
};

}   // namespace skl::epcd::iface

#endif   // SKL_EPCD_INTERFACE_ERROR_CATEGORY_H
