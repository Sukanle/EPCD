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

module;

#include <SKL/EPCD/CABI/Category.h>

module skl.epcd;

import std.compat;

namespace skl::epcd {

ErrorCategoryProvider StaticCategory::provider() const noexcept {
    epcd_error_category_provider provider{};
    if (!epcd_static_category_provider(reinterpret_cast<const epcd_static_domain_descriptor *>(_domain), &provider))
        return ErrorCategoryProvider{};
    return ErrorCategoryProvider{reinterpret_cast<const ErrorCategoryVTable *>(provider.vtable), provider.self};
}

ErrorCategoryRef StaticCategory::ref() const noexcept { return ErrorCategoryRef{provider()}; }

}   // namespace skl::epcd
