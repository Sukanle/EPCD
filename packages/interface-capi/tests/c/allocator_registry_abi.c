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

#include <SKL/EPCD/CABI/Allocator.h>
#include <SKL/EPCD/CABI/Registry.h>

#include <stdlib.h>

static unsigned allocations;
static unsigned deallocations;

static void *test_allocate(void *context, size_t size, size_t align) {
    (void)context;
    (void)align;
    ++allocations;
    return malloc(size);
}

static void test_deallocate(void *context, void *ptr) {
    (void)context;
    ++deallocations;
    free(ptr);
}

static const epcd_static_error_info errors[] = {
    {1, "timeout", "Operation timed out", EPCD_CONDITION_timed_out},
};

static const epcd_static_domain_descriptor domain = {
    {0X2000000000000000ULL, 0, EPCD_DOMAIN_DESCRIPTOR_VERSION, 0},
    "TEST",
    errors,
    1,
};

int main(void) {
    const epcd_allocator allocator = {
        EPCD_ALLOCATOR_ABI_VERSION,
        sizeof(epcd_allocator),
        NULL,
        &test_allocate,
        &test_deallocate,
    };
    if (epcd_allocator_set(&allocator) != EPCD_ALLOCATOR_OK) return 1;

    epcd_registry *registry = epcd_registry_create(4);
    if (registry == NULL) return 2;
    if (epcd_registry_add_static(registry, &domain) != EPCD_CATEGORY_OK) return 3;

    epcd_category_handle *handle = NULL;
    if (epcd_registry_acquire(registry, domain.descriptor.domain, &handle) != EPCD_CATEGORY_OK) return 4;
    if (handle == NULL) return 5;
    epcd_category_handle_release(handle);

    epcd_registry_destroy(registry);

    if (allocations == 0) return 6;
    if (allocations != deallocations) return 7;
    return 0;
}
