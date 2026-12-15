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

// EPCD core: stable error identity, static domains and the provider ABI.
// The module is ABIX-free by design. The ABIX adapter lives in
// skl.epcd.interface (package skl.epcd.interface).

export module skl.epcd;

export import :domain;
export import :condition;
export import :error;
export import :status;
export import :result;
export import :erased;
export import :static_domain;
export import :core.errors;
export import :provider;
export import :static_category;
