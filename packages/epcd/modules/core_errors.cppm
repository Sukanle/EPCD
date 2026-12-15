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

#include <SKL/EPCD/Macros.h>

export module skl.epcd:core.errors;

import std.compat;
import :condition;
import :domain;
import :static_domain;

// EPCD's own domain. These codes describe the identity protocol itself and are
// available even when no provider or plugin is loaded.
export namespace skl::epcd {

EPCD_DEFINE_STATIC_DOMAIN(CoreError, domain::core, "EPCD", EPCD_CORE_ERROR_LIST);

}   // namespace skl::epcd
