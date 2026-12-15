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

static void *test_allocate(void *context, size_t size, size_t align) {
    (void)context;
    (void)align;
    return malloc(size);
}

static void test_deallocate(void *context, void *ptr) {
    (void)context;
    free(ptr);
}

int main(void) {
    /* A default allocation seals the default allocator: installing a table
     * afterwards must report TOO_LATE instead of mixing allocation policies. */
    void *memory = epcd_allocator_alloc(16, 8);
    if (memory == NULL) return 1;
    epcd_allocator_free(memory);

    const epcd_allocator allocator = {
        EPCD_ALLOCATOR_ABI_VERSION,
        sizeof(epcd_allocator),
        NULL,
        &test_allocate,
        &test_deallocate,
    };

    if (epcd_allocator_set(&allocator) != EPCD_ALLOCATOR_TOO_LATE) return 2;
    if (epcd_allocator_get() != NULL) return 3;
    return 0;
}
