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

#include <limits>
#include <stdio.h>
#include <string.h>

namespace {

constexpr uint64_t domain_owner_mask = 0XF000000000000000ULL;
constexpr uint64_t domain_module_mask = 0X0FFF000000000000ULL;
constexpr unsigned domain_owner_shift = 60;
constexpr uint64_t owner_epcd = 0;
constexpr uint64_t owner_skl = 1;
constexpr uint64_t owner_user_begin = 2;

constexpr uint64_t domain_owner(uint64_t id) noexcept { return (id & domain_owner_mask) >> domain_owner_shift; }
constexpr bool valid_domain(uint64_t id) noexcept { return id != 0; }
constexpr bool epcd_domain(uint64_t id) noexcept { return valid_domain(id) && domain_owner(id) == owner_epcd; }
constexpr bool skl_domain(uint64_t id) noexcept { return valid_domain(id) && domain_owner(id) == owner_skl; }
constexpr bool user_domain(uint64_t id) noexcept { return valid_domain(id) && domain_owner(id) >= owner_user_begin; }

bool descriptor_valid(const epcd_domain_descriptor &descriptor) noexcept {
    return (epcd_domain(descriptor.domain) && descriptor.domain != EPCD_DOMAIN_STATUS)
        || skl_domain(descriptor.domain)
        || user_domain(descriptor.domain);
}

void unknown_condition(epcd_domain_id *domain, epcd_error_value *value) noexcept {
    if (domain != nullptr) *domain = EPCD_DOMAIN_CONDITION;
    if (value != nullptr) *value = EPCD_CONDITION_unknown;
}

const epcd_static_error_info *find_error(const epcd_static_domain_descriptor *domain, epcd_error_value value) noexcept {
    if (domain == nullptr || domain->errors == nullptr) return nullptr;
    for (uint32_t i = 0; i < domain->error_count; ++i) {
        if (domain->errors[i].value == value) return &domain->errors[i];
    }
    return nullptr;
}

void static_descriptor(const void *self, epcd_domain_descriptor *out) noexcept {
    if (out == nullptr) return;
    const auto *domain = static_cast<const epcd_static_domain_descriptor *>(self);
    *out = domain != nullptr ? domain->descriptor : epcd_domain_descriptor{};
}

uint32_t static_name(const void *self, char *buffer, uint32_t capacity) noexcept {
    const auto *domain = static_cast<const epcd_static_domain_descriptor *>(self);
    return epcd_write_text(domain != nullptr ? domain->name : nullptr, buffer, capacity);
}

uint32_t static_message(const void *self, epcd_error_value value, char *buffer, uint32_t capacity) noexcept {
    const auto *domain = static_cast<const epcd_static_domain_descriptor *>(self);
    const epcd_static_error_info *info = find_error(domain, value);
    return epcd_write_text(info != nullptr ? info->message : nullptr, buffer, capacity);
}

int static_default_condition(const void *self, epcd_error_value value, epcd_domain_id *condition_domain,
    epcd_error_value *condition_value) noexcept {
    const auto *domain = static_cast<const epcd_static_domain_descriptor *>(self);
    const epcd_static_error_info *info = find_error(domain, value);
    if (info == nullptr) {
        unknown_condition(condition_domain, condition_value);
        return 0;
    }
    if (condition_domain != nullptr) *condition_domain = EPCD_DOMAIN_CONDITION;
    if (condition_value != nullptr) *condition_value = info->condition;
    return 1;
}

int static_equivalent(const void *self, epcd_error_value value, epcd_domain_id condition_domain,
    epcd_error_value condition_value) noexcept {
    const auto *domain = static_cast<const epcd_static_domain_descriptor *>(self);
    const epcd_static_error_info *info = find_error(domain, value);
    return info != nullptr && condition_domain == EPCD_DOMAIN_CONDITION && condition_value == info->condition;
}

const epcd_error_category_vtable static_vtable{
    sizeof(epcd_error_category_vtable),
    EPCD_ERROR_CATEGORY_PROVIDER_VERSION,
    &static_descriptor,
    &static_name,
    &static_message,
    &static_default_condition,
    &static_equivalent,
};

}   // namespace

extern "C" {

uint32_t epcd_write_text(const char *text, char *buffer, uint32_t capacity) {
    if (text == nullptr) text = "";

    const size_t length = strlen(text);
    const uint32_t required = length > std::numeric_limits<uint32_t>::max() ? std::numeric_limits<uint32_t>::max()
                                                                            : static_cast<uint32_t>(length);

    if (buffer != nullptr && capacity > 0) {
        const size_t writable = length < static_cast<size_t>(capacity - 1) ? length : static_cast<size_t>(capacity - 1);
        if (writable > 0) memcpy(buffer, text, writable);
        buffer[writable] = '\0';
    }
    return required;
}

uint32_t epcd_format_error_code(epcd_error error, char *buffer, uint32_t capacity) {
    if (error.domain == 0 || error.domain == EPCD_DOMAIN_STATUS || error.value == 0) {
        if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
        return 0;
    }

    const uint32_t limit = buffer != nullptr ? capacity : 0;
    const int written = snprintf(buffer, limit, "domain 0x%016llx code %d",
        static_cast<unsigned long long>(error.domain), static_cast<int>(error.value));
    if (written < 0) {
        if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
        return 0;
    }
    return static_cast<uint32_t>(written);
}

int epcd_static_category_provider(const epcd_static_domain_descriptor *domain, epcd_error_category_provider *out) {
    if (out == nullptr) return 0;
    out->vtable = nullptr;
    out->self = nullptr;
    if (domain == nullptr) return 0;
    out->vtable = &static_vtable;
    out->self = domain;
    return 1;
}

int epcd_category_ref_bind(epcd_category_ref *ref, epcd_error_category_provider provider) {
    if (ref == nullptr) return 0;
    ref->provider = epcd_error_category_provider{};
    ref->descriptor = epcd_domain_descriptor{};
    ref->valid = 0;

    const epcd_error_category_vtable *vtable = provider.vtable;
    if (vtable == nullptr || provider.self == nullptr) return 0;
    if (vtable->size < sizeof(epcd_error_category_vtable) || vtable->version != EPCD_ERROR_CATEGORY_PROVIDER_VERSION)
        return 0;
    if (vtable->descriptor == nullptr
        || vtable->name == nullptr
        || vtable->message == nullptr
        || vtable->default_condition == nullptr
        || vtable->equivalent == nullptr)
        return 0;

    epcd_domain_descriptor descriptor{};
    vtable->descriptor(provider.self, &descriptor);
    if (!descriptor_valid(descriptor)) return 0;

    ref->provider = provider;
    ref->descriptor = descriptor;
    ref->valid = 1;
    return 1;
}

int epcd_category_ref_valid(const epcd_category_ref *ref) { return ref != nullptr && ref->valid != 0; }

void epcd_category_ref_descriptor(const epcd_category_ref *ref, epcd_domain_descriptor *out) {
    if (out == nullptr) return;
    *out = ref != nullptr ? ref->descriptor : epcd_domain_descriptor{};
}

epcd_domain_id epcd_category_ref_domain_id(const epcd_category_ref *ref) {
    return ref != nullptr ? ref->descriptor.domain : EPCD_DOMAIN_INVALID;
}

uint32_t epcd_category_ref_name(const epcd_category_ref *ref, char *buffer, uint32_t capacity) {
    if (ref == nullptr || ref->valid == 0) return 0;
    return ref->provider.vtable->name(ref->provider.self, buffer, capacity);
}

uint32_t epcd_category_ref_message(
    const epcd_category_ref *ref, epcd_error_value value, char *buffer, uint32_t capacity) {
    if (ref == nullptr || ref->valid == 0) return 0;
    return ref->provider.vtable->message(ref->provider.self, value, buffer, capacity);
}

int epcd_category_ref_default_condition(const epcd_category_ref *ref, epcd_error_value value,
    epcd_domain_id *condition_domain, epcd_error_value *condition_value) {
    if (ref == nullptr || ref->valid == 0) {
        unknown_condition(condition_domain, condition_value);
        return 0;
    }

    const int mapped =
        ref->provider.vtable->default_condition(ref->provider.self, value, condition_domain, condition_value);
    if (!mapped) unknown_condition(condition_domain, condition_value);
    return mapped;
}

int epcd_category_ref_equivalent(const epcd_category_ref *ref, epcd_error_value value, epcd_error_condition condition) {
    if (ref == nullptr || ref->valid == 0) return 0;
    return ref->provider.vtable->equivalent(ref->provider.self, value, condition.domain, condition.value);
}

uint32_t epcd_category_ref_describe(const epcd_category_ref *ref, epcd_error error, char *buffer, uint32_t capacity) {
    if (ref == nullptr || ref->valid == 0) return 0;
    if (error.domain != ref->descriptor.domain || error.value == 0 || error.domain == 0) return 0;
    return ref->provider.vtable->message(ref->provider.self, error.value, buffer, capacity);
}

}   // extern "C"
