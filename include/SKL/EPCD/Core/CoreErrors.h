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
#ifndef SKL_EPCD_CORE_CORE_ERRORS_H
#define SKL_EPCD_CORE_CORE_ERRORS_H

#include "SKL/EPCD/Core/StaticDomain.h"

// EPCD's own domain. These codes describe the identity protocol itself and are
// available even when no provider or plugin is loaded.

#define EPCD_CORE_ERROR_LIST(X)                                                                              \
    X(success, 0, "Success", ::skl::epcd::GenericCondition::none)                                            \
    X(invalid_domain, 1, "Invalid error domain", ::skl::epcd::GenericCondition::invalid_argument)            \
    X(unknown_domain, 2, "Unknown error domain", ::skl::epcd::GenericCondition::unknown)                     \
    X(unknown_error, 3, "Unknown error code", ::skl::epcd::GenericCondition::unknown)                        \
    X(unsupported_version, 4, "Unsupported error-domain protocol version",                                   \
        ::skl::epcd::GenericCondition::not_supported)                                                        \
    X(duplicate_domain, 5, "Error domain is already registered", ::skl::epcd::GenericCondition::file_exists) \
    X(domain_mismatch, 6, "Provider does not match the requested error domain",                              \
        ::skl::epcd::GenericCondition::invalid_argument)                                                     \
    X(provider_unavailable, 7, "Error-category provider is unavailable", ::skl::epcd::GenericCondition::not_connected)

namespace skl::epcd {

EPCD_DEFINE_STATIC_DOMAIN(CoreError, domain::core, "EPCD", EPCD_CORE_ERROR_LIST);

}   // namespace skl::epcd

#endif   // SKL_EPCD_CORE_CORE_ERRORS_H
