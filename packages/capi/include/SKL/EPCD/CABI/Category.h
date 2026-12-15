#ifndef SKL_EPCD_CABI_CATEGORY_H
#define SKL_EPCD_CABI_CATEGORY_H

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

/* EPCD stable C ABI: provider dispatch, text and static categories. */

#include <stdint.h>

#include "SKL/EPCD/CABI/Types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Copies `text` into a caller-owned UTF-8 buffer and returns the full length
 * in bytes, excluding the NUL. Capacity includes the NUL. */
EPCD_CABI_API uint32_t epcd_write_text(const char *text, char *buffer, uint32_t capacity);

/* Stable numeric fallback for an error that has no live provider. */
EPCD_CABI_API uint32_t epcd_format_error_code(epcd_error error, char *buffer, uint32_t capacity);

/* Adapts a static domain descriptor to the provider contract. The descriptor
 * must have static storage duration; returns 1 on success. */
EPCD_CABI_API int epcd_static_category_provider(
    const epcd_static_domain_descriptor *domain, epcd_error_category_provider *out);

/* A validated, non-owning category handle. */
typedef struct epcd_category_ref {
    epcd_error_category_provider provider;
    epcd_domain_descriptor descriptor;
    uint32_t valid;
} epcd_category_ref;

EPCD_CABI_API int epcd_category_ref_bind(epcd_category_ref *ref, epcd_error_category_provider provider);
EPCD_CABI_API int epcd_category_ref_valid(const epcd_category_ref *ref);
EPCD_CABI_API void epcd_category_ref_descriptor(const epcd_category_ref *ref, epcd_domain_descriptor *out);
EPCD_CABI_API epcd_domain_id epcd_category_ref_domain_id(const epcd_category_ref *ref);
EPCD_CABI_API uint32_t epcd_category_ref_name(const epcd_category_ref *ref, char *buffer, uint32_t capacity);
EPCD_CABI_API uint32_t epcd_category_ref_message(
    const epcd_category_ref *ref, epcd_error_value value, char *buffer, uint32_t capacity);
EPCD_CABI_API int epcd_category_ref_default_condition(const epcd_category_ref *ref, epcd_error_value value,
    epcd_domain_id *condition_domain, epcd_error_value *condition_value);
EPCD_CABI_API int epcd_category_ref_equivalent(
    const epcd_category_ref *ref, epcd_error_value value, epcd_error_condition condition);
EPCD_CABI_API uint32_t epcd_category_ref_describe(
    const epcd_category_ref *ref, epcd_error error, char *buffer, uint32_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* SKL_EPCD_CABI_CATEGORY_H */
