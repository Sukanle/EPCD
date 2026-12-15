#ifndef SKL_EPCD_CABI_REGISTRY_H
#define SKL_EPCD_CABI_REGISTRY_H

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

/* EPCD stable C ABI: domain -> provider registry. */

#include <stdint.h>

#include "SKL/EPCD/CABI/Category.h"
#include "SKL/EPCD/CABI/Types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum epcd_category_status {
    EPCD_CATEGORY_OK = 0,
    EPCD_CATEGORY_DUPLICATE_DOMAIN = 1,
    EPCD_CATEGORY_NOT_FOUND = 2,
    EPCD_CATEGORY_INVALID_REGISTRATION = 3,
    EPCD_CATEGORY_INTERFACE_MISMATCH = 4,
    EPCD_CATEGORY_UNAVAILABLE = 5,
    EPCD_CATEGORY_CAPACITY_EXCEEDED = 6,
    EPCD_CATEGORY_BUSY = 7,
} epcd_category_status;

typedef struct epcd_registry epcd_registry;
typedef struct epcd_category_handle epcd_category_handle;

/* `module` is an opaque module control owned by the host (ABIX
 * ModuleControl *). It is NULL for a process-lifetime static provider. C
 * consumers only use static registrations. */
typedef struct epcd_category_registration {
    epcd_error_category_provider provider;
    void *module;
} epcd_category_registration;

EPCD_CABI_API epcd_registry *epcd_registry_create(uint32_t capacity);
EPCD_CABI_API void epcd_registry_destroy(epcd_registry *registry);

EPCD_CABI_API epcd_category_status epcd_registry_add(
    epcd_registry *registry, const epcd_category_registration *registration);
EPCD_CABI_API epcd_category_status epcd_registry_add_static(
    epcd_registry *registry, const epcd_static_domain_descriptor *domain);

EPCD_CABI_API epcd_category_status epcd_registry_remove(
    epcd_registry *registry, epcd_domain_id domain, uint64_t instance_id);
EPCD_CABI_API uint64_t epcd_registry_remove_module(epcd_registry *registry, uint64_t module_instance);

EPCD_CABI_API epcd_category_status epcd_registry_acquire(
    epcd_registry *registry, epcd_domain_id domain, epcd_category_handle **out);

EPCD_CABI_API uint32_t epcd_registry_describe(
    epcd_registry *registry, epcd_error error, char *buffer, uint32_t capacity);
EPCD_CABI_API int epcd_registry_contains(const epcd_registry *registry, epcd_domain_id domain);
EPCD_CABI_API uint64_t epcd_registry_size(const epcd_registry *registry);

EPCD_CABI_API void epcd_category_handle_release(epcd_category_handle *handle);
EPCD_CABI_API int epcd_category_handle_valid(const epcd_category_handle *handle);
EPCD_CABI_API void epcd_category_handle_ref(const epcd_category_handle *handle, epcd_category_ref *out);
EPCD_CABI_API uint64_t epcd_category_handle_instance_id(const epcd_category_handle *handle);
EPCD_CABI_API uint64_t epcd_category_handle_module_instance_id(const epcd_category_handle *handle);
EPCD_CABI_API uint32_t epcd_category_handle_message(
    const epcd_category_handle *handle, epcd_error_value value, char *buffer, uint32_t capacity);
EPCD_CABI_API uint32_t epcd_category_handle_describe(
    const epcd_category_handle *handle, epcd_error error, char *buffer, uint32_t capacity);
EPCD_CABI_API int epcd_category_handle_default_condition(const epcd_category_handle *handle, epcd_error_value value,
    epcd_domain_id *condition_domain, epcd_error_value *condition_value);
EPCD_CABI_API int epcd_category_handle_equivalent(
    const epcd_category_handle *handle, epcd_error_value value, epcd_error_condition condition);

#ifdef __cplusplus
}
#endif

#endif /* SKL_EPCD_CABI_REGISTRY_H */
