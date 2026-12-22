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
#include <stddef.h>

static const epcd_static_error_info errors[] = {
    {1, "failed", "Failed", EPCD_CONDITION_io_error},
};

static epcd_static_domain_descriptor domain_with_id(epcd_domain_id id) {
    const epcd_static_domain_descriptor domain = {
        {id, 0, EPCD_DOMAIN_DESCRIPTOR_VERSION, 0},
        "DOMAIN",
        errors,
        1,
    };
    return domain;
}

int main(void) {
    epcd_registry *registry = epcd_registry_create(8);
    if (registry == NULL) return 1;

    /* EPCD-owned identities are built in and are never provider domains. */
    const epcd_static_domain_descriptor epcd = domain_with_id(EPCD_DOMAIN_CORE);
    if (epcd_registry_add_static(registry, &epcd) != EPCD_CATEGORY_INVALID_REGISTRATION) return 2;

    const epcd_static_domain_descriptor skl = domain_with_id(0X1000000000000001ULL);
    if (epcd_registry_add_static(registry, &skl) != EPCD_CATEGORY_OK) return 3;

    /* Every owner from 2 through 15 is a user-defined namespace. */
    const epcd_static_domain_descriptor user3 = domain_with_id(0X3000000000000001ULL);
    if (epcd_registry_add_static(registry, &user3) != EPCD_CATEGORY_OK) return 4;

    const epcd_static_domain_descriptor user15 = domain_with_id(0XF000000000000001ULL);
    if (epcd_registry_add_static(registry, &user15) != EPCD_CATEGORY_OK) return 5;

    if (!epcd_registry_contains(registry, user3.descriptor.domain)) return 6;
    if (!epcd_registry_contains(registry, user15.descriptor.domain)) return 7;
    if (epcd_registry_contains(registry, epcd.descriptor.domain)) return 8;

    epcd_registry_destroy(registry);
    return 0;
}
