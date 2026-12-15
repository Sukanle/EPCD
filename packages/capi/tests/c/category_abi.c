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

#include <SKL/EPCD/CABI/Category.h>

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
    int failures = 0;
    char buffer[64] = {};

    epcd_error_category_provider provider = {};
    if (!epcd_static_category_provider(&domain, &provider)) return 1;

    epcd_category_ref ref = {};
    if (!epcd_category_ref_bind(&ref, provider)) return 2;
    if (!epcd_category_ref_valid(&ref)) return 3;

    if (epcd_category_ref_name(&ref, buffer, sizeof(buffer)) != 4 || strcmp(buffer, "TEST") != 0) return 4;
    if (epcd_category_ref_message(&ref, 1, buffer, sizeof(buffer)) != strlen("Operation timed out")
        || strcmp(buffer, "Operation timed out") != 0)
        return 5;

    epcd_domain_id condition_domain = 0;
    epcd_error_value condition_value = 0;
    if (!epcd_category_ref_default_condition(&ref, 1, &condition_domain, &condition_value)) return 6;
    if (condition_domain != EPCD_DOMAIN_CONDITION || condition_value != EPCD_CONDITION_timed_out) return 7;

    const epcd_error_condition condition = {EPCD_DOMAIN_CONDITION, EPCD_CONDITION_timed_out};
    if (!epcd_category_ref_equivalent(&ref, 1, condition)) return 8;

    const epcd_error error = {domain.descriptor.domain, 2};
    if (epcd_category_ref_describe(&ref, error, buffer, sizeof(buffer)) != strlen("Permission denied")) return 9;
    if (strcmp(buffer, "Permission denied") != 0) return 10;

    const epcd_error invalid = {0, 1};
    if (epcd_category_ref_describe(&ref, invalid, buffer, sizeof(buffer)) != 0) return 11;

    if (epcd_write_text("hello", buffer, 3) != 5 || strcmp(buffer, "he") != 0) return 12;
    if (epcd_format_error_code(error, buffer, sizeof(buffer)) != strlen("domain 0x2000000000000000 code 2")) return 13;
    if (strcmp(buffer, "domain 0x2000000000000000 code 2") != 0) return 14;

    return failures;
}
