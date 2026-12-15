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

export module skl.epcd:static_category;

import std.compat;
import :provider;
import :static_domain;

export namespace skl::epcd {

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
