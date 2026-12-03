#include <gtest/gtest.h>

#include <cerrno>
#include <string>

#include "bench_workloads.h"

namespace {

using namespace skl::epcd;

TEST(BenchWorkloads, Plain) {
    int out = 0;
    EXPECT_EQ(epcd_bench::plain_chain(10, false, out), 0);
    EXPECT_EQ(out, 7);

    out = 0;
    EXPECT_EQ(epcd_bench::plain_chain(10, true, out), epcd_bench::bench_error_value);
    EXPECT_EQ(out, 0);
}

TEST(BenchWorkloads, WidePlain) {
    const epcd_bench::WidePlain ok = epcd_bench::wide_plain_chain(10, false);
    EXPECT_EQ(ok.code, 0);
    EXPECT_EQ(ok.value, 7);

    const epcd_bench::WidePlain failure = epcd_bench::wide_plain_chain(10, true);
    EXPECT_EQ(failure.code, epcd_bench::bench_error_value);
}

TEST(BenchWorkloads, Optional) {
    EXPECT_EQ(epcd_bench::optional_chain(10, false), 7);
    EXPECT_FALSE(epcd_bench::optional_chain(10, true).has_value());
}

TEST(BenchWorkloads, Errno) {
    int out = 0;
    errno = 0;
    EXPECT_EQ(epcd_bench::errno_chain(10, false, out), 0);
    EXPECT_EQ(errno, 0);
    EXPECT_EQ(out, 7);

    errno = 0;
    EXPECT_EQ(epcd_bench::errno_chain(10, true, out), -1);
    EXPECT_EQ(errno, epcd_bench::bench_error_value);
}

TEST(BenchWorkloads, StdErrorCode) {
    int out = 0;
    EXPECT_FALSE(epcd_bench::ec_chain(10, false, out));
    EXPECT_EQ(out, 7);

    const std::error_code code = epcd_bench::ec_chain(10, true, out);
    EXPECT_TRUE(code);
    EXPECT_EQ(code.value(), epcd_bench::bench_error_value);
}

TEST(BenchWorkloads, EpcdStatus) {
    int out = 0;
    EXPECT_TRUE(epcd_bench::epcd_status_chain(10, false, out).ok());
    EXPECT_EQ(out, 7);

    const Status status = epcd_bench::epcd_status_chain(10, true, out);
    EXPECT_FALSE(status.ok());
    EXPECT_EQ(status.error(), make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value));
}

TEST(BenchWorkloads, EpcdTypedStatus) {
    int out = 0;
    EXPECT_TRUE(epcd_bench::epcd_typed_status_chain(10, false, out).ok());
    EXPECT_EQ(out, 7);

    const epcd_bench::BenchError_status status = epcd_bench::epcd_typed_status_chain(10, true, out);
    EXPECT_FALSE(status.ok());
    EXPECT_EQ(status.error().value(), epcd_bench::bench_error_value);
    EXPECT_EQ(status.erase(), Status{make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)});
}

TEST(BenchWorkloads, EpcdResult) {
    EXPECT_EQ(epcd_bench::epcd_result_chain(10, false).value(), 7);

    const Result<int> result = epcd_bench::epcd_result_chain(10, true);
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error(), make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value));
}

TEST(BenchWorkloads, BoostOutcome) {
    EXPECT_EQ(epcd_bench::boost_result_chain(10, false).value(), 7);

    const epcd_bench::BoostResult result = epcd_bench::boost_result_chain(10, true);
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error().value(), epcd_bench::bench_error_value);
}

TEST(BenchWorkloads, ErasedRich) {
    const ErasedError error = epcd_bench::erased_rich_chain(10);
    EXPECT_TRUE(error.valid());
    EXPECT_EQ(error.to_error().value, epcd_bench::bench_error_value);

    char message[64] = {};
    EXPECT_GT(error.message(message, sizeof(message)), 0u);
    EXPECT_EQ(std::string(message), "rich benchmark failure");
    EXPECT_TRUE(error == GenericCondition::timed_out);
}

TEST(BenchWorkloads, Exception) {
    EXPECT_EQ(epcd_bench::exception_chain(10, false), 7);
    try {
        (void)epcd_bench::exception_chain(10, true);
        FAIL() << "expected BenchException";
    } catch (const epcd_bench::BenchException &error) {
        EXPECT_EQ(error.code, epcd_bench::bench_error_value);
    }
}

// ---------------------------------------------------------------------------
// Error-path smoke coverage
//
// These tests exercise the transitions that ordinary business-logic tests tend
// to miss: deep propagation, identity preservation, handling an error while
// already handling one, and invalid value/error access.
// ---------------------------------------------------------------------------

TEST(BenchErrorPaths, PropagationPreservesIdentityAcrossDepths) {
    for (const int depth : {0, 1, 10, 100, 1'000}) {
        SCOPED_TRACE(depth);
        const Error expected = make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value);
        int out = 0;

        const Status status = epcd_bench::epcd_status_chain(depth, true, out);
        EXPECT_TRUE(status.failed());
        EXPECT_EQ(status.error(), expected);

        const epcd_bench::BenchError_status typed = epcd_bench::epcd_typed_status_chain(depth, true, out);
        EXPECT_TRUE(typed.failed());
        EXPECT_EQ(typed.error(), epcd_bench::make_basic_error(epcd_bench::BenchError::failure));
        EXPECT_EQ(typed.erase(), Status{expected});

        const Result<int> result = epcd_bench::epcd_result_chain(depth, true);
        EXPECT_FALSE(result);
        EXPECT_EQ(result.error(), expected);

        const epcd_bench::BoostResult boost = epcd_bench::boost_result_chain(depth, true);
        EXPECT_FALSE(boost);
        EXPECT_EQ(boost.error().value(), epcd_bench::bench_error_value);

        const ErasedError erased = epcd_bench::erased_rich_chain(depth);
        EXPECT_TRUE(erased.valid());
        EXPECT_EQ(erased.to_error(), make_error(epcd_bench::rich_domain, epcd_bench::bench_error_value));

        try {
            (void)epcd_bench::exception_chain(depth, true);
            FAIL() << "expected BenchException at depth " << depth;
        } catch (const epcd_bench::BenchException &error) {
            EXPECT_EQ(error.code, epcd_bench::bench_error_value);
        }
    }
}

TEST(BenchErrorPaths, ErrorValuesRoundTripThroughStatus) {
    for (const ErrorValue value : {1u, 42u, 0x7fffffffu}) {
        SCOPED_TRACE(value);
        const Error error = make_error(epcd_bench::bench_domain, value);
        EXPECT_TRUE(error.is_valid());
        EXPECT_EQ(error.value, value);

        const Status status{error};
        EXPECT_TRUE(status.failed());
        EXPECT_EQ(status.error(), error);
    }
}

TEST(BenchErrorPaths, HandlingAnErrorCanReportANewError) {
    const Error outer = make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value);
    const Error inner = make_error(epcd_bench::rich_domain, 7);

    const auto handle = [&]() noexcept -> Status {
        if (outer.is_valid()) return inner;
        return Status::success();
    };

    const Status result = handle();
    EXPECT_TRUE(result.failed());
    EXPECT_EQ(result.error(), inner);
}

TEST(BenchErrorPaths, DefaultAndUninitializedStatesAreFailures) {
    EXPECT_TRUE(Status{}.failed());
    EXPECT_TRUE(Status{}.is_uninitialized());
    EXPECT_FALSE(Status{}.ok());
    EXPECT_EQ(Status{}.error(), uninitialized_error);

    EXPECT_FALSE(Result<void>{}.has_value());
    EXPECT_FALSE(static_cast<bool>(Result<void>{}));
    EXPECT_EQ(Result<void>{}.error(), uninitialized_error);

    EXPECT_TRUE(epcd_bench::BenchError_status{}.failed());
    EXPECT_TRUE(epcd_bench::BenchError_status{}.is_uninitialized());
    EXPECT_EQ(epcd_bench::BenchError_status{}.error().value(), 0u);
}

// assert() is intentionally active in this target (see bench/CMakeLists.txt).
// These death tests verify that invalid access is diagnosed rather than
// silently returning a value from the inactive union/variant arm.
TEST(BenchErrorPathsDeath, ResultValueOnErrorAsserts) {
    EXPECT_DEATH(
        {
            const Result<int> result{make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)};
            (void)result.value();
        },
        "");
}

TEST(BenchErrorPathsDeath, ResultErrorOnSuccessAsserts) {
    EXPECT_DEATH(
        {
            const Result<int> result{7};
            (void)result.error();
        },
        "");
}

TEST(BenchErrorPathsDeath, ResultVoidValueOnErrorAsserts) {
    EXPECT_DEATH(
        {
            Result<void> result{make_error(epcd_bench::bench_domain, epcd_bench::bench_error_value)};
            result.value();
        },
        "");
}

}   // namespace
