#ifndef SKL_EPCD_CABI_ALLOCATOR_H
#define SKL_EPCD_CABI_ALLOCATOR_H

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
 * Process-wide allocator ABI.
 *
 * EPCD routes registry entries and category handles through this table. A host
 * that wants its own memory domain installs one table before EPCD performs its
 * first allocation. The default delegates to the platform aligned allocator.
 *
 * The adapter owns the allocation policy, alignment handling, thread safety
 * and the lifetime of `context`. EPCD guarantees only:
 *   * `set` is accepted once, before the first allocation;
 *   * every pointer returned by `allocate` is handed back to `deallocate`
 *     exactly once, with the same `context`;
 *   * `size` is non-zero and `align` is a power of two >= sizeof(void *).
 */

#include <stddef.h>
#include <stdint.h>

#include "SKL/EPCD/CABI/Export.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EPCD_ALLOCATOR_ABI_VERSION 1U

typedef enum epcd_allocator_result {
    EPCD_ALLOCATOR_OK = 0,
    EPCD_ALLOCATOR_INVALID = 1,
    EPCD_ALLOCATOR_ALREADY_SET = 2,
    EPCD_ALLOCATOR_TOO_LATE = 3,
} epcd_allocator_result;

typedef struct epcd_allocator {
    uint32_t abi_version;
    uint32_t struct_size;
    void *context;
    void *(*allocate)(void *context, size_t size, size_t align);
    void (*deallocate)(void *context, void *ptr);
} epcd_allocator;

/* Installs the process-wide table. Must be called before any EPCD allocation. */
EPCD_CABI_API epcd_allocator_result epcd_allocator_set(const epcd_allocator *allocator);

/* The installed table, or NULL when the default allocator is in use. */
EPCD_CABI_API const epcd_allocator *epcd_allocator_get(void);

/* Allocation entry points used by the EPCD C ABI. `align` is clamped to at
 * least sizeof(void*) and rounded up to a power of two. */
EPCD_CABI_API void *epcd_allocator_alloc(size_t size, size_t align);
EPCD_CABI_API void epcd_allocator_free(void *ptr);

#ifdef __cplusplus
}
#endif

#endif /* SKL_EPCD_CABI_ALLOCATOR_H */
