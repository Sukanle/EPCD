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
#ifndef SKL_EPCD_PROVIDER_STATIC_CATEGORY_H
#define SKL_EPCD_PROVIDER_STATIC_CATEGORY_H

#include "SKL/EPCD/Core/StaticDomain.h"
#include "SKL/EPCD/Provider/ErrorCategory.h"

// Adapts an X-macro static domain to the provider ABI. The adapter is a single
// shared vtable; each StaticCategory carries only a pointer to its immutable
// domain table, so no allocation or per-instance function table is required.

namespace skl::epcd {

class StaticCategory final {
public:
    // The descriptor must have static storage duration: the provider keeps a
    // pointer to it and never copies the table.
    explicit constexpr StaticCategory(const StaticDomainDescriptor &domain) noexcept
        : _domain(&domain) {}

    [[nodiscard]] ErrorCategoryProvider provider() const noexcept;
    [[nodiscard]] ErrorCategoryRef ref() const noexcept;

private:
    const StaticDomainDescriptor *_domain;
};

}   // namespace skl::epcd

#endif   // SKL_EPCD_PROVIDER_STATIC_CATEGORY_H
