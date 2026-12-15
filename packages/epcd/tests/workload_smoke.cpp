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

// Smoke coverage for the benchmark workloads. This file holds ordinary mtest
// cases, not measurements: it checks that every workload preserves the error
// identity and that the deep propagation paths stay correct.

module;

#include <errno.h>

#if defined(__unix__) || defined(__APPLE__)
#  include <signal.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

import std.compat;
import skl.epcd.test.support;
import mcpplibs.mtest;
import skl.epcd;

#include "epcd_bench_workloads.hpp"

namespace epcd_bench = skl::epcd::test::workloads;

using mcpplibs::mtest::expect;
using mcpplibs::mtest::fatal;
using mcpplibs::mtest::skip;
using mcpplibs::mtest::tag;
using mcpplibs::mtest::UTest;

namespace {

#if defined(__unix__) || defined(__APPLE__)
template<typename F>
bool dies_by_assert(F &&body) {
    const pid_t pid = fork();
    if (pid == 0) {
        body();
        _exit(0);
    }
    if (pid < 0) return false;

    int status = 0;
    if (waitpid(pid, &status, 0) != pid) return false;
    return WIFSIGNALED(status) && (WTERMSIG(status) == SIGABRT || WTERMSIG(status) == SIGSEGV);
}
#endif

}   // namespace

UTest plain{"benchmark workloads: plain return code", tag{"[smoke][workloads]"}, [] {
                int out = 0;
                expect(fatal(epcd_bench::plain_chain(10, false, out) == 0));
                expect(fatal(out == 7));

                out = 0;
                expect(fatal(epcd_bench::plain_chain(10, true, out) == epcd_bench::bench_error_value));
                expect(fatal(out == 0));
            }};

UTest wide_plain{"benchmark workloads: wide plain value", tag{"[smoke][workloads]"}, [] {
                     const epcd_bench::WidePlain ok = epcd_bench::wide_plain_chain(10, false);
                     expect(fatal(ok.code == 0));
                     expect(fatal(ok.value == 7));

                     const epcd_bench::WidePlain failure = epcd_bench::wide_plain_chain(10, true);
                     expect(fatal(failure.code == epcd_bench::bench_error_value));
                 }};

UTest optional{"benchmark workloads: optional", tag{"[smoke][workloads]"}, [] {
                   expect(fatal(epcd_bench::optional_chain(10, false) == 7));
                   expect(fatal(!epcd_bench::optional_chain(10, true).has_value()));
               }};

UTest errno_case{"benchmark workloads: errno", tag{"[smoke][workloads]"}, [] {
                     int out = 0;
                     errno = 0;
                     expect(fatal(epcd_bench::errno_chain(10, false, out) == 0));
                     expect(fatal(errno == 0));
                     expect(fatal(out == 7));

                     errno = 0;
                     expect(fatal(epcd_bench::errno_chain(10, true, out) == -1));
                     expect(fatal(errno == epcd_bench::bench_error_value));
                 }};

UTest std_error_code{"benchmark workloads: std::error_code", tag{"[smoke][workloads]"}, [] {
                         int out = 0;
                         expect(fatal(!epcd_bench::ec_chain(10, false, out)));
                         expect(fatal(out == 7));

                         const std::error_code code = epcd_bench::ec_chain(10, true, out);
                         expect(fatal(static_cast<bool>(code)));
                         expect(fatal(code.value() == epcd_bench::bench_error_value));
                     }};

UTest epcd_status{
    "benchmark workloads: EPCD Status", tag{"[smoke][workloads]"}, [] {
        int out = 0;
        expect(fatal(epcd_bench::epcd_status_chain(10, false, out).ok()));
        expect(fatal(out == 7));

        const skl::epcd::Status status = epcd_bench::epcd_status_chain(10, true, out);
        expect(fatal(status.failed()));
        expect(fatal(status.error() == skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)));
    }};

UTest epcd_typed_status{
    "benchmark workloads: EPCD typed status", tag{"[smoke][workloads]"}, [] {
        int out = 0;
        expect(fatal(epcd_bench::epcd_typed_status_chain(10, false, out).ok()));
        expect(fatal(out == 7));

        const epcd_bench::BenchError_status status = epcd_bench::epcd_typed_status_chain(10, true, out);
        expect(fatal(status.failed()));
        expect(fatal(status.error().value() == epcd_bench::bench_error_value));
        expect(fatal(
            status.erase()
            == skl::epcd::Status{skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)}));
    }};

UTest epcd_result{
    "benchmark workloads: EPCD Result", tag{"[smoke][workloads]"}, [] {
        expect(fatal(epcd_bench::epcd_result_chain(10, false).value() == 7));

        const skl::epcd::Result<int> result = epcd_bench::epcd_result_chain(10, true);
        expect(fatal(!result));
        expect(fatal(result.error() == skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)));
    }};

UTest std_expected{"benchmark workloads: std::expected", tag{"[smoke][workloads]"}, [] {
                       expect(fatal(epcd_bench::std_expected_chain(10, false).value() == 7));

                       const epcd_bench::StdExpected result = epcd_bench::std_expected_chain(10, true);
                       expect(fatal(!result));
                       expect(fatal(result.error().value() == epcd_bench::bench_error_value));
                   }};

UTest erased_rich{"benchmark workloads: erased rich payload", tag{"[smoke][workloads]"}, [] {
                      const skl::epcd::ErasedError error = epcd_bench::erased_rich_chain(10);
                      expect(fatal(error.valid()));
                      expect(fatal(error.to_error().value == epcd_bench::bench_error_value));

                      char message[64] = {};
                      expect(fatal(error.message(message, sizeof(message)) > 0));
                      expect(fatal(std::string(message) == "rich benchmark failure"));
                      expect(fatal(error == skl::epcd::GenericCondition::timed_out));
                  }};

UTest exception_throws{"benchmark workloads: exception throws", tag{"[smoke][workloads]"}, [] {
                           bool caught = false;
                           try {
                               (void)epcd_bench::exception_chain(10, true);
                           } catch (const epcd_bench::BenchException &error) {
                               caught = true;
                               expect(fatal(error.code == epcd_bench::bench_error_value));
                           }
                           expect(fatal(caught));
                       }};

UTest propagation{
    "benchmark smoke: propagation preserves identity across depths", tag{"[smoke][error]"}, [] {
        for (const int depth : {0, 1, 10, 100, 1'000}) {
            const skl::epcd::Error expected =
                skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value);
            int out = 0;

            const skl::epcd::Status status = epcd_bench::epcd_status_chain(depth, true, out);
            expect(fatal(status.failed()));
            expect(fatal(status.error() == expected));

            const epcd_bench::BenchError_status typed = epcd_bench::epcd_typed_status_chain(depth, true, out);
            expect(fatal(typed.failed()));
            expect(fatal(typed.error() == epcd_bench::make_basic_error(epcd_bench::BenchError::failure)));
            expect(fatal(typed.erase() == skl::epcd::Status{expected}));

            const skl::epcd::Result<int> result = epcd_bench::epcd_result_chain(depth, true);
            expect(fatal(!result));
            expect(fatal(result.error() == expected));

            const epcd_bench::StdExpected std_result = epcd_bench::std_expected_chain(depth, true);
            expect(fatal(!std_result));
            expect(fatal(std_result.error().value() == epcd_bench::bench_error_value));

            const skl::epcd::ErasedError erased = epcd_bench::erased_rich_chain(depth);
            expect(fatal(erased.valid()));
            expect(fatal(
                erased.to_error() == skl::epcd::make_error(epcd_bench::rich_domain, epcd_bench::bench_error_value)));

            bool caught = false;
            try {
                (void)epcd_bench::exception_chain(depth, true);
            } catch (const epcd_bench::BenchException &error) {
                caught = true;
                expect(fatal(error.code == epcd_bench::bench_error_value));
            }
            expect(fatal(caught));
        }
    }};

UTest round_trip{"benchmark smoke: error values round-trip through Status", tag{"[smoke][error]"}, [] {
                     for (const skl::epcd::ErrorValue value : {1, 42, 0X7FFFFFFF}) {
                         const skl::epcd::Error error = skl::epcd::make_error(epcd_bench::bench_domain, value);
                         expect(fatal(error.is_valid()));
                         expect(fatal(error.value == value));

                         const skl::epcd::Status status{error};
                         expect(fatal(status.failed()));
                         expect(fatal(status.error() == error));
                     }
                 }};

UTest handling{"benchmark smoke: handling an error can report a new error", tag{"[smoke][error]"}, [] {
                   const skl::epcd::Error outer =
                       skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value);
                   const skl::epcd::Error inner = skl::epcd::make_error(epcd_bench::rich_domain, 7);

                   const auto handle = [&]() noexcept -> skl::epcd::Status {
                       if (outer.is_valid()) return inner;
                       return skl::epcd::Status::success();
                   };

                   const skl::epcd::Status result = handle();
                   expect(fatal(result.failed()));
                   expect(fatal(result.error() == inner));
               }};

UTest uninitialized{"benchmark smoke: default and uninitialized states are failures", tag{"[smoke][error]"}, [] {
                        expect(fatal(skl::epcd::Status{}.failed()));
                        expect(fatal(skl::epcd::Status{}.is_uninitialized()));
                        expect(fatal(!skl::epcd::Status{}.ok()));
                        expect(fatal(skl::epcd::Status{}.error() == skl::epcd::uninitialized_error));

                        expect(fatal(!skl::epcd::Result<void>{}.has_value()));
                        expect(fatal(!static_cast<bool>(skl::epcd::Result<void>{})));
                        expect(fatal(skl::epcd::Result<void>{}.error() == skl::epcd::uninitialized_error));

                        expect(fatal(epcd_bench::BenchError_status{}.failed()));
                        expect(fatal(epcd_bench::BenchError_status{}.is_uninitialized()));
                        expect(fatal(epcd_bench::BenchError_status{}.error().value() == 0));
                    }};

#if defined(__unix__) || defined(__APPLE__)
UTest death_value_on_error{"benchmark smoke: Result value on an error asserts", tag{"[smoke][death]"}, [] {
                               expect(fatal(dies_by_assert([] {
                                   const skl::epcd::Result<int> result{
                                       skl::epcd::make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)};
                                   (void)result.value();
                               })));
                           }};

UTest death_error_on_success{"benchmark smoke: Result error on success asserts", tag{"[smoke][death]"}, [] {
                                 expect(fatal(dies_by_assert([] {
                                     const skl::epcd::Result<int> result{7};
                                     (void)result.error();
                                 })));
                             }};

UTest death_void_value_on_error{"benchmark smoke: Result<void> value on an error asserts", tag{"[smoke][death]"}, [] {
                                    expect(fatal(dies_by_assert([] {
                                        skl::epcd::Result<void> result{skl::epcd::make_error(
                                            epcd_bench::bench_domain, epcd_bench::bench_error_value)};
                                        result.value();
                                    })));
                                }};
#else
UTest death_tests{"benchmark smoke: death tests", tag{"[smoke][death]"},
    [] { skip("death tests use fork/waitpid and run on POSIX only"); }};
#endif
