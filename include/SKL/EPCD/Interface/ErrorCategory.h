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

#include <stdint.h>

#include "SKL/ABIX/Error/Status.h"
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
// an ErrorCategoryProxy through InterfaceCatalog or bind a discovered adapter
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
    static constexpr uint32_t version = 1;

    struct alignas(8) Slots {
        uint32_t descriptor;
        uint32_t name;
        uint32_t message;
        uint32_t default_condition;
        uint32_t equivalent;
    };

    alignas(8) static constexpr Slots slots = ::skl::mics::util::make_iota<Slots, signatures.size(), 0>();
};

static_assert(ErrorCategoryTraits::signatures.size() == 5, "the provider contract has five methods");

inline constexpr uint32_t error_category_method_count = 5;

[[nodiscard]] const ::skl::abix::poly::InterfaceMethod *error_category_methods() noexcept;

[[nodiscard]] ::skl::abix::poly::InterfaceImplementation make_error_category_implementation(
    ::skl::abix::model::TypeId concrete_type, uint32_t flags = 0) noexcept;

class ErrorCategoryProxy final : public ::skl::abix::poly::UniqueInterfaceProxy<ErrorCategoryTraits> {
    using Base = ::skl::abix::poly::UniqueInterfaceProxy<ErrorCategoryTraits>;

public:
    using Base::Base;

    // The provider record must outlive this proxy. A discovered module must keep
    // its lease for the same period; this proxy does not extend it.
    [[nodiscard]] ::skl::abix::Status bind_provider(const ErrorCategoryProvider &provider) noexcept;

    // The proxy stores the provider address, so binding a temporary would leave
    // a dangling object handle.
    ::skl::abix::Status bind_provider(ErrorCategoryProvider &&) = delete;

    [[nodiscard]] DomainDescriptor descriptor() const noexcept;
    [[nodiscard]] uint32_t name(char *buffer, uint32_t capacity) const noexcept;
    [[nodiscard]] uint32_t message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept;

    [[nodiscard]] DomainId domain_id() const noexcept;
    [[nodiscard]] uint32_t describe(ErrorCode code, char *buffer, uint32_t capacity) const noexcept;

    [[nodiscard]] bool default_condition(
        ErrorValue value, DomainId &condition_domain, ErrorValue &condition_value) const noexcept;
    [[nodiscard]] ErrorCondition default_condition(ErrorValue value) const noexcept;
    [[nodiscard]] bool equivalent(ErrorValue value, ErrorCondition condition) const noexcept;
};

}   // namespace skl::epcd::iface

#endif   // SKL_EPCD_INTERFACE_ERROR_CATEGORY_H
