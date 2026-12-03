# EPCD

<p align="center">
  English · <a href="README_ZH.md">中文</a>
</p>

EPCD (Error Plugins and Cross DLL) is the SKL error-identity layer. It keeps error identity independent of plugin load state and leaves error behavior and presentation to optional providers.

The repository currently implements **Phase 1 (core value types)** and **Phase 2 (static domains and the ABIX error-category provider)**. `EPCD::Core` is a small static library with no ABIX, SICU or standard-library dependency; templates and constexpr values stay in headers. `EPCD::Interface` is the optional ABIX Interface adapter, also a static library.

## Current API

| Header                                  | Contents                                                                                              |
| --------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| `SKL/EPCD/Core/Domain.h`                | `DomainId`, `ErrorValue`, owner masks, `DomainDescriptor`                                             |
| `SKL/EPCD/Core/Error.h`                 | `Error`, `make_error`, `uninitialized_error`; errors are always failures                              |
| `SKL/EPCD/Core/ErasedError.h`           | `ErasedError`, `ErasedDomain`, `ErasedDomainVTable`; process-local rich error layer                   |
| `SKL/EPCD/Core/Status.h`                | `Status`; default uninitialized failure, explicit `Status::success()`                                 |
| `SKL/EPCD/Core/Result.h`                | `Result<T>`, `Result<void>`, `map`, `and_then`, `EPCD_TRY`, `EPCD_TRY_VOID`                           |
| `SKL/EPCD/Core/Condition.h`             | `GenericCondition`, `ErrorCondition`, `make_condition`                                                |
| `SKL/EPCD/Core/StaticDomain.h`          | `StaticErrorInfo`, `StaticDomainDescriptor`, `BasicError`, `BasicStatus`, `EPCD_DEFINE_STATIC_DOMAIN` |
| `SKL/EPCD/Core/CoreErrors.h`            | EPCD's own `CoreError` table                                                                          |
| `SKL/EPCD/Provider/ErrorCategory.h`     | ABI-safe provider vtable, `ErrorCategoryRef`, `write_text`                                            |
| `SKL/EPCD/Provider/StaticCategory.h`    | `StaticCategory`, adapting a static table to the provider ABI                                         |
| `SKL/EPCD/Interface/ErrorCategory.h`    | ABIX `ErrorCategoryTraits`, method table, `ErrorCategoryProxy`                                        |
| `SKL/EPCD/Interface/CategoryRegistry.h` | `CategoryRegistry`, `CategoryHandle`, module-bound lifetime                                           |
| `SKL/EPCD/EPCD.h`                       | Core/provider umbrella                                                                                |
| `SKL/EPCD/Interface/Interface.h`        | ABIX Interface adapter umbrella                                                                       |

`EPCD::Core` is always available. `EPCD::Interface` is a `STATIC` target that links `EPCD::Core` and uses ABIX headers; both are exported for `find_package(EPCD CONFIG)`.

Source layout:

| Path                      | Contents                                           |
| ------------------------- | -------------------------------------------------- |
| `include/SKL/EPCD/`       | Public headers, templates and constexpr values     |
| `src/SKL/EPCD/Provider/`  | Non-template provider implementation               |
| `src/SKL/EPCD/Interface/` | Non-template ABIX Interface adapter implementation |

## Semantics

- `Error` is a stable `{ DomainId, ErrorValue }` failure identity. It owns no category pointer, string or provider object and remains storable after plugin unload. An `Error` is always a failure: it has no `ok()` and no success sentinel; a default-constructed or zero-initialized value is an uninitialized failure.
- A failure requires a non-zero domain other than `domain::status` and a non-zero value. `make_error(domain, 0)`, a missing domain and the status domain all normalize to the uninitialized failure, never to success.
- Success belongs to `Status` / `Result<T>`: `Status{}` is an uninitialized failure and `Status::success()` is the only explicit success state. `Result<T>` carries either `T` or an `Error`. Success uses the reserved `domain::status` discriminant, so zero-initialization, a forgotten assignment and C ABI zero-fill all fail closed.
- `DomainId` is a 64-bit mask layout: 4 owner bits, 12 module bits and 48 local bits. `0` is invalid. EPCD owns only its built-ins and reserves the SKL and user masks; SKL modules allocate their own module/local ids inside the SKL mask. EPCD does not maintain a module-ID registry; uniqueness is an SKL-wide convention. The reserved owner kinds are never portable identities.
- EPCD does not define SKL module error tables. Each SKL module owns its codes, messages and condition mappings; EPCD provides only the identity protocol and the static-domain/provider machinery.
- `GenericCondition` mirrors the `std::errc` condition set with frozen numeric values. It always belongs to `domain::condition`, which never depends on a provider being loaded.
- Unknown or foreign conditions classify as `GenericCondition::unknown`; they are never silently treated as "no condition".
- Cross-domain equivalence (`Error == ErrorCondition`) is not part of the value types: it requires a category mapping. `ErrorCategoryRef::equivalent` and the ABIX proxy provide it when a provider is available.
- `DomainDescriptor::interface_hash` is a 64-bit compatibility tag, not ABIX's full 128-bit `InterfaceId`. The ABIX adapter validates the authoritative id and method signatures during binding; a static domain table uses zero.

## Static domains

A static table is immutable, allocation-free and safe to read from any thread:

```cpp
#define EXAMPLE_ERRORS(X)                                             \
    X(address_in_use, 1, "Address already in use",                    \
      ::skl::epcd::GenericCondition::address_in_use)                  \
    X(timeout, 2, "Operation timed out",                              \
      ::skl::epcd::GenericCondition::timed_out)

EPCD_DEFINE_STATIC_DOMAIN(ExampleError,
    ::skl::epcd::make_skl_domain(0x001, 0x0001), "EXAMPLE", EXAMPLE_ERRORS);
```

The module id and local id are chosen by the owning module; the values above are illustrative. EPCD only reserves the SKL mask. This generates `ExampleError`, `ExampleError_domain`, and typed `make_error` / `default_condition` / `message` / `to_string` / `find_error` overloads. A table value cannot be zero: the macro rejects it with a `static_assert` because zero is reserved for `Status` success. The messages are untranslated English fallbacks; localized text belongs to SICU. Unknown codes map to `unknown`, never to `none`.

### Typed / erased layering

Each static-domain macro also generates typed values:

- `Type_error` / `Type_error_code`: `BasicError<Type_tag>`, one 32-bit `ErrorValue`;
- `Type_status`: `BasicStatus<Type_tag>`, also one 32-bit value;
- `make_basic_error(Type)` / `make_basic_status(Type)`;
- `erase()` converts to the 16-byte `Error` / `Status` at an API/ABI boundary.
- `erase_erased()` converts to a process-local 16-byte `ErasedError`; `ErasedError::to_error()` then produces the persistent `Error` identity.

`ErasedError` is an optional middle layer: it stores a domain pointer plus an `ErasedPayload`, so it can carry runtime domains and pointer payloads. It is valid only for the current process and object lifetime. The domain pointer never enters `Error`; persistence, cross-DLL and shared-memory records use only the 16-byte `Error`.

The domain is a compile-time tag and does not occupy runtime storage:

```cpp
constexpr auto typed = make_basic_error(ExampleError::timeout);
static_assert(sizeof(typed) == 4);
static_assert(typed.domain_id == ExampleError_tag::id);
static_assert(typed == GenericCondition::timed_out);  // Core-level static comparison
const Error erased = typed.erase();                   // 16-byte boundary form
```

`ErrorValue` is a frozen 32-bit enumerated code, not a payload. File, line, backtrace and other rich context belong to `Diagnostic`.

### Monadic Result

`Result<T>` provides `map` and `and_then`; failures propagate automatically:

```cpp
Result<int> parsed = parse(input);
Result<int> doubled = std::move(parsed).map([](int v) { return v * 2; });
Result<int> checked = std::move(doubled).and_then(check_range);
```

`Result<void>` supports the same operations.

## Provider ABI

`ErrorCategoryVTable` is a plain fixed-layout table of function pointers. It has no C++ virtual functions, STL types or allocator. The mandatory entries are `descriptor`, `name`, `message`, `default_condition` and `equivalent`.

Text is UTF-8 in a caller-owned buffer:

- the return value is the required byte length, excluding the NUL;
- `capacity` includes the NUL;
- a null buffer or zero capacity performs a size query only;
- the copy is truncated safely when the buffer is too small.

`ErrorCategoryRef::bind` validates the vtable size, version, function pointers and domain descriptor. An invalid provider fails closed: text queries return 0, conditions become `unknown`, equivalence is false. A `StaticCategory` adapts an X-macro table to the same ABI with no allocation.

`EPCD::Interface` turns those five entries into an ABIX Interface method table (`ErrorCategoryTraits`). Consumers can bind through an `InterfaceCatalog` or a discovered method table; every call is a plain indirect call after binding. The provider object, or the module lease that owns it, must outlive the proxy. A saved `Error` never keeps a provider alive.

## Registry and lifecycle

`CategoryRegistry<Capacity>` maps a stable `DomainId` to one active provider. Registration is intentionally **not** a hot-update mechanism:

- `add` rejects a duplicate domain; there is no provider-level replace.
- An error domain belongs to a specific DLL module instance. Replacing an error provider means unloading and reloading the whole DLL.
- `add_static` registers a process-lifetime domain, such as `CoreError`.
- `remove` stops future lookups but does not invalidate existing handles.
- `remove_module` removes every domain owned by one ABIX `ModuleInstanceId`.
- `acquire` returns a `CategoryHandle`; for a dynamic provider that handle holds a `ModuleLease`, so the DLL cannot be unmapped while a call is in flight.
- `describe(code, buffer, capacity)` acquires, queries and releases in one call, then falls back to a stable numeric form when no provider is available.

The registry lock is never held while calling provider code or while acquiring a lease; the lease acquisition happens after the entry is copied. Module drain is owned by ABIX: `begin_unload` → `wait_for_idle`, and a timeout leaves the module draining rather than forcing an unmap.

## ABI layout

The value types are frozen by compile-time assertions:

| Type               | Size | Alignment | Fields                                                               |
| ------------------ | ---- | --------- | -------------------------------------------------------------------- |
| `Error`            | 16   | 8         | `domain` at 0, `value` at 8, 4 bytes tail padding                    |
| `Status`           | 16   | 8         | `domain` at 0, `value` at 8, 4 bytes tail padding                    |
| `ErrorCondition`   | 16   | 8         | `domain` at 0, `value` at 8, 4 bytes tail padding                    |
| `DomainDescriptor` | 24   | 8         | `domain` at 0, `interface_hash` at 8, `version` at 16, `flags` at 20 |

Serialization must write the named fields, not the object representation, so tail padding never becomes part of the identity. `Result<T>` is a header-only convenience type and is not part of the cross-DLL ABI; pass `Error` or `Status` across DLL boundaries.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Tests require Catch2 3. Install rules are enabled by default when EPCD is the top-level project (`EPCD_INSTALL=ON`).

Error-path benchmarks are disabled by default; they require Google Benchmark, GTest and Boost.Outcome:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build -j
```

See [`bench/README.md`](bench/README.md); first-pass results and analysis are in [`docs/bench/README.md`](docs/bench/README.md).

### Runtime profile

The low-level SKL ecosystem (ABIX, EPCD and future foundation libraries) shares one build variable:

```sh
-DSKL_RUNTIME_PROFILE=stl   # default: STL synchronization/containers/variant allowed
-DSKL_RUNTIME_PROFILE=c     # no STL synchronization/containers: ABIX uses pthread/SRWLOCK

-DSKL_RUNTIME_NO_EXCEPTIONS=ON   # default: low-level libraries build with -fno-exceptions
-DSKL_RUNTIME_NO_RTTI=ON         # default: low-level libraries build with -fno-rtti
```

Rules:

- `SKL_RUNTIME_PROFILE` is a low-level ecosystem variable, not an application variable.
- Any low-level component that sets it forces the whole build tree to that value; ABIX and EPCD must not use different profiles. The profile is resolved at configure time, so changing it requires reconfiguring and rebuilding the affected low-level components.
- Applications select their own profile variable and map it to `SKL_RUNTIME_PROFILE` when consuming SKL.
- `ABIX_RUNTIME_PROFILE=default|c` is still accepted as a compatibility input; `default` maps to `stl`.
- `EPCD::Core` exports `SKL_EPCD_PROFILE_C` or `SKL_EPCD_USE_STL`. In the `c` profile `Result<T>` uses a tagged union and does not include `<variant>`.
- `EPCD::Interface` also exports `SKL_ABIX_PROFILE_C` and links the platform thread library in the `c` profile.
- An installed ABIX has a fixed profile. If it disagrees with `SKL_RUNTIME_PROFILE`, configuration fails clearly: rebuild ABIX or select the installed profile.
- The `c` profile removes STL synchronization/containers/variant; it is not a pure-C or fully freestanding profile. ABIX runtime still uses `<atomic>` and other compile-time/language facilities.
- `SKL_RUNTIME_NO_EXCEPTIONS` / `SKL_RUNTIME_NO_RTTI` follow the same global propagation rule. They apply only to low-level library targets; applications and tests are not forced to compile with `-fno-exceptions` / `-fno-rtti`.

`EPCD::Interface` is enabled by default. CMake first tries an installed package:

```cmake
find_package(ABIX 0.4.0 CONFIG QUIET COMPONENTS runtime)
```

If ABIX is not installed, `FetchContent` clones the ABIX repository (`https://github.com/Sukanle/ABIX.git`, tag `v0.4.0` by default) into `dependencies/ABIX` and adds it in runtime-only mode. ABIX's nested MICS submodule is initialized as well; SSH submodule URLs are rewritten to HTTPS first. The checkout is cached outside the build tree, reused on subsequent configures, and excluded from Git. Delete `dependencies/ABIX` (or the whole directory) to refetch. This requires Git and network access to GitHub.

Override the source, revision or cache location when needed:

```sh
cmake -S . -B build \
  -DEPCD_ABIX_REPOSITORY=https://github.com/your/ABIX.git \
  -DEPCD_ABIX_TAG=main \
  -DEPCD_DEPENDENCIES_DIR=/path/to/dependencies
```

For an offline/local checkout, point FetchContent at it. The override is used in place and is not copied into `dependencies/`:

```sh
cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_ABIX=/path/to/ABIX
```

AMC, DLL variants, ABIX tests, benchmarks and the aggregate `ABIX::ABIX` target are not built. Set `EPCD_BUILD_INTERFACE=OFF` for a Core-only build. An installed `EPCD::Interface` requires `find_package(ABIX 0.4.0 COMPONENTS runtime)`; the installed package does not embed ABIX source.

## Roadmap

Phase 3 is implemented: domain registration, duplicate detection, `CategoryHandle` leases and unload-safe in-flight calls. Errors are bound to their DLL and are **not** hot-updated: replacing an error provider means unloading and reloading the whole DLL, with ABIX responsible for draining in-flight calls. Phase 4 adds `std::error_code` / `std::error_condition` adapters, Phase 5 integrates SICU translation, and Phase 6 migrates AMC and other SKL modules.

## License

Apache License 2.0. See [`LICENSE`](LICENSE).
