#ifndef SKL_EPCD_CABI_TYPES_H
#define SKL_EPCD_CABI_TYPES_H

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

/* EPCD stable C ABI: value records and the provider contract. */

#include <stdint.h>

#include "SKL/EPCD/CABI/Export.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint64_t epcd_domain_id;
typedef int32_t epcd_error_value;
typedef int32_t epcd_condition_value;

/* Frozen generic conditions; the values match skl::epcd::GenericCondition. */
typedef enum epcd_generic_condition {
    EPCD_CONDITION_unknown = -1,
    EPCD_CONDITION_none = 0,
    EPCD_CONDITION_address_family_not_supported = 1,
    EPCD_CONDITION_address_in_use = 2,
    EPCD_CONDITION_address_not_available = 3,
    EPCD_CONDITION_already_connected = 4,
    EPCD_CONDITION_argument_list_too_long = 5,
    EPCD_CONDITION_argument_out_of_domain = 6,
    EPCD_CONDITION_bad_address = 7,
    EPCD_CONDITION_bad_file_descriptor = 8,
    EPCD_CONDITION_bad_message = 9,
    EPCD_CONDITION_broken_pipe = 10,
    EPCD_CONDITION_connection_aborted = 11,
    EPCD_CONDITION_connection_already_in_progress = 12,
    EPCD_CONDITION_connection_refused = 13,
    EPCD_CONDITION_connection_reset = 14,
    EPCD_CONDITION_cross_device_link = 15,
    EPCD_CONDITION_destination_address_required = 16,
    EPCD_CONDITION_device_or_resource_busy = 17,
    EPCD_CONDITION_directory_not_empty = 18,
    EPCD_CONDITION_executable_format_error = 19,
    EPCD_CONDITION_file_exists = 20,
    EPCD_CONDITION_file_too_large = 21,
    EPCD_CONDITION_filename_too_long = 22,
    EPCD_CONDITION_function_not_supported = 23,
    EPCD_CONDITION_host_unreachable = 24,
    EPCD_CONDITION_identifier_removed = 25,
    EPCD_CONDITION_illegal_byte_sequence = 26,
    EPCD_CONDITION_inappropriate_io_control_operation = 27,
    EPCD_CONDITION_interrupted = 28,
    EPCD_CONDITION_invalid_argument = 29,
    EPCD_CONDITION_invalid_seek = 30,
    EPCD_CONDITION_io_error = 31,
    EPCD_CONDITION_is_a_directory = 32,
    EPCD_CONDITION_message_size = 33,
    EPCD_CONDITION_network_down = 34,
    EPCD_CONDITION_network_reset = 35,
    EPCD_CONDITION_network_unreachable = 36,
    EPCD_CONDITION_no_buffer_space = 37,
    EPCD_CONDITION_no_child_process = 38,
    EPCD_CONDITION_no_link = 39,
    EPCD_CONDITION_no_lock_available = 40,
    EPCD_CONDITION_no_message_available = 41,
    EPCD_CONDITION_no_message = 42,
    EPCD_CONDITION_no_protocol_option = 43,
    EPCD_CONDITION_no_space_on_device = 44,
    EPCD_CONDITION_no_stream_resources = 45,
    EPCD_CONDITION_no_such_device_or_address = 46,
    EPCD_CONDITION_no_such_device = 47,
    EPCD_CONDITION_no_such_file_or_directory = 48,
    EPCD_CONDITION_no_such_process = 49,
    EPCD_CONDITION_not_a_directory = 50,
    EPCD_CONDITION_not_a_socket = 51,
    EPCD_CONDITION_not_a_stream = 52,
    EPCD_CONDITION_not_connected = 53,
    EPCD_CONDITION_not_enough_memory = 54,
    EPCD_CONDITION_not_supported = 55,
    EPCD_CONDITION_operation_canceled = 56,
    EPCD_CONDITION_operation_in_progress = 57,
    EPCD_CONDITION_operation_not_permitted = 58,
    EPCD_CONDITION_operation_not_supported = 59,
    EPCD_CONDITION_operation_would_block = 60,
    EPCD_CONDITION_owner_dead = 61,
    EPCD_CONDITION_permission_denied = 62,
    EPCD_CONDITION_protocol_error = 63,
    EPCD_CONDITION_protocol_not_supported = 64,
    EPCD_CONDITION_read_only_file_system = 65,
    EPCD_CONDITION_resource_deadlock_would_occur = 66,
    EPCD_CONDITION_resource_unavailable_try_again = 67,
    EPCD_CONDITION_result_out_of_range = 68,
    EPCD_CONDITION_state_not_recoverable = 69,
    EPCD_CONDITION_stream_timeout = 70,
    EPCD_CONDITION_text_file_busy = 71,
    EPCD_CONDITION_timed_out = 72,
    EPCD_CONDITION_too_many_files_open_in_system = 73,
    EPCD_CONDITION_too_many_files_open = 74,
    EPCD_CONDITION_too_many_links = 75,
    EPCD_CONDITION_too_many_symbolic_link_levels = 76,
    EPCD_CONDITION_value_too_large = 77,
    EPCD_CONDITION_wrong_protocol_type = 78,
} epcd_generic_condition;

/* Built-in domain ids. */
#define EPCD_DOMAIN_CORE 0X0000000000000001ULL
#define EPCD_DOMAIN_CONDITION 0X0000000000000002ULL
#define EPCD_DOMAIN_STD_COMPAT 0X0000000000000003ULL
#define EPCD_DOMAIN_DIAGNOSTIC 0X0000000000000004ULL
#define EPCD_DOMAIN_STATUS 0X0000000000000005ULL
#define EPCD_DOMAIN_INVALID 0ULL
#define EPCD_DOMAIN_DESCRIPTOR_VERSION 1U

typedef struct epcd_error {
    epcd_domain_id domain;
    epcd_error_value value;
} epcd_error;

typedef struct epcd_status {
    epcd_domain_id domain;
    epcd_error_value value;
} epcd_status;

typedef struct epcd_error_condition {
    epcd_domain_id domain;
    epcd_error_value value;
} epcd_error_condition;

typedef struct epcd_domain_descriptor {
    epcd_domain_id domain;
    uint64_t interface_hash;
    uint32_t version;
    uint32_t flags;
} epcd_domain_descriptor;

typedef struct epcd_static_error_info {
    epcd_error_value value;
    const char *name;
    const char *message;
    epcd_condition_value condition;
} epcd_static_error_info;

typedef struct epcd_static_domain_descriptor {
    epcd_domain_descriptor descriptor;
    const char *name;
    const epcd_static_error_info *errors;
    uint32_t error_count;
} epcd_static_domain_descriptor;

typedef struct epcd_error_category_vtable {
    uint32_t size;
    uint32_t version;
    void (*descriptor)(const void *self, epcd_domain_descriptor *out);
    uint32_t (*name)(const void *self, char *buffer, uint32_t capacity);
    uint32_t (*message)(const void *self, epcd_error_value value, char *buffer, uint32_t capacity);
    int (*default_condition)(
        const void *self, epcd_error_value value, epcd_domain_id *condition_domain, epcd_error_value *condition_value);
    int (*equivalent)(
        const void *self, epcd_error_value value, epcd_domain_id condition_domain, epcd_error_value condition_value);
} epcd_error_category_vtable;

typedef struct epcd_error_category_provider {
    const epcd_error_category_vtable *vtable;
    const void *self;
} epcd_error_category_provider;

#define EPCD_ERROR_CATEGORY_PROVIDER_VERSION 1U

#ifdef __cplusplus
}
#endif

#endif /* SKL_EPCD_CABI_TYPES_H */
