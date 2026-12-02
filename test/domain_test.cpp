#include <catch2/catch_test_macros.hpp>

#include <stddef.h>

#include <type_traits>

#include "SKL/EPCD/EPCD.h"

using namespace skl::epcd;

TEST_CASE("ErrorValue is a frozen 32-bit enumerated code", "[domain][error_value]") {
    STATIC_REQUIRE(sizeof(ErrorValue) == 4);
    STATIC_REQUIRE(error_value_bits == 32);
}

TEST_CASE("built-in domain identities are stable and distinct", "[domain]") {
    STATIC_REQUIRE(domain::core == 0x1);
    STATIC_REQUIRE(domain::condition == 0x2);
    STATIC_REQUIRE(domain::std_compat == 0x3);
    STATIC_REQUIRE(domain::diagnostic == 0x4);
    STATIC_REQUIRE(domain::status == 0x5);

    STATIC_REQUIRE(domain::core != domain::condition);
    STATIC_REQUIRE(domain::condition != domain::std_compat);
    STATIC_REQUIRE(domain::std_compat != domain::diagnostic);
    STATIC_REQUIRE(domain::diagnostic != domain::status);
}

TEST_CASE("owner masks reserve the SKL and user ranges", "[domain]") {
    STATIC_REQUIRE(domain::skl_party_begin == 0x1000000000000000ULL);
    STATIC_REQUIRE(domain::skl_party_end == 0x1FFFFFFFFFFFFFFFULL);
    STATIC_REQUIRE(domain::usr_party_begin == 0x2000000000000000ULL);
    STATIC_REQUIRE(domain::usr_party_end == 0x2FFFFFFFFFFFFFFFULL);
    STATIC_REQUIRE(domain::reserved_begin == 0x8000000000000000ULL);

    STATIC_REQUIRE_FALSE(is_valid_domain(invalid_domain));
    STATIC_REQUIRE_FALSE(is_epcd_domain(invalid_domain));
    STATIC_REQUIRE_FALSE(is_builtin_domain(invalid_domain));
    STATIC_REQUIRE_FALSE(is_allocatable_domain(invalid_domain));

    STATIC_REQUIRE(is_epcd_domain(domain::core));
    STATIC_REQUIRE(is_builtin_domain(domain::core));
    STATIC_REQUIRE(is_builtin_domain(domain::diagnostic));
    STATIC_REQUIRE(is_builtin_domain(domain::status));
    STATIC_REQUIRE_FALSE(DomainDescriptor{domain::status, 0, domain_descriptor_version, 0}.is_valid());
    STATIC_REQUIRE_FALSE(is_builtin_domain(domain::skl_party_begin));
    STATIC_REQUIRE_FALSE(is_allocatable_domain(domain::core));

    STATIC_REQUIRE(is_skl_party_domain(domain::skl_party_begin));
    STATIC_REQUIRE(is_skl_party_domain(domain::skl_party_end));
    STATIC_REQUIRE_FALSE(is_skl_party_domain(domain::skl_party_end + 1));

    STATIC_REQUIRE(is_usr_party_domain(domain::usr_party_begin));
    STATIC_REQUIRE(is_usr_party_domain(domain::usr_party_end));
    STATIC_REQUIRE_FALSE(is_usr_party_domain(domain::usr_party_end + 1));

    STATIC_REQUIRE(is_allocatable_domain(domain::skl_party_begin));
    STATIC_REQUIRE(is_allocatable_domain(domain::usr_party_begin));
    STATIC_REQUIRE_FALSE(is_allocatable_domain(domain::reserved_begin));
    STATIC_REQUIRE(is_valid_domain(0xFFFFFFFFFFFFFFFFULL));
    STATIC_REQUIRE(is_reserved_domain(0xFFFFFFFFFFFFFFFFULL));
    STATIC_REQUIRE_FALSE(is_allocatable_domain(0xFFFFFFFFFFFFFFFFULL));
}

TEST_CASE("module and local ids are extracted from the mask layout", "[domain]") {
    constexpr DomainId skl = make_skl_domain(0x123, 0x456);
    STATIC_REQUIRE(domain_owner(skl) == owner_skl);
    STATIC_REQUIRE(domain_module(skl) == 0x123);
    STATIC_REQUIRE(domain_local(skl) == 0x456);
    STATIC_REQUIRE(is_skl_party_domain(skl));
    STATIC_REQUIRE(is_allocatable_domain(skl));

    constexpr DomainId usr = make_usr_domain(0x0ABC, 0xDEF);
    STATIC_REQUIRE(domain_owner(usr) == owner_usr);
    STATIC_REQUIRE(domain_module(usr) == 0x0ABC);
    STATIC_REQUIRE(domain_local(usr) == 0xDEF);
    STATIC_REQUIRE(is_usr_party_domain(usr));
    STATIC_REQUIRE(is_allocatable_domain(usr));

    // Module ids are 12 bits; out-of-range bits are masked, never shifted into
    // the owner field.
    constexpr DomainId truncated = make_skl_domain(0xFFFF, 0);
    STATIC_REQUIRE(domain_owner(truncated) == owner_skl);
    STATIC_REQUIRE(domain_module(truncated) == domain_module_max);
    STATIC_REQUIRE(domain_local(truncated) == 0);
}

TEST_CASE("DomainDescriptor keeps identity, contract and version separate", "[domain]") {
    STATIC_REQUIRE(std::is_standard_layout_v<DomainDescriptor>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<DomainDescriptor>);
    STATIC_REQUIRE(sizeof(DomainDescriptor) == 24);
    STATIC_REQUIRE(offsetof(DomainDescriptor, domain) == 0);
    STATIC_REQUIRE(offsetof(DomainDescriptor, interface_hash) == 8);
    STATIC_REQUIRE(offsetof(DomainDescriptor, version) == 16);
    STATIC_REQUIRE(offsetof(DomainDescriptor, flags) == 20);

    constexpr DomainDescriptor described{domain::usr_party_begin, 0xDEADBEEFULL, domain_descriptor_version, 0};
    STATIC_REQUIRE(described.is_valid());
    STATIC_REQUIRE(described.domain == domain::usr_party_begin);
    STATIC_REQUIRE(described.interface_hash == 0xDEADBEEFULL);
    STATIC_REQUIRE(described.version == domain_descriptor_version);

    constexpr DomainDescriptor empty{};
    STATIC_REQUIRE_FALSE(empty.is_valid());

    // The same domain with a new contract hash is still the same domain, but the
    // descriptors are not equal: contract compatibility is checked separately.
    constexpr DomainDescriptor recontracted{domain::usr_party_begin, 0xCAFEBABEULL, domain_descriptor_version, 0};
    STATIC_REQUIRE(described != recontracted);
    STATIC_REQUIRE(described.domain == recontracted.domain);
}
