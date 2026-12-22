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

#include <SKL/EPCD/Macros.h>
#include <stddef.h>

import std.compat;
import skl.epcd;
import mcpplibs.mtest;

using mcpplibs::mtest::expect;
using mcpplibs::mtest::fatal;
using mcpplibs::mtest::tag;
using mcpplibs::mtest::UTest;

using namespace skl::epcd;

UTest always_failure{"Error is always a failure", tag{"[error]"}, [] {
                         constexpr Error unset{};
                         static_assert(!unset.is_valid());
                         static_assert(unset.is_uninitialized());
                         static_assert(unset == uninitialized_error);

                         constexpr Error failure = make_error(make_user_domain(2, 0, 0), 42);
                         static_assert(failure.is_valid());
                         static_assert(failure.domain == make_user_domain(2, 0, 0));
                         static_assert(failure.value == 42);
                         static_assert(failure != uninitialized_error);

                         // A zero value, an invalid domain or the status discriminant never becomes
                         // a success code; invalid input normalizes to the uninitialized failure.
                         static_assert(!make_error(make_user_domain(2, 0, 0), 0).is_valid());
                         static_assert(!make_error(invalid_domain, 7).is_valid());
                         static_assert(!make_error(domain::status, 7).is_valid());
                         static_assert(make_error(make_user_domain(2, 0, 0), 0) == uninitialized_error);
                     }};

UTest error_layout{"Error keeps the fixed identity layout", tag{"[error]"}, [] {
                       static_assert(std::is_standard_layout_v<Error>);
                       static_assert(std::is_trivially_copyable_v<Error>);
                       static_assert(std::is_trivially_destructible_v<Error>);
                       static_assert(sizeof(Error) == 16);
                       static_assert(alignof(Error) == 8);
                       static_assert(offsetof(Error, domain) == 0);
                       static_assert(offsetof(Error, value) == 8);

                       constexpr Error left = make_error(make_user_domain(2, 0, 0), 3);
                       constexpr Error right = make_error(make_user_domain(2, 0, 0), 3);
                       constexpr Error same_value_other_domain = make_error(make_user_domain(2, 0, 0) + 1, 3);
                       static_assert(left == right);
                       static_assert(left != same_value_other_domain);
                   }};

UTest status{"Status requires an explicit success", tag{"[status]"}, [] {
                 constexpr Status unset{};
                 static_assert(unset.failed());
                 static_assert(unset.is_uninitialized());
                 static_assert(!unset.ok());
                 static_assert(!static_cast<bool>(unset));

                 constexpr Status success = Status::success();
                 static_assert(success.ok());
                 static_assert(!success.failed());
                 static_assert(!success.is_uninitialized());
                 static_assert(static_cast<bool>(success));

                 constexpr Error failure = make_error(make_user_domain(2, 0, 0), 42);
                 constexpr Status failed = failure;
                 static_assert(failed.failed());
                 static_assert(failed.error() == failure);
                 static_assert(!failed.is_uninitialized());

                 constexpr Status invalid = Error{};
                 static_assert(invalid.failed());
                 static_assert(invalid.is_uninitialized());
             }};

UTest status_layout{"Status keeps the fixed ABI layout", tag{"[status]"}, [] {
                        static_assert(std::is_standard_layout_v<Status>);
                        static_assert(std::is_trivially_copyable_v<Status>);
                        static_assert(std::is_trivially_destructible_v<Status>);
                        static_assert(sizeof(Status) == 16);
                        static_assert(alignof(Status) == 8);
                    }};

UTest result_value{"Result<T> carries a value or an error", tag{"[result]"}, [] {
                       Result<int> ok{42};
                       expect(fatal(ok.has_value()));
                       expect(fatal(static_cast<bool>(ok)));
                       expect(fatal(ok.value() == 42));
                       expect(fatal(ok.value_or(7) == 42));

                       Result<int> bad{make_error(make_user_domain(2, 0, 0), 42)};
                       expect(fatal(!bad.has_value()));
                       expect(fatal(!static_cast<bool>(bad)));
                       expect(fatal(bad.error() == make_error(make_user_domain(2, 0, 0), 42)));
                       expect(fatal(bad.value_or(7) == 7));
                   }};

UTest result_void{"Result<void> is Status with explicit success", tag{"[result]"}, [] {
                      Result<void> unset;
                      expect(fatal(!unset.has_value()));
                      expect(fatal(unset.error() == uninitialized_error));

                      Result<void> ok = Result<void>::success();
                      expect(fatal(ok.has_value()));
                      expect(fatal(static_cast<bool>(ok)));
                      expect(fatal(static_cast<Status>(ok).ok()));

                      Result<void> bad{make_error(make_user_domain(2, 0, 0), 42)};
                      expect(fatal(!bad.has_value()));
                      expect(fatal(bad.error() == make_error(make_user_domain(2, 0, 0), 42)));
                  }};

namespace {

Result<int> parse(bool fail) {
    if (fail) return make_error(make_user_domain(2, 0, 0), 42);
    return 42;
}

Result<int> twice(bool fail) {
    Result<int> value = parse(fail);
    EPCD_TRY(auto parsed, std::move(value));
    return parsed * 2;
}

Result<void> check(bool fail) {
    Result<int> value = parse(fail);
    EPCD_TRY_VOID(std::move(value));
    return Result<void>::success();
}

}   // namespace

UTest propagation{"EPCD_TRY and EPCD_TRY_VOID propagate errors", tag{"[result]"}, [] {
                      const Result<int> ok = twice(false);
                      expect(fatal(ok.has_value()));
                      expect(fatal(ok.value() == 84));

                      const Result<int> bad = twice(true);
                      expect(fatal(!bad.has_value()));
                      expect(fatal(bad.error() == make_error(make_user_domain(2, 0, 0), 42)));

                      expect(fatal(check(false).has_value()));
                      expect(fatal(!check(true).has_value()));
                  }};

UTest monadic{"Result map and and_then are monadic", tag{"[result]"}, [] {
                  const Result<int> ok = Result<int>{21}.map([](int value) { return value * 2; });
                  expect(fatal(ok.has_value()));
                  expect(fatal(ok.value() == 42));

                  const Result<int> bad =
                      Result<int>{make_error(make_user_domain(2, 0, 0), 7)}.map([](int value) { return value * 2; });
                  expect(fatal(!bad.has_value()));
                  expect(fatal(bad.error() == make_error(make_user_domain(2, 0, 0), 7)));

                  const Result<int> chained =
                      Result<int>{21}.and_then([](int value) { return Result<int>{value * 2}; });
                  expect(fatal(chained.has_value()));
                  expect(fatal(chained.value() == 42));

                  const Result<int> chained_bad = Result<int>{make_error(make_user_domain(2, 0, 0), 8)}.and_then(
                      [](int value) { return Result<int>{value * 2}; });
                  expect(fatal(!chained_bad.has_value()));
                  expect(fatal(chained_bad.error() == make_error(make_user_domain(2, 0, 0), 8)));

                  const Result<int> from_void = Result<void>::success().map([] { return 9; });
                  expect(fatal(from_void.has_value()));
                  expect(fatal(from_void.value() == 9));

                  const Result<void> void_map = Result<void>::success().map([] {});
                  expect(fatal(void_map.has_value()));

                  const Result<void> discarded = Result<int>{1}.map([](int) {});
                  expect(fatal(discarded.has_value()));

                  const Result<int> and_then_void = Result<void>::success().and_then([] { return Result<int>{10}; });
                  expect(fatal(and_then_void.has_value()));
                  expect(fatal(and_then_void.value() == 10));
              }};
