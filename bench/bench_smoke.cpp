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

}   // namespace
