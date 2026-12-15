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

#include <SKL/EPCD/CABI/Registry.h>

#include <string.h>

static const epcd_static_error_info errors[] = {
    {1, "timeout", "Operation timed out",         EPCD_CONDITION_timed_out},
    {2,  "denied",   "Permission denied", EPCD_CONDITION_permission_denied},
};

static const epcd_static_domain_descriptor domain = {
    {0X2000000000000000ULL, 0, EPCD_DOMAIN_DESCRIPTOR_VERSION, 0},
    "TEST",
    errors,
    2,
};

int main(void) {
    epcd_registry *registry = epcd_registry_create(4);
    if (registry == NULL) return 1;

    if (epcd_registry_add_static(registry, &domain) != EPCD_CATEGORY_OK) return 2;
    if (epcd_registry_add_static(registry, &domain) != EPCD_CATEGORY_DUPLICATE_DOMAIN) return 3;
    if (epcd_registry_size(registry) != 1) return 4;

    epcd_category_handle *handle = NULL;
    if (epcd_registry_acquire(registry, domain.descriptor.domain, &handle) != EPCD_CATEGORY_OK) return 5;
    if (handle == NULL || !epcd_category_handle_valid(handle)) return 6;
    if (epcd_category_handle_instance_id(handle) == 0) return 7;
    if (epcd_category_handle_module_instance_id(handle) != 0) return 8;

    char buffer[64] = {};
    if (epcd_category_handle_message(handle, 1, buffer, sizeof(buffer)) != strlen("Operation timed out")) return 9;
    if (strcmp(buffer, "Operation timed out") != 0) return 10;

    const epcd_error error = {domain.descriptor.domain, 2};
    if (epcd_category_handle_describe(handle, error, buffer, sizeof(buffer)) != strlen("Permission denied")) return 11;
    if (strcmp(buffer, "Permission denied") != 0) return 12;

    epcd_domain_id condition_domain = 0;
    epcd_error_value condition_value = 0;
    if (!epcd_category_handle_default_condition(handle, 2, &condition_domain, &condition_value)) return 13;
    if (condition_domain != EPCD_DOMAIN_CONDITION || condition_value != EPCD_CONDITION_permission_denied) return 14;

    epcd_category_handle_release(handle);

    if (epcd_registry_describe(registry, error, buffer, sizeof(buffer)) != strlen("Permission denied")) return 15;
    if (strcmp(buffer, "Permission denied") != 0) return 16;

    if (epcd_registry_remove(registry, domain.descriptor.domain, 0) != EPCD_CATEGORY_OK) return 17;
    if (epcd_registry_size(registry) != 0) return 18;
    if (epcd_registry_contains(registry, domain.descriptor.domain)) return 19;

    epcd_registry_destroy(registry);
    return 0;
}
