#ifndef EPCD_BENCH_COMPAT_HPP
#define EPCD_BENCH_COMPAT_HPP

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

/*
 * Macros for the benchmark compatibility layer. This header contains macros
 * only; the declarations are exported by the `skl.epcd.test.support` module.
 *
 * Order rule: include this header in the global module fragment, then import
 * the module before using any macro:
 *
 *   module;
 *   #include "bench_compat.hpp"
 *
 *   import skl.epcd.test.support;
 */

#define BENCHMARK(fn) \
    static ::skl::epcd::test::bench::Registrar *_epcd_bench_reg_##fn = ::skl::epcd::test::bench::add(#fn, fn)

#define EPCD_BENCH_SUITE(name) ::mcpplibs::mtest::Bench name{#name, [] { ::skl::epcd::test::bench::run_all(); }};

#if defined(_MSC_VER)
#  define EPCD_BENCH_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#  define EPCD_BENCH_NOINLINE __attribute__((noinline))
#else
#  define EPCD_BENCH_NOINLINE
#endif

#if defined(_MSC_VER)
#  define EPCD_BENCH_OPAQUE(value) \
      do {                         \
          (void)(value);           \
          _ReadWriteBarrier();     \
      } while (false)
#  define EPCD_BENCH_BARRIER() _ReadWriteBarrier()
#else
#  define EPCD_BENCH_OPAQUE(value)                     \
      do {                                             \
          asm volatile("" : "+r"(value) : : "memory"); \
      } while (false)
#  define EPCD_BENCH_BARRIER() asm volatile("" : : : "memory")
#endif

#endif   // EPCD_BENCH_COMPAT_HPP
