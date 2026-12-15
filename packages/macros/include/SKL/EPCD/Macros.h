#ifndef SKL_EPCD_MACROS_H
#define SKL_EPCD_MACROS_H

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

/*
 * The single EPCD macro header.
 *
 * It contains macros only: no type, function or variable declaration belongs
 * here. The C++ declarations these macros expand into live in the
 * `skl.epcd` module (and `skl.epcd.interface` for registry helpers).
 *
 * Order rule: include this header in the global module fragment, then import
 * the module before using any macro:
 *
 *   module;
 *   #include <SKL/EPCD/Macros.h>
 *
 *   import skl.epcd;
 *   import skl.epcd.interface;   // only when a registry helper is used
 *
 *   export namespace my::errors {
 *   EPCD_DEFINE_STATIC_DOMAIN(...);
 *   }
 *
 * Every macro references names exported by the module. Using a macro without
 * the import is a compile error; C++ cannot observe import order from the
 * preprocessor, so this is the strongest form of the rule available.
 */

/* ---- common attribute / utility macros -------------------------------- */

#ifndef SKL_DELETE_COPYABLE
#  define SKL_DELETE_COPYABLE(CLASS)          \
      CLASS(const CLASS &) noexcept = delete; \
      CLASS &operator=(const CLASS &) noexcept = delete;
#endif

#ifndef SKL_DELETE_MOVEABLE
#  define SKL_DELETE_MOVEABLE(CLASS)     \
      CLASS(CLASS &&) noexcept = delete; \
      CLASS &operator=(CLASS &&) noexcept = delete;
#endif

#ifndef SKL_DEFAULT_COPYABLE
#  define SKL_DEFAULT_COPYABLE(CLASS)          \
      CLASS(const CLASS &) noexcept = default; \
      CLASS &operator=(const CLASS &) noexcept = default;
#endif

#ifndef SKL_DEFAULT_MOVEABLE
#  define SKL_DEFAULT_MOVEABLE(CLASS)     \
      CLASS(CLASS &&) noexcept = default; \
      CLASS &operator=(CLASS &&) noexcept = default;
#endif

#ifndef SKL_DEFAULT_COPYMOVE
#  define SKL_DEFAULT_COPYMOVE(CLASS) \
      SKL_DEFAULT_COPYABLE(CLASS)     \
      SKL_DEFAULT_MOVEABLE(CLASS)
#endif

#ifndef SKL_DELETE_COPYMOVE
#  define SKL_DELETE_COPYMOVE(CLASS) \
      SKL_DELETE_COPYABLE(CLASS)     \
      SKL_DELETE_MOVEABLE(CLASS)
#endif

/* ---- legacy X-macro helpers ------------------------------------------- */

#ifndef SKL_EPCD_REGISTER_MACROS
#  define SKL_EPCD_REGISTER_MACROS
#  define SKL_STDERR_FALLBACK {ev, *this}
#  define SKL_ERR_X_ENUM(name, msg, val, map) name = (val),
#  define SKL_ERR_X_MSG(name, msg, val, map) \
      case SKL_ERR_ENUM::name: return msg;
#  define SKL_ERR_X_MAP(name, msg, val, map) \
      case SKL_ERR_ENUM::name: return map;
#endif

/* ---- EPCD's own static domain ----------------------------------------- */

// EPCD's own domain. These codes describe the identity protocol itself and are
// available even when no provider or plugin is loaded.
#define EPCD_CORE_ERROR_LIST(X)                                                                              \
    X(invalid_domain, 1, "Invalid error domain", ::skl::epcd::GenericCondition::invalid_argument)            \
    X(unknown_domain, 2, "Unknown error domain", ::skl::epcd::GenericCondition::unknown)                     \
    X(unknown_error, 3, "Unknown error code", ::skl::epcd::GenericCondition::unknown)                        \
    X(unsupported_version, 4, "Unsupported error-domain protocol version",                                   \
        ::skl::epcd::GenericCondition::not_supported)                                                        \
    X(duplicate_domain, 5, "Error domain is already registered", ::skl::epcd::GenericCondition::file_exists) \
    X(domain_mismatch, 6, "Provider does not match the requested error domain",                              \
        ::skl::epcd::GenericCondition::invalid_argument)                                                     \
    X(provider_unavailable, 7, "Error-category provider is unavailable", ::skl::epcd::GenericCondition::not_connected)

/* ---- static domain definitions ---------------------------------------- */

// One table entry. The message is an untranslated English fallback; the
// identifier is diagnostic spelling, never a comparison key.
#define EPCD_STATIC_ERROR_ENUM_ENTRY(identifier, value, message, condition) \
    identifier = static_cast<::skl::epcd::ErrorValue>(value),

#define EPCD_STATIC_ERROR_INFO_ENTRY(identifier, value, message, condition) \
    {static_cast<::skl::epcd::ErrorValue>(value), #identifier, message, condition},

// Defines the scoped enum, diagnostic table, tag type, typed aliases and
// helpers for one static domain. The enclosing namespace controls visibility:
// wrap the call in `export namespace` inside a module interface unit, or use a
// plain `namespace` in a legacy translation unit.
#define EPCD_DEFINE_STATIC_DOMAIN(Type, domain_id, domain_name, list)                                                 \
    static_assert(::skl::epcd::macros_ready, "import skl.epcd before using EPCD static-domain macros");               \
                                                                                                                      \
    enum class Type : ::skl::epcd::ErrorValue {                                                                       \
        list(EPCD_STATIC_ERROR_ENUM_ENTRY)                                                                            \
    };                                                                                                                \
                                                                                                                      \
    [[maybe_unused]] inline constexpr ::skl::epcd::StaticErrorInfo Type##_errors[] = {                                \
        list(EPCD_STATIC_ERROR_INFO_ENTRY)};                                                                          \
                                                                                                                      \
    static_assert(                                                                                                    \
        []() constexpr {                                                                                              \
            for (const auto &entry : Type##_errors) {                                                                 \
                if (entry.value == 0) return false;                                                                   \
            }                                                                                                         \
            return true;                                                                                              \
        }(),                                                                                                          \
        "zero is reserved for status success and is not an error code");                                              \
                                                                                                                      \
    [[maybe_unused]] inline constexpr ::skl::epcd::StaticDomainDescriptor Type##_domain{                              \
        ::skl::epcd::DomainDescriptor{domain_id, 0, ::skl::epcd::domain_descriptor_version, 0}, \
        domain_name,   \
        Type##_errors, static_cast<unsigned>(sizeof(Type##_errors) / sizeof(Type##_errors[0])) \
    };                  \
                                                                                                                      \
    struct Type##_tag final {                                                                                         \
        static constexpr ::skl::epcd::DomainId id = domain_id;                                                        \
        static constexpr const ::skl::epcd::StaticDomainDescriptor &descriptor = Type##_domain;                       \
    };                                                                                                                \
                                                                                                                      \
    using Type##_error = ::skl::epcd::BasicError<Type##_tag>;                                                         \
    using Type##_error_code = Type##_error;                                                                           \
    using Type##_status = ::skl::epcd::BasicStatus<Type##_tag>;                                                       \
    using Type##_erased_domain = ::skl::epcd::StaticErasedDomain<Type##_tag>;                                         \
    static_assert(sizeof(Type##_error) == sizeof(::skl::epcd::ErrorValue), "typed error must be one word");           \
    static_assert(sizeof(Type##_status) == sizeof(::skl::epcd::ErrorValue), "typed status must be one word");         \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr Type##_error make_basic_error(Type value) noexcept {                     \
        return Type##_error{static_cast<::skl::epcd::ErrorValue>(value)};                                             \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr Type##_status make_basic_status(Type value) noexcept {                   \
        return Type##_status{make_basic_error(value)};                                                                \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr ::skl::epcd::Error make_error(Type value) noexcept {                     \
        return ::skl::epcd::make_error(Type##_domain.descriptor.domain, static_cast<::skl::epcd::ErrorValue>(value)); \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr ::skl::epcd::ErrorCondition default_condition(Type value) noexcept {     \
        return ::skl::epcd::default_condition(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));            \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr const char *message(Type value) noexcept {                               \
        return ::skl::epcd::message(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                      \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr const char *to_string(Type value) noexcept {                             \
        return ::skl::epcd::to_string(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                    \
    }                                                                                                                 \
                                                                                                                      \
    [[nodiscard]] [[maybe_unused]] constexpr const ::skl::epcd::StaticErrorInfo *find_error(Type value) noexcept {    \
        return ::skl::epcd::find_error(Type##_domain, static_cast<::skl::epcd::ErrorValue>(value));                   \
    }

/* ---- Result propagation ------------------------------------------------ */

#define EPCD_DETAIL_CONCAT_INNER(a, b) a##b
#define EPCD_DETAIL_CONCAT(a, b) EPCD_DETAIL_CONCAT_INNER(a, b)

// Assigns the value of a Result<T> or propagates its Error. `lhs` may be a
// declaration (`auto x`) or an assignable expression (`x`).
#define EPCD_TRY(lhs, expr)                                                            \
    static_assert(::skl::epcd::macros_ready, "import skl.epcd before using EPCD_TRY"); \
    auto EPCD_DETAIL_CONCAT(epcd_try_result_, __LINE__) = (expr);                      \
    if (!EPCD_DETAIL_CONCAT(epcd_try_result_, __LINE__))                               \
        return EPCD_DETAIL_CONCAT(epcd_try_result_, __LINE__).error();                 \
    lhs = ::skl::epcd::detail::take_value(EPCD_DETAIL_CONCAT(epcd_try_result_, __LINE__))

// Propagates an Error from a Result<void>/Status without assigning a value.
#define EPCD_TRY_VOID(expr)                                                                     \
    do {                                                                                        \
        static_assert(::skl::epcd::macros_ready, "import skl.epcd before using EPCD_TRY_VOID"); \
        auto EPCD_DETAIL_CONCAT(epcd_try_void_, __LINE__) = (expr);                             \
        if (!EPCD_DETAIL_CONCAT(epcd_try_void_, __LINE__))                                      \
            return EPCD_DETAIL_CONCAT(epcd_try_void_, __LINE__).error();                        \
    } while (false)

#endif   // SKL_EPCD_MACROS_H
