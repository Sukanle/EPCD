# Legacy static-domain example

This is the WCAS-flavoured example that used to appear in `include/SKL/EPCD/Core/StaticDomain.h` before EPCD stopped managing SKL error codes. It is archived for reference only.

```cpp
#define EXAMPLE_ERRORS(X)                                               \
    X(address_in_use, 1, "Address already in use",                      \
      ::skl::epcd::GenericCondition::address_in_use)                    \
    X(permission_denied, 2, "Permission denied",                        \
      ::skl::epcd::GenericCondition::permission_denied)

// Legacy flat SKL range:
EPCD_DEFINE_STATIC_DOMAIN(
    WcasError, ::skl::epcd::domain::skl_party_begin, "WCAS", EXAMPLE_ERRORS);
```

Problems with this shape:

- the example implied EPCD owned WCAS's domain ID;
- `skl_party_begin` was a flat range without a module owner;
- the test fixtures around it used the same flat range for dummy errors.

The replacement is a module-owned domain ID:

```cpp
EPCD_DEFINE_STATIC_DOMAIN(ExampleError,
    ::skl::epcd::make_skl_domain(<module-owned>, <module-owned>),
    "EXAMPLE", EXAMPLE_ERRORS);
```

EPCD tests now use the USR/plugin mask for fixtures, so test data is not mistaken for an SKL error table.
