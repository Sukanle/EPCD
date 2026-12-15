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

module skl.epcd.interface;

import std.compat;
import skl.abix.interface;
import skl.abix.error;
import skl.abix.model;

namespace skl::epcd::iface {

namespace {

[[nodiscard]] const ErrorCategoryProvider *category_provider(const void *self) noexcept {
    return static_cast<const ErrorCategoryProvider *>(self);
}

void abix_category_descriptor(const void *self, DomainDescriptor *out) noexcept {
    if (out == nullptr) return;
    *out = DomainDescriptor{};

    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->descriptor == nullptr) return;
    provider->vtable->descriptor(provider->self, out);
}

uint32_t abix_category_name(const void *self, char *buffer, uint32_t capacity) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->name == nullptr) return 0;
    return provider->vtable->name(provider->self, buffer, capacity);
}

uint32_t abix_category_message(const void *self, ErrorValue value, char *buffer, uint32_t capacity) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->message == nullptr) return 0;
    return provider->vtable->message(provider->self, value, buffer, capacity);
}

bool abix_category_default_condition(
    const void *self, ErrorValue value, DomainId *condition_domain, ErrorValue *condition_value) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->default_condition == nullptr)
        return false;
    return provider->vtable->default_condition(provider->self, value, condition_domain, condition_value);
}

bool abix_category_equivalent(
    const void *self, ErrorValue value, DomainId condition_domain, ErrorValue condition_value) noexcept {
    const ErrorCategoryProvider *provider = category_provider(self);
    if (provider == nullptr || provider->vtable == nullptr || provider->vtable->equivalent == nullptr) return false;
    return provider->vtable->equivalent(provider->self, value, condition_domain, condition_value);
}

}   // namespace

const ::skl::abix::poly::InterfaceMethod *error_category_methods() noexcept {
    // Function-local static: the entries call interface_entry(), which is not a
    // constant expression, so this avoids a cross-TU static-initialization
    // dependency.
    static const ::skl::abix::poly::InterfaceMethod methods[error_category_method_count] = {
        {       ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.descriptor],
         ::skl::abix::poly::interface_entry(&abix_category_descriptor),ErrorCategoryTraits::slots.descriptor, 0                                                                       },
        {             ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.name],
         ::skl::abix::poly::interface_entry(&abix_category_name),       ErrorCategoryTraits::slots.name, 0      },
        {          ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.message],
         ::skl::abix::poly::interface_entry(&abix_category_message),    ErrorCategoryTraits::slots.message, 0   },
        {ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.default_condition],
         ::skl::abix::poly::interface_entry(&abix_category_default_condition),
         ErrorCategoryTraits::slots.default_condition, 0                                                        },
        {       ErrorCategoryTraits::signatures[ErrorCategoryTraits::slots.equivalent],
         ::skl::abix::poly::interface_entry(&abix_category_equivalent), ErrorCategoryTraits::slots.equivalent, 0},
    };
    return methods;
}

::skl::abix::poly::InterfaceImplementation make_error_category_implementation(
    ::skl::abix::model::TypeId concrete_type, uint32_t flags) noexcept {
    return ::skl::abix::poly::InterfaceImplementation{ErrorCategoryTraits::id, concrete_type, error_category_methods(),
        error_category_method_count, ErrorCategoryTraits::version, flags};
}

::skl::abix::Status ErrorCategoryProxy::bind_provider(const ErrorCategoryProvider &provider) noexcept {
    if (!ErrorCategoryRef{provider}.valid()) return ::skl::abix::poly::InterfaceStatus::INVALID_TABLE;
    return this->bind_methods(ErrorCategoryTraits::id, ErrorCategoryTraits::version, error_category_methods(),
        error_category_method_count, const_cast<ErrorCategoryProvider *>(&provider));
}

DomainDescriptor ErrorCategoryProxy::descriptor() const noexcept {
    DomainDescriptor out{};
    if (!this->valid()) return out;
    this->template call<void (*)(const void *, DomainDescriptor *)>(ErrorCategoryTraits::slots.descriptor, &out);
    return out;
}

uint32_t ErrorCategoryProxy::name(char *buffer, uint32_t capacity) const noexcept {
    if (!this->valid()) return 0;
    return this->template call<uint32_t (*)(const void *, char *, uint32_t)>(
        ErrorCategoryTraits::slots.name, buffer, capacity);
}

uint32_t ErrorCategoryProxy::message(ErrorValue value, char *buffer, uint32_t capacity) const noexcept {
    if (!this->valid()) return 0;
    return this->template call<uint32_t (*)(const void *, ErrorValue, char *, uint32_t)>(
        ErrorCategoryTraits::slots.message, value, buffer, capacity);
}

DomainId ErrorCategoryProxy::domain_id() const noexcept { return descriptor().domain; }

uint32_t ErrorCategoryProxy::describe(Error error, char *buffer, uint32_t capacity) const noexcept {
    if (!this->valid() || !error.is_valid() || error.domain != domain_id()) return 0;
    return message(error.value, buffer, capacity);
}

bool ErrorCategoryProxy::default_condition(
    ErrorValue value, DomainId &condition_domain, ErrorValue &condition_value) const noexcept {
    condition_domain = invalid_domain;
    condition_value = 0;
    if (!this->valid()) return false;
    return this->template call<bool (*)(const void *, ErrorValue, DomainId *, ErrorValue *)>(
        ErrorCategoryTraits::slots.default_condition, value, &condition_domain, &condition_value);
}

ErrorCondition ErrorCategoryProxy::default_condition(ErrorValue value) const noexcept {
    DomainId condition_domain = invalid_domain;
    ErrorValue condition_value = 0;
    if (!default_condition(value, condition_domain, condition_value)) return make_condition(GenericCondition::unknown);
    return ErrorCondition{condition_domain, condition_value};
}

bool ErrorCategoryProxy::equivalent(ErrorValue value, ErrorCondition condition) const noexcept {
    if (!this->valid()) return false;
    return this->template call<bool (*)(const void *, ErrorValue, DomainId, ErrorValue)>(
        ErrorCategoryTraits::slots.equivalent, value, condition.domain, condition.value);
}

}   // namespace skl::epcd::iface
