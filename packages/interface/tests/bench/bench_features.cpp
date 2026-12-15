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

#include "bench_compat.hpp"

import std.compat;
import skl.epcd.test.support;
import mcpplibs.mtest;
import skl.epcd;
import skl.epcd.interface;
import skl.abix.interface;
import skl.abix.model;

namespace benchmark = skl::epcd::test::bench;

// Feature-boundary benchmarks: provider dispatch, registry/lease, ABIX proxy,
// ErasedError accessors and cross-module error identity. These are the costs
// that sit outside the 4B/16B propagation hot path.

namespace {

using namespace skl::epcd;
using namespace skl::epcd::iface;
namespace poly = skl::abix::poly;

#define FEATURE_ERRORS(X)                                                       \
    X(first, 1, "feature failure 1", GenericCondition::io_error)                \
    X(second, 2, "feature failure 2", GenericCondition::timed_out)              \
    X(third, 3, "feature failure 3", GenericCondition::permission_denied)       \
    X(fourth, 4, "feature failure 4", GenericCondition::invalid_argument)       \
    X(fifth, 5, "feature failure 5", GenericCondition::not_enough_memory)       \
    X(sixth, 6, "feature failure 6", GenericCondition::device_or_resource_busy) \
    X(seventh, 7, "feature failure 7", GenericCondition::not_supported)         \
    X(eighth, 8, "feature failure 8", GenericCondition::unknown)

EPCD_DEFINE_STATIC_DOMAIN(FeatureError, ::skl::epcd::domain::usr_party_begin + 0X321, "FEATURE", FEATURE_ERRORS);

inline constexpr ErrorValue last_value = static_cast<ErrorValue>(FeatureError::eighth);
inline constexpr Error feature_error = make_error(FeatureError::first);
inline constexpr ErrorCondition feature_condition = make_condition(GenericCondition::io_error);
inline constexpr DomainId unregistered_domain = ::skl::epcd::domain::usr_party_begin + 0X322;
inline constexpr auto feature_concrete_type = skl::abix::model::canonical_type_id("EPCD.FeatureCategory");

const StaticCategory &feature_category() {
    static const StaticCategory category{FeatureError_domain};
    return category;
}

const ErasedError &feature_erased() {
    static const ErasedError error = make_basic_error(FeatureError::eighth).erase_erased();
    return error;
}

struct StaticRegistry final {
    CategoryRegistry<16> registry;

    StaticRegistry() {
        if (registry.add_static(FeatureError_domain) != CategoryStatus::ok) std::abort();
    }
};

struct DynamicRegistry final {
    poly::ModuleControl control;
    CategoryRegistry<16> registry;
    ErrorCategoryProvider provider;

    explicit DynamicRegistry(bool register_initial = true)
        : provider(feature_category().provider()) {
        control.id = poly::next_module_instance_id();
        if (!poly::activate_module(control)) std::abort();
        if (register_initial && registry.add(CategoryRegistration{provider, &control}) != CategoryStatus::ok)
            std::abort();
    }

    ~DynamicRegistry() {
        registry.remove(FeatureError_domain.descriptor.domain);
        poly::begin_unload(control);
        poly::wait_for_idle(control);
        poly::mark_unloaded(control);
    }
};

struct ActiveModule final {
    poly::ModuleControl control;

    ActiveModule() {
        control.id = poly::next_module_instance_id();
        if (!poly::activate_module(control)) std::abort();
    }

    ~ActiveModule() {
        poly::begin_unload(control);
        poly::wait_for_idle(control);
        poly::mark_unloaded(control);
    }
};

struct DirectProxy final {
    iface::ErrorCategoryProxy proxy;
    ErrorCategoryProvider provider = feature_category().provider();

    DirectProxy() {
        if (!proxy.bind_provider(provider).ok()) std::abort();
    }
};

struct CatalogProxy final {
    poly::InterfaceCatalog<4> catalog;
    iface::ErrorCategoryProxy proxy;
    ErrorCategoryProvider provider = feature_category().provider();

    CatalogProxy() {
        if (!catalog.add(iface::make_error_category_implementation(feature_concrete_type)).ok()) std::abort();
        if (!proxy.bind(catalog, &provider, feature_concrete_type).ok()) std::abort();
    }
};

EPCD_BENCH_NOINLINE inline Error cross_module_error(Error error) noexcept { return error; }

template<class T>
inline void keep(T &value) noexcept {
    benchmark::DoNotOptimize(value);
}

void BM_write_text(benchmark::State &state) {
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = write_text("feature failure 8", buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_write_text);

void BM_direct_message(benchmark::State &state) {
    const ErrorValue value = static_cast<ErrorValue>(state.range(0));
    for (auto _ : state) {
        const char *text = skl::epcd::message(FeatureError_domain, value);
        keep(text);
    }
}
BENCHMARK(BM_direct_message)->Arg(last_value);

void BM_ref_bind(benchmark::State &state) {
    const ErrorCategoryProvider provider = feature_category().provider();
    for (auto _ : state) {
        ErrorCategoryRef ref;
        bool bound = ref.bind(provider);
        keep(bound);
        keep(ref);
    }
}
BENCHMARK(BM_ref_bind);

void BM_ref_name(benchmark::State &state) {
    const ErrorCategoryRef ref{feature_category().provider()};
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = ref.name(buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_ref_name);

void BM_ref_message_size(benchmark::State &state) {
    const ErrorCategoryRef ref{feature_category().provider()};
    for (auto _ : state) {
        uint32_t length = ref.message(last_value, nullptr, 0);
        keep(length);
    }
}
BENCHMARK(BM_ref_message_size);

void BM_ref_message_copy(benchmark::State &state) {
    const ErrorCategoryRef ref{feature_category().provider()};
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = ref.message(last_value, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_ref_message_copy);

void BM_ref_default_condition(benchmark::State &state) {
    const ErrorCategoryRef ref{feature_category().provider()};
    for (auto _ : state) {
        ErrorCondition condition = ref.default_condition(last_value);
        keep(condition);
    }
}
BENCHMARK(BM_ref_default_condition);

void BM_ref_equivalent(benchmark::State &state) {
    const ErrorCategoryRef ref{feature_category().provider()};
    for (auto _ : state) {
        bool equivalent = ref.equivalent(last_value, feature_condition);
        keep(equivalent);
    }
}
BENCHMARK(BM_ref_equivalent);

void BM_ref_describe(benchmark::State &state) {
    const ErrorCategoryRef ref{feature_category().provider()};
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = ref.describe(feature_error, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_ref_describe);

void BM_erased_name(benchmark::State &state) {
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = feature_erased().name(buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_erased_name);

void BM_erased_message(benchmark::State &state) {
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = feature_erased().message(buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_erased_message);

void BM_erased_condition(benchmark::State &state) {
    for (auto _ : state) {
        ErrorCondition condition = feature_erased().condition();
        keep(condition);
    }
}
BENCHMARK(BM_erased_condition);

void BM_erased_equivalent(benchmark::State &state) {
    for (auto _ : state) {
        bool equivalent = feature_erased().equivalent(feature_condition);
        keep(equivalent);
    }
}
BENCHMARK(BM_erased_equivalent);

void BM_erased_to_error(benchmark::State &state) {
    for (auto _ : state) {
        Error error = feature_erased().to_error();
        keep(error);
    }
}
BENCHMARK(BM_erased_to_error);

void BM_format_error_code(benchmark::State &state) {
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = iface::format_error_code(feature_error, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_format_error_code);

void BM_registry_contains(benchmark::State &state) {
    StaticRegistry fixture;
    for (auto _ : state) {
        bool contains = fixture.registry.contains(FeatureError_domain.descriptor.domain);
        keep(contains);
    }
}
BENCHMARK(BM_registry_contains);

void BM_registry_acquire_static(benchmark::State &state) {
    StaticRegistry fixture;
    for (auto _ : state) {
        CategoryHandle handle;
        CategoryStatus status = fixture.registry.acquire(FeatureError_domain.descriptor.domain, handle);
        keep(status);
        keep(handle);
    }
}
BENCHMARK(BM_registry_acquire_static);

void BM_registry_acquire_dynamic(benchmark::State &state) {
    DynamicRegistry fixture;
    for (auto _ : state) {
        CategoryHandle handle;
        CategoryStatus status = fixture.registry.acquire(FeatureError_domain.descriptor.domain, handle);
        keep(status);
        keep(handle);
    }
}
BENCHMARK(BM_registry_acquire_dynamic);

void BM_registry_describe_static(benchmark::State &state) {
    StaticRegistry fixture;
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = fixture.registry.describe(feature_error, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_registry_describe_static);

void BM_registry_describe_dynamic(benchmark::State &state) {
    DynamicRegistry fixture;
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = fixture.registry.describe(feature_error, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_registry_describe_dynamic);

void BM_registry_describe_fallback(benchmark::State &state) {
    CategoryRegistry<16> registry;
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = registry.describe(feature_error, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_registry_describe_fallback);

void BM_registry_miss(benchmark::State &state) {
    StaticRegistry fixture;
    for (auto _ : state) {
        CategoryHandle handle;
        CategoryStatus status = fixture.registry.acquire(unregistered_domain, handle);
        keep(status);
        keep(handle);
    }
}
BENCHMARK(BM_registry_miss);

void BM_registry_add_remove_static(benchmark::State &state) {
    CategoryRegistry<16> registry;
    for (auto _ : state) {
        CategoryStatus added = registry.add_static(FeatureError_domain);
        keep(added);
        CategoryStatus removed = registry.remove(FeatureError_domain.descriptor.domain);
        keep(removed);
    }
}
BENCHMARK(BM_registry_add_remove_static);

void BM_registry_add_remove_dynamic(benchmark::State &state) {
    DynamicRegistry fixture(false);
    for (auto _ : state) {
        CategoryStatus added = fixture.registry.add(CategoryRegistration{fixture.provider, &fixture.control});
        keep(added);
        CategoryStatus removed = fixture.registry.remove(FeatureError_domain.descriptor.domain);
        keep(removed);
    }
}
BENCHMARK(BM_registry_add_remove_dynamic);

void BM_proxy_bind_provider(benchmark::State &state) {
    const ErrorCategoryProvider provider = feature_category().provider();
    for (auto _ : state) {
        iface::ErrorCategoryProxy proxy;
        bool bound = proxy.bind_provider(provider).ok();
        keep(bound);
        keep(proxy);
    }
}
BENCHMARK(BM_proxy_bind_provider);

void BM_proxy_message(benchmark::State &state) {
    DirectProxy fixture;
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = fixture.proxy.message(last_value, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_proxy_message);

void BM_proxy_describe(benchmark::State &state) {
    DirectProxy fixture;
    char buffer[64] = {};
    for (auto _ : state) {
        uint32_t length = fixture.proxy.describe(feature_error, buffer, sizeof(buffer));
        keep(length);
        keep(buffer[0]);
    }
}
BENCHMARK(BM_proxy_describe);

void BM_proxy_default_condition(benchmark::State &state) {
    DirectProxy fixture;
    for (auto _ : state) {
        ErrorCondition condition = fixture.proxy.default_condition(last_value);
        keep(condition);
    }
}
BENCHMARK(BM_proxy_default_condition);

void BM_proxy_equivalent(benchmark::State &state) {
    DirectProxy fixture;
    for (auto _ : state) {
        bool equivalent = fixture.proxy.equivalent(last_value, feature_condition);
        keep(equivalent);
    }
}
BENCHMARK(BM_proxy_equivalent);

void BM_catalog_find(benchmark::State &state) {
    CatalogProxy fixture;
    for (auto _ : state) {
        auto *implementation = fixture.catalog.find(feature_concrete_type, iface::ErrorCategoryTraits::id);
        keep(implementation);
    }
}
BENCHMARK(BM_catalog_find);

void BM_proxy_bind_catalog(benchmark::State &state) {
    CatalogProxy fixture;
    for (auto _ : state) {
        iface::ErrorCategoryProxy proxy;
        bool bound = proxy.bind(fixture.catalog, &fixture.provider, feature_concrete_type).ok();
        keep(bound);
        keep(proxy);
    }
}
BENCHMARK(BM_proxy_bind_catalog);

void BM_cross_module_error_copy(benchmark::State &state) {
    for (auto _ : state) {
        Error copied = cross_module_error(feature_error);
        keep(copied);
    }
}
BENCHMARK(BM_cross_module_error_copy);

void BM_module_lease_acquire(benchmark::State &state) {
    ActiveModule module;
    for (auto _ : state) {
        poly::ModuleLease lease = poly::acquire_lease(module.control);
        bool valid = lease.valid();
        keep(valid);
    }
}
BENCHMARK(BM_module_lease_acquire);

}   // namespace

EPCD_BENCH_SUITE(features);
