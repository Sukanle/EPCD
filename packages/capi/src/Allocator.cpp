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

#include <SKL/EPCD/CABI/Allocator.h>

#include <atomic>
#include <stdlib.h>
#include <thread>

#if defined(_WIN32)
#  include <malloc.h>
#endif

namespace {

enum : uint32_t {
    allocator_unset = 0,
    allocator_setting = 1,
    allocator_ready = 2,
    allocator_sealed_default = 3,
};

std::atomic<uint32_t> g_allocator_state{allocator_unset};
epcd_allocator g_allocator{};

size_t normalize_alignment(size_t align) noexcept {
    if (align < sizeof(void *)) align = sizeof(void *);
    size_t power = sizeof(void *);
    while (power < align)
        power <<= 1;
    return power;
}

void *default_allocate(size_t size, size_t align) noexcept {
    if (size == 0) size = 1;
    align = normalize_alignment(align);
#if defined(_WIN32)
    return _aligned_malloc(size, align);
#else
    void *memory = nullptr;
    if (posix_memalign(&memory, align, size) != 0) return nullptr;
    return memory;
#endif
}

void default_deallocate(void *ptr) noexcept {
    if (ptr == nullptr) return;
#if defined(_WIN32)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

uint32_t allocator_state() noexcept { return g_allocator_state.load(std::memory_order_acquire); }

bool seal_default(uint32_t &state) noexcept {
    return g_allocator_state.compare_exchange_strong(
        state, static_cast<uint32_t>(allocator_sealed_default), std::memory_order_acq_rel, std::memory_order_acquire);
}

}   // namespace

extern "C" {

epcd_allocator_result epcd_allocator_set(const epcd_allocator *allocator) {
    if (allocator == nullptr
        || allocator->abi_version != EPCD_ALLOCATOR_ABI_VERSION
        || allocator->struct_size < sizeof(epcd_allocator)
        || allocator->allocate == nullptr
        || allocator->deallocate == nullptr)
        return EPCD_ALLOCATOR_INVALID;

    uint32_t expected = allocator_unset;
    if (!g_allocator_state.compare_exchange_strong(
            expected, static_cast<uint32_t>(allocator_setting), std::memory_order_acq_rel, std::memory_order_acquire)) {
        if (expected == allocator_ready || expected == allocator_setting) return EPCD_ALLOCATOR_ALREADY_SET;
        return EPCD_ALLOCATOR_TOO_LATE;
    }

    g_allocator = *allocator;
    g_allocator_state.store(static_cast<uint32_t>(allocator_ready), std::memory_order_release);
    return EPCD_ALLOCATOR_OK;
}

const epcd_allocator *epcd_allocator_get(void) { return allocator_state() == allocator_ready ? &g_allocator : nullptr; }

void *epcd_allocator_alloc(size_t size, size_t align) {
    uint32_t state = allocator_state();
    for (;;) {
        if (state == allocator_ready) return g_allocator.allocate(g_allocator.context, size, align);
        if (state == allocator_sealed_default) return default_allocate(size, align);
        if (state == allocator_setting) {
            std::this_thread::yield();
            state = allocator_state();
            continue;
        }
        if (seal_default(state)) return default_allocate(size, align);
    }
}

void epcd_allocator_free(void *ptr) {
    if (ptr == nullptr) return;
    uint32_t state = allocator_state();
    while (state == allocator_setting) {
        std::this_thread::yield();
        state = allocator_state();
    }
    if (state == allocator_ready)
        g_allocator.deallocate(g_allocator.context, ptr);
    else
        default_deallocate(ptr);
}

}   // extern "C"
