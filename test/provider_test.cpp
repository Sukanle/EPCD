#include <catch2/catch_test_macros.hpp>

#include <string>

#include "SKL/EPCD/EPCD.h"

namespace {

#define TEST_ERROR_LIST(X)                                                         \
    X(ok, 0, "Success", ::skl::epcd::GenericCondition::none)                       \
    X(timeout, 1, "Operation timed out", ::skl::epcd::GenericCondition::timed_out) \
    X(denied, 2, "Permission denied", ::skl::epcd::GenericCondition::permission_denied)

EPCD_DEFINE_STATIC_DOMAIN(TestError, ::skl::epcd::domain::usr_party_begin, "TEST", TEST_ERROR_LIST);

void invalid_descriptor(const void *, ::skl::epcd::DomainDescriptor *out) noexcept { *out = {}; }

}   // namespace

using namespace skl::epcd;

TEST_CASE("write_text reports the full length and truncates safely", "[provider][text]") {
    char small[3] = {'x', 'x', 'x'};
    REQUIRE(write_text("hello", small, sizeof(small)) == 5);
    REQUIRE(std::string(small) == "he");

    char exact[6] = {};
    REQUIRE(write_text("hello", exact, sizeof(exact)) == 5);
    REQUIRE(std::string(exact) == "hello");

    REQUIRE(write_text("hello", nullptr, 0) == 5);
    REQUIRE(write_text(nullptr, nullptr, 0) == 0);

    char empty[1] = {'x'};
    REQUIRE(write_text("", empty, sizeof(empty)) == 0);
    REQUIRE(empty[0] == '\0');
}

TEST_CASE("a static category exposes its descriptor and text", "[provider]") {
    const StaticCategory category{TestError_domain};
    const ErrorCategoryRef ref{category.provider()};

    REQUIRE(ref.valid());
    REQUIRE(ref.domain_id() == domain::usr_party_begin);
    REQUIRE(ref.descriptor().version == domain_descriptor_version);

    char name[32] = {};
    REQUIRE(ref.name(name, sizeof(name)) == 4);
    REQUIRE(std::string(name) == "TEST");

    char message[64] = {};
    REQUIRE(ref.message(static_cast<ErrorValue>(TestError::timeout), message, sizeof(message))
            == std::strlen("Operation timed out"));
    REQUIRE(std::string(message) == "Operation timed out");

    char truncated[8] = {};
    REQUIRE(ref.message(static_cast<ErrorValue>(TestError::timeout), truncated, sizeof(truncated))
            == std::strlen("Operation timed out"));
    REQUIRE(std::string(truncated) == "Operati");
}

TEST_CASE("condition mapping and equivalence use the provider", "[provider]") {
    const StaticCategory category{TestError_domain};
    const ErrorCategoryRef ref{category.provider()};

    REQUIRE(ref.default_condition(static_cast<ErrorValue>(TestError::timeout))
            == make_condition(GenericCondition::timed_out));
    REQUIRE(ref.default_condition(static_cast<ErrorValue>(TestError::denied))
            == make_condition(GenericCondition::permission_denied));

    // An undeclared value is `unknown`, never `none`.
    REQUIRE(ref.default_condition(99) == make_condition(GenericCondition::unknown));

    REQUIRE(ref.equivalent(static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::timed_out)));
    REQUIRE_FALSE(ref.equivalent(
        static_cast<ErrorValue>(TestError::timeout), make_condition(GenericCondition::permission_denied)));
    REQUIRE_FALSE(ref.equivalent(99, make_condition(GenericCondition::unknown)));
}

TEST_CASE("describe rejects success, foreign domains and unknown codes", "[provider]") {
    const StaticCategory category{TestError_domain};
    const ErrorCategoryRef ref{category.provider()};

    char buffer[64] = {};
    REQUIRE(
        ref.describe(make_error_code(TestError::denied), buffer, sizeof(buffer)) == std::strlen("Permission denied"));
    REQUIRE(std::string(buffer) == "Permission denied");

    buffer[0] = 'x';
    REQUIRE(ref.describe(success, buffer, sizeof(buffer)) == 0);
    REQUIRE(buffer[0] == 'x');

    const ErrorCode foreign = make_error_code(domain::usr_party_begin + 1, 2);
    REQUIRE(ref.describe(foreign, buffer, sizeof(buffer)) == 0);
    REQUIRE(buffer[0] == 'x');
}

TEST_CASE("invalid or malformed providers fail closed", "[provider]") {
    const StaticCategory category{TestError_domain};
    const ErrorCategoryProvider valid = category.provider();
    const ErrorCategoryVTable static_category_vtable = *valid.vtable;

    const ErrorCategoryRef empty{ErrorCategoryProvider{}};
    REQUIRE_FALSE(empty.valid());
    REQUIRE(empty.domain_id() == invalid_domain);
    REQUIRE(empty.message(1, nullptr, 0) == 0);
    REQUIRE(empty.default_condition(1) == make_condition(GenericCondition::unknown));
    REQUIRE_FALSE(empty.equivalent(1, make_condition(GenericCondition::unknown)));

    const ErrorCategoryRef no_self{
        ErrorCategoryProvider{&static_category_vtable, nullptr}
    };
    REQUIRE_FALSE(no_self.valid());

    ErrorCategoryVTable vtable = static_category_vtable;
    vtable.size = 0;
    REQUIRE_FALSE(ErrorCategoryRef{
        ErrorCategoryProvider{&vtable, &TestError_domain}
    }
            .valid());

    vtable = static_category_vtable;
    vtable.version = 999;
    REQUIRE_FALSE(ErrorCategoryRef{
        ErrorCategoryProvider{&vtable, &TestError_domain}
    }
            .valid());

    vtable = static_category_vtable;
    vtable.message = nullptr;
    REQUIRE_FALSE(ErrorCategoryRef{
        ErrorCategoryProvider{&vtable, &TestError_domain}
    }
            .valid());

    vtable = static_category_vtable;
    vtable.descriptor = &invalid_descriptor;
    REQUIRE_FALSE(ErrorCategoryRef{
        ErrorCategoryProvider{&vtable, &TestError_domain}
    }
            .valid());
}
