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
#ifndef SKL_EPCD_CORE_CONDITION_H
#define SKL_EPCD_CORE_CONDITION_H

#include <stddef.h>
#include <stdint.h>

#include <type_traits>

#include "SKL/EPCD/Core/Domain.h"
#include "SKL/EPCD/Core/ErrorCode.h"

// ErrorCondition is EPCD's equivalent of std::error_condition: a value in a
// condition category, used to compare unrelated domains without knowing which
// domain produced a failure.
//
// Generic conditions live in the built-in `domain::condition` category. That
// category never depends on a provider being loaded, so comparing two errors
// keeps its meaning across plugin unload. A domain-specific condition may be
// added later by giving it its own stable condition-category id.
//
// The numeric values below are a frozen part of the protocol: they are not the
// platform's E* constants and must never be renumbered.

#ifndef SKL_EPCD_REGISTER_MACROS
#  define SKL_EPCD_REGISTER_MACROS
#  define SKL_STDERR_FALLBACK {ev, *this}
#  define SKL_ERR_X_ENUM(name, msg, val, map) name = (val),
#  define SKL_ERR_X_MSG(name, msg, val, map) \
      case SKL_ERR_ENUM::name: return msg;
#  define SKL_ERR_X_MAP(name, msg, val, map) \
      case SKL_ERR_ENUM::name: return map;
#endif

namespace skl::epcd {

enum class GenericCondition : ErrorValue {
    unknown = -1,
    none = 0,

    address_family_not_supported = 1,
    address_in_use = 2,
    address_not_available = 3,
    already_connected = 4,
    argument_list_too_long = 5,
    argument_out_of_domain = 6,
    bad_address = 7,
    bad_file_descriptor = 8,
    bad_message = 9,
    broken_pipe = 10,
    connection_aborted = 11,
    connection_already_in_progress = 12,
    connection_refused = 13,
    connection_reset = 14,
    cross_device_link = 15,
    destination_address_required = 16,
    device_or_resource_busy = 17,
    directory_not_empty = 18,
    executable_format_error = 19,
    file_exists = 20,
    file_too_large = 21,
    filename_too_long = 22,
    function_not_supported = 23,
    host_unreachable = 24,
    identifier_removed = 25,
    illegal_byte_sequence = 26,
    inappropriate_io_control_operation = 27,
    interrupted = 28,
    invalid_argument = 29,
    invalid_seek = 30,
    io_error = 31,
    is_a_directory = 32,
    message_size = 33,
    network_down = 34,
    network_reset = 35,
    network_unreachable = 36,
    no_buffer_space = 37,
    no_child_process = 38,
    no_link = 39,
    no_lock_available = 40,
    no_message_available = 41,
    no_message = 42,
    no_protocol_option = 43,
    no_space_on_device = 44,
    no_stream_resources = 45,
    no_such_device_or_address = 46,
    no_such_device = 47,
    no_such_file_or_directory = 48,
    no_such_process = 49,
    not_a_directory = 50,
    not_a_socket = 51,
    not_a_stream = 52,
    not_connected = 53,
    not_enough_memory = 54,
    not_supported = 55,
    operation_canceled = 56,
    operation_in_progress = 57,
    operation_not_permitted = 58,
    operation_not_supported = 59,
    operation_would_block = 60,
    owner_dead = 61,
    permission_denied = 62,
    protocol_error = 63,
    protocol_not_supported = 64,
    read_only_file_system = 65,
    resource_deadlock_would_occur = 66,
    resource_unavailable_try_again = 67,
    result_out_of_range = 68,
    state_not_recoverable = 69,
    stream_timeout = 70,
    text_file_busy = 71,
    timed_out = 72,
    too_many_files_open_in_system = 73,
    too_many_files_open = 74,
    too_many_links = 75,
    too_many_symbolic_link_levels = 76,
    value_too_large = 77,
    wrong_protocol_type = 78,
};

inline constexpr ErrorValue generic_condition_max = static_cast<ErrorValue>(GenericCondition::wrong_protocol_type);

// Stable spelling for diagnostics. This is not the localized message: message
// catalogs belong to the presentation/provider layer.
[[nodiscard]] constexpr const char *to_string(GenericCondition condition) noexcept {
    switch (condition) {
        case GenericCondition::unknown:                            return "unknown";
        case GenericCondition::none:                               return "none";
        case GenericCondition::address_family_not_supported:       return "address_family_not_supported";
        case GenericCondition::address_in_use:                     return "address_in_use";
        case GenericCondition::address_not_available:              return "address_not_available";
        case GenericCondition::already_connected:                  return "already_connected";
        case GenericCondition::argument_list_too_long:             return "argument_list_too_long";
        case GenericCondition::argument_out_of_domain:             return "argument_out_of_domain";
        case GenericCondition::bad_address:                        return "bad_address";
        case GenericCondition::bad_file_descriptor:                return "bad_file_descriptor";
        case GenericCondition::bad_message:                        return "bad_message";
        case GenericCondition::broken_pipe:                        return "broken_pipe";
        case GenericCondition::connection_aborted:                 return "connection_aborted";
        case GenericCondition::connection_already_in_progress:     return "connection_already_in_progress";
        case GenericCondition::connection_refused:                 return "connection_refused";
        case GenericCondition::connection_reset:                   return "connection_reset";
        case GenericCondition::cross_device_link:                  return "cross_device_link";
        case GenericCondition::destination_address_required:       return "destination_address_required";
        case GenericCondition::device_or_resource_busy:            return "device_or_resource_busy";
        case GenericCondition::directory_not_empty:                return "directory_not_empty";
        case GenericCondition::executable_format_error:            return "executable_format_error";
        case GenericCondition::file_exists:                        return "file_exists";
        case GenericCondition::file_too_large:                     return "file_too_large";
        case GenericCondition::filename_too_long:                  return "filename_too_long";
        case GenericCondition::function_not_supported:             return "function_not_supported";
        case GenericCondition::host_unreachable:                   return "host_unreachable";
        case GenericCondition::identifier_removed:                 return "identifier_removed";
        case GenericCondition::illegal_byte_sequence:              return "illegal_byte_sequence";
        case GenericCondition::inappropriate_io_control_operation: return "inappropriate_io_control_operation";
        case GenericCondition::interrupted:                        return "interrupted";
        case GenericCondition::invalid_argument:                   return "invalid_argument";
        case GenericCondition::invalid_seek:                       return "invalid_seek";
        case GenericCondition::io_error:                           return "io_error";
        case GenericCondition::is_a_directory:                     return "is_a_directory";
        case GenericCondition::message_size:                       return "message_size";
        case GenericCondition::network_down:                       return "network_down";
        case GenericCondition::network_reset:                      return "network_reset";
        case GenericCondition::network_unreachable:                return "network_unreachable";
        case GenericCondition::no_buffer_space:                    return "no_buffer_space";
        case GenericCondition::no_child_process:                   return "no_child_process";
        case GenericCondition::no_link:                            return "no_link";
        case GenericCondition::no_lock_available:                  return "no_lock_available";
        case GenericCondition::no_message_available:               return "no_message_available";
        case GenericCondition::no_message:                         return "no_message";
        case GenericCondition::no_protocol_option:                 return "no_protocol_option";
        case GenericCondition::no_space_on_device:                 return "no_space_on_device";
        case GenericCondition::no_stream_resources:                return "no_stream_resources";
        case GenericCondition::no_such_device_or_address:          return "no_such_device_or_address";
        case GenericCondition::no_such_device:                     return "no_such_device";
        case GenericCondition::no_such_file_or_directory:          return "no_such_file_or_directory";
        case GenericCondition::no_such_process:                    return "no_such_process";
        case GenericCondition::not_a_directory:                    return "not_a_directory";
        case GenericCondition::not_a_socket:                       return "not_a_socket";
        case GenericCondition::not_a_stream:                       return "not_a_stream";
        case GenericCondition::not_connected:                      return "not_connected";
        case GenericCondition::not_enough_memory:                  return "not_enough_memory";
        case GenericCondition::not_supported:                      return "not_supported";
        case GenericCondition::operation_canceled:                 return "operation_canceled";
        case GenericCondition::operation_in_progress:              return "operation_in_progress";
        case GenericCondition::operation_not_permitted:            return "operation_not_permitted";
        case GenericCondition::operation_not_supported:            return "operation_not_supported";
        case GenericCondition::operation_would_block:              return "operation_would_block";
        case GenericCondition::owner_dead:                         return "owner_dead";
        case GenericCondition::permission_denied:                  return "permission_denied";
        case GenericCondition::protocol_error:                     return "protocol_error";
        case GenericCondition::protocol_not_supported:             return "protocol_not_supported";
        case GenericCondition::read_only_file_system:              return "read_only_file_system";
        case GenericCondition::resource_deadlock_would_occur:      return "resource_deadlock_would_occur";
        case GenericCondition::resource_unavailable_try_again:     return "resource_unavailable_try_again";
        case GenericCondition::result_out_of_range:                return "result_out_of_range";
        case GenericCondition::state_not_recoverable:              return "state_not_recoverable";
        case GenericCondition::stream_timeout:                     return "stream_timeout";
        case GenericCondition::text_file_busy:                     return "text_file_busy";
        case GenericCondition::timed_out:                          return "timed_out";
        case GenericCondition::too_many_files_open_in_system:      return "too_many_files_open_in_system";
        case GenericCondition::too_many_files_open:                return "too_many_files_open";
        case GenericCondition::too_many_links:                     return "too_many_links";
        case GenericCondition::too_many_symbolic_link_levels:      return "too_many_symbolic_link_levels";
        case GenericCondition::value_too_large:                    return "value_too_large";
        case GenericCondition::wrong_protocol_type:                return "wrong_protocol_type";
    }
    return "unknown";
}

struct ErrorCondition {
    DomainId domain{};
    ErrorValue value{};

    [[nodiscard]] constexpr bool is_none() const noexcept { return value == 0; }

    [[nodiscard]] constexpr bool is_canonical() const noexcept {
        return value == 0 ? domain == invalid_domain : domain != invalid_domain;
    }

    [[nodiscard]] constexpr ErrorCondition normalized() const noexcept { return value == 0 ? ErrorCondition{} : *this; }

    friend constexpr bool operator==(const ErrorCondition &lhs, const ErrorCondition &rhs) noexcept {
        return lhs.domain == rhs.domain && lhs.value == rhs.value;
    }

    friend constexpr bool operator!=(const ErrorCondition &lhs, const ErrorCondition &rhs) noexcept {
        return !(lhs == rhs);
    }
};

inline constexpr ErrorCondition no_condition{};

// Generic conditions always belong to the built-in condition category. The
// "no condition" value normalizes to the canonical all-zero record.
[[nodiscard]] constexpr ErrorCondition make_condition(GenericCondition condition) noexcept {
    if (condition == GenericCondition::none) return ErrorCondition{};
    return ErrorCondition{domain::condition, static_cast<ErrorValue>(condition)};
}

// Returns GenericCondition::unknown when the condition does not belong to the
// built-in generic category or its value is outside the frozen range. Unknown
// values are failures of classification, never a silent `none`.
[[nodiscard]] constexpr GenericCondition to_generic_condition(ErrorCondition condition) noexcept {
    if (condition.value == 0 && condition.domain == invalid_domain) return GenericCondition::none;
    if (condition.domain != domain::condition) return GenericCondition::unknown;
    if (condition.value < 0 || condition.value > generic_condition_max) return GenericCondition::unknown;
    return static_cast<GenericCondition>(condition.value);
}

static_assert(std::is_standard_layout_v<ErrorCondition>);
static_assert(std::is_trivially_copyable_v<ErrorCondition>);
static_assert(std::is_trivially_destructible_v<ErrorCondition>);
static_assert(sizeof(ErrorCondition) == 16, "ErrorCondition layout is part of the identity protocol");
static_assert(alignof(ErrorCondition) == 8, "ErrorCondition alignment is part of the identity protocol");
static_assert(offsetof(ErrorCondition, domain) == 0, "ErrorCondition field order is fixed");
static_assert(offsetof(ErrorCondition, value) == 8, "ErrorCondition field order is fixed");

// Spot checks for the frozen numeric protocol. A change here is an ABI break.
static_assert(static_cast<ErrorValue>(GenericCondition::none) == 0);
static_assert(static_cast<ErrorValue>(GenericCondition::address_in_use) == 2);
static_assert(static_cast<ErrorValue>(GenericCondition::invalid_argument) == 29);
static_assert(static_cast<ErrorValue>(GenericCondition::timed_out) == 72);
static_assert(static_cast<ErrorValue>(GenericCondition::wrong_protocol_type) == 78);

}   // namespace skl::epcd

#endif   // SKL_EPCD_CORE_CONDITION_H
