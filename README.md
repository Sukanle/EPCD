# EPCD

<p align="center">
  English · <a href="README_ZH.md">中文</a>
</p>

EPCD (Error Plugins and Cross DLL) is the SKL error-identity layer. It keeps error identity independent of plugin load state and leaves error behavior and presentation to optional providers.

The repository currently implements **Phase 1 (core value types)** and **Phase 2 (static domains and the ABIX error-category provider)**. On the `mcpp` branch the library has three layers:

- **Stable C ABI**: `skl.epcd.capi` (provider / text / category ref) and `skl.epcd.interface-capi` (registry / handle) are shared libraries that export only `epcd_*`.
- **C++ convenience layer**: `skl.epcd` and `skl.epcd.interface` provide values, templates, static-domain macros and thin wrappers; registry, provider dispatch, text and lease logic live in the C ABI.
- **Macro layer**: `skl.epcd.macros` owns the only macro header, used after `import skl.epcd`.

## Current API

The `mcpp` branch is the C++23 module line; `main` keeps the old CMake/C++17 header line.

| Module / header                       | Contents                                                                                              |
| ------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| `import skl.epcd;`                    | `DomainId`, `ErrorValue`, `Error`, `Status`, `Result`, `ErrorCondition`, static domains, provider ABI |
| `import skl.epcd.interface;`          | ABIX `ErrorCategoryTraits`, `ErrorCategoryProxy`, `CategoryRegistry`; also re-exports `skl.epcd`      |
| `#include <SKL/EPCD/Macros.h>`        | `EPCD_DEFINE_STATIC_DOMAIN`, `EPCD_TRY`, `EPCD_TRY_VOID`; requires `import skl.epcd` first            |
| `#include <SKL/EPCD/CABI/Category.h>` | Stable C ABI: `epcd_*` provider / text / category ref                                                 |
| `#include <SKL/EPCD/CABI/Registry.h>` | Stable C ABI: `epcd_registry_*` / `epcd_category_handle_*`                                            |

Packages and modules:

| Package                   | Module                  | Purpose                                                                             |
| ------------------------- | ----------------------- | ----------------------------------------------------------------------------------- |
| `skl.epcd.capi`           | none                    | Stable C ABI shared library: text, provider dispatch, category ref, static provider |
| `skl.epcd.interface-capi` | none                    | Stable C ABI shared library: registry and category handles                          |
| `skl.epcd`                | `skl.epcd`              | C++ convenience layer: values, static domains and thin provider wrappers; ABIX-free |
| `skl.epcd.interface`      | `skl.epcd.interface`    | ABIX Interface adapter; thin registry wrapper                                       |
| `skl.epcd.macros`         | none                    | The single macro header `SKL/EPCD/Macros.h`                                         |
| `skl.epcd.test.support`   | `skl.epcd.test.support` | mtest benchmark compatibility layer and shared workloads                            |

Source layout:

| Path                                        | Contents                                                                   |
| ------------------------------------------- | -------------------------------------------------------------------------- |
| `packages/epcd/modules/`                    | `skl.epcd` module and partitions                                           |
| `packages/epcd/src/`                        | Non-template implementation units (`module skl.epcd;`)                     |
| `packages/interface/modules/`               | `skl.epcd.interface` and its partitions                                    |
| `packages/interface/src/`                   | Non-template adapter implementation units                                  |
| `packages/capi/`                            | C ABI headers and provider / text / ref / static implementation (`epcd_*`) |
| `packages/interface-capi/`                  | C ABI registry / handle implementation (`epcd_registry_*`)                 |
| `packages/macros/include/SKL/EPCD/Macros.h` | Registration and propagation macros                                        |
| `packages/*/tests/`                         | mtest test programs                                                        |

## Semantics

- `Error` is a stable `{ DomainId, ErrorValue }` failure identity. It owns no category pointer, string or provider object and remains storable after plugin unload. An `Error` is always a failure: it has no `ok()` and no success sentinel; a default-constructed or zero-initialized value is an uninitialized failure.
- A failure requires a non-zero domain other than `domain::status` and a non-zero value. `make_error(domain, 0)`, a missing domain and the status domain all normalize to the uninitialized failure, never to success.
- Success belongs to `Status` / `Result<T>`: `Status{}` is an uninitialized failure and `Status::success()` is the only explicit success state. `Result<T>` carries either `T` or an `Error`. Success uses the reserved `domain::status` discriminant, so zero-initialization, a forgotten assignment and C ABI zero-fill all fail closed.
- `DomainId` is a 64-bit mask layout: 4 owner bits, 12 module bits and 48 local bits. `0` is invalid. Owner `0` is EPCD, owner `1` is SKL, and owners `2..15` are user-defined namespaces. EPCD does not assign specific user owners. Each namespace allocates its own module/local ids; uniqueness is an owner-wide convention. Numeric equality defines identity: EPCD records the identity and does not authenticate where an error came from.
- EPCD does not define SKL module error tables. Each SKL module owns its codes, messages and condition mappings; EPCD provides only the identity protocol and the static-domain/provider machinery.
- `GenericCondition` mirrors the `std::errc` condition set with frozen numeric values. It always belongs to `domain::condition`, which never depends on a provider being loaded.
- Unknown or foreign conditions classify as `GenericCondition::unknown`; they are never silently treated as "no condition".
- Cross-domain equivalence (`Error == ErrorCondition`) is not part of the value types: it requires a category mapping. `ErrorCategoryRef::equivalent` and the ABIX proxy provide it when a provider is available.
- `DomainDescriptor::interface_hash` is a 64-bit compatibility tag, not ABIX's full 128-bit `InterfaceId`. The ABIX adapter validates the authoritative id and method signatures during binding; a static domain table uses zero.

## DomainId layout

```text
63..60  owner: 0 = EPCD, 1 = SKL, 2..15 = user-defined
59..48  module id: 12 bits, allocated by the owner namespace
47..0   local domain id: 48 bits, allocated by the module
```

Factories and classification:

```cpp
skl::epcd::make_skl_domain(module_id, local_id);              // owner 1
skl::epcd::make_user_domain(owner, module_id, local_id);      // owner 2..15
skl::epcd::is_epcd_domain(id);
skl::epcd::is_skl_domain(id);
skl::epcd::is_user_domain(id);
skl::epcd::is_allocatable_domain(id);                         // SKL and user owners
```

`make_user_domain` returns `invalid_domain` when the owner is outside `2..15`. This prevents accidental use of the EPCD/SKL namespaces in normal construction; it is not a security or provenance check. Owner assignments are ecosystem conventions, and identical numeric domain ids intentionally denote the same error identity.

### Migration from 0.2.1

`owner_usr`, `owner_reserved`, `usr_domain_mask`, `reserved_domain_mask`, `make_usr_domain`, `is_usr_party_domain`, `is_skl_party_domain` and `is_reserved_domain` are removed. Replace owner-2 construction with `make_user_domain(2, module_id, local_id)` and use `is_skl_domain` / `is_user_domain` for classification. Owners `8..15` are now ordinary user namespaces, not reserved values. The binary layout and descriptor version are unchanged; this is a source-breaking API revision released as 0.3.0.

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

The module id and local id are chosen by the owning module; the values above are illustrative. EPCD supplies the identity layout and its factories, not ownership verification. This generates `ExampleError`, `ExampleError_domain`, and typed `make_error` / `default_condition` / `message` / `to_string` / `find_error` overloads. A table value cannot be zero: the macro rejects it with a `static_assert` because zero is reserved for `Status` success. The messages are untranslated English fallbacks; localized text belongs to SICU. Unknown codes map to `unknown`, never to `none`.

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

`skl.epcd.interface` turns those five entries into an ABIX Interface method table (`ErrorCategoryTraits`). Consumers can bind through an `InterfaceCatalog` or a discovered method table; every call is a plain indirect call after binding. The provider object, or the module lease that owns it, must outlive the proxy. A saved `Error` never keeps a provider alive.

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

`mcpp` 2026.12.29.1 or newer (a C++23 module toolchain) is required for Form A archive path dependencies and the root-owned `cxx_runtime` contract. ABIX 0.7.1 and MICS 0.1.3 are resolved from the mcpp index by default, so no sibling checkout is needed:

```sh
mcpp build --workspace
mcpp test --workspace
```

Local ABIX/MICS development must opt in explicitly in the root `[workspace.dependencies]` table: replace the default version entries with path overrides beside this checkout and keep `override = true`:

```toml
[workspace.dependencies]
skl.abix.error = { path = "../ABIX/packages/error", override = true }
skl.abix.interface = { path = "../ABIX/packages/interface", override = true }
skl.abix.model = { path = "../ABIX/packages/model", override = true }
skl.mics = { path = "../MICS/packages/mics", override = true }
```

`override = true` makes every requester in the graph use the same declaration. This matters when several repositories depend on ABIX (for example AMC depends on both EPCD and ABIX, and EPCD also depends on ABIX): package manifests state plain index versions, while the consuming workspace selects one local checkout or one index version instead of pulling duplicate copies of the same version.

The `mcpp` branch no longer maintains `CMakeLists.txt`, `cmake/`, `include/`, `src/` or `test/`; the old CMake/C++17 consumption path stays on `main`.

### Packages and targets

- `skl.epcd.capi`: shared C ABI library exporting `epcd_*`; it carries the C headers, provider/text/category-ref and static-provider implementation.
- `skl.epcd.interface-capi`: shared C ABI library exporting `epcd_registry_*` / `epcd_category_handle_*`; it uses ABIX modules for leases.
- `skl.epcd`: static C++ module library linking `skl.epcd.capi`; its dependency closure has no ABIX.
- `skl.epcd.interface`: static C++ module library linking `skl.epcd.interface-capi`; depends on `skl.abix.interface`, `skl.abix.error`, `skl.abix.model` and `skl.mics`.
- `skl.epcd.macros`: the macro header; its include directory is propagated.
- `skl.epcd.test.support`: mtest benchmark compatibility layer and shared workloads.

### Macros and import order

The macro header contains only `#define`s. Every expansion references names exported by the module:

```cpp
module;
#include <SKL/EPCD/Macros.h>

export module my.errors;
import skl.epcd;
import skl.epcd.interface;   // only for registry helpers

export namespace my::errors {
EPCD_DEFINE_STATIC_DOMAIN(ExampleError,
    ::skl::epcd::make_skl_domain(0x001, 0x0001), "EXAMPLE", EXAMPLE_ERRORS);
}
```

`EPCD_TRY` / `EPCD_TRY_VOID` have the same requirement. Removing the import makes the macro use fail to compile, which is the strongest ordering rule the module system can express.

### Runtime profile

The mcpp line defaults to the stl profile and keeps module interfaces exception-neutral. `SKL_EPCD_PROFILE_C` (the tagged-union `Result<T>` branch) and `-fno-exceptions` / `-fno-rtti` are separate low-level variant builds: every component in one build tree uses the same profile and the variant is not mixed with the default mtest matrix.

### C++ runtime contract

The shared C ABI libraries deliberately state no `cxx_runtime`. Since mcpp 2026.12.29.1 the key is read from the build root (mcpp#1168): a program states the contract for every shared library it loads, while a library's own statement only applies when the library itself is the root of a build. A macOS consumer that shares the system libc++ with EPCD states it once for the whole build:

```toml
[target.'cfg(os = "macos")']
cxx_runtime = "host-coupled"
```

On platforms where the format default applies, the same EPCD shared library is built self-contained, toolchain-coupled or host-coupled according to the consuming root, not according to a contract baked into the library manifest.

### C ABI example

```c
#include <SKL/EPCD/CABI/Registry.h>

epcd_registry *registry = epcd_registry_create(8);
epcd_category_handle *handle = NULL;
epcd_registry_add_static(registry, &my_domain);
epcd_registry_acquire(registry, my_domain.descriptor.domain, &handle);
char text[64];
epcd_category_handle_message(handle, 1, text, sizeof(text));
epcd_category_handle_release(handle);
epcd_registry_destroy(registry);
```

The C ABI shared libraries publish only `epcd_*`; mcpp names them by target (`libcapi.so` / `libinterface-capi.so` in the workspace, and package-qualified names when consumed as dependencies). The C++ modules are thin wrappers over those functions.

The host can also own the allocation policy (the same model as ABIX):

```c
#include <SKL/EPCD/CABI/Allocator.h>

static void *my_alloc(void *ctx, size_t size, size_t align);
static void my_free(void *ctx, void *ptr);

const epcd_allocator allocator = {
    EPCD_ALLOCATOR_ABI_VERSION, sizeof(epcd_allocator), ctx, my_alloc, my_free,
};
epcd_allocator_set(&allocator);   /* before the first EPCD allocation */
```

`epcd_allocator_set` is accepted once; the default is the platform aligned malloc/free. Installing after the first allocation returns `EPCD_ALLOCATOR_TOO_LATE`; a second install returns `EPCD_ALLOCATOR_ALREADY_SET`.

### Benchmarks

The error-path benchmarks live beside the module they measure, under `tests/bench`, and are handled by mtest:

| Path                              | Contents                                                  |
| --------------------------------- | --------------------------------------------------------- |
| `packages/epcd/tests/bench/`      | propagation, mixed, tail, regime, fault                   |
| `packages/interface/tests/bench/` | provider / registry / proxy boundary costs                |
| `packages/test-support/`          | Google Benchmark compatibility layer and shared workloads |

```sh
mcpp test                                  # all members: unit + interface + benchmarks
mcpp test -p skl.epcd workload_smoke      # workload correctness only
mcpp test -p skl.epcd bench_models        # one benchmark program
python3 scripts/run_bench.py --cpu 2 --repetitions 3
```

See [`docs/bench/mcpp.md`](docs/bench/mcpp.md) for the mtest `Bench` port, the `std::expected` baseline and the portable fault injector. The old CMake/Google Benchmark suite stays on `main`.

## Roadmap

Phase 3 is implemented: domain registration, duplicate detection, `CategoryHandle` leases and unload-safe in-flight calls. Errors are bound to their DLL and are **not** hot-updated: replacing an error provider means unloading and reloading the whole DLL, with ABIX responsible for draining in-flight calls. Phase 4 adds `std::error_code` / `std::error_condition` adapters, Phase 5 integrates SICU translation, and Phase 6 migrates AMC and other SKL modules.

## License

Apache License 2.0. See [`LICENSE`](LICENSE).
