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

int main(void) {
    if (epcd_allocator_set(NULL) != EPCD_ALLOCATOR_INVALID) return 1;
    if (epcd_allocator_get() != NULL) return 2;

    const epcd_allocator allocator = {
        EPCD_ALLOCATOR_ABI_VERSION,
        sizeof(epcd_allocator),
        NULL,
        &test_allocate,
        &test_deallocate,
    };

    if (epcd_allocator_set(&allocator) != EPCD_ALLOCATOR_OK) return 3;
    if (epcd_allocator_get() == NULL) return 4;
    if (epcd_allocator_set(&allocator) != EPCD_ALLOCATOR_ALREADY_SET) return 5;

    void *memory = epcd_allocator_alloc(64, 16);
    if (memory == NULL || allocations != 1) return 6;
    epcd_allocator_free(memory);
    if (deallocations != 1) return 7;

    return 0;
}
