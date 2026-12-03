# DomainId migration map

## Legacy flat layout (before this change)

| Range                                             | Owner          | Notes                           |
| ------------------------------------------------- | -------------- | ------------------------------- |
| `0x0000'0000'0000'0000`                           | invalid        | never a domain                  |
| `0x0000'0000'0000'0001` - `0x00FF`                | EPCD built-ins | unchanged                       |
| `0x0000'0000'0000'0100` - `0xFFFF`                | SKL ecosystem  | flat range, no module ownership |
| `0x0000'0000'0001'0000` - `0x7FFF'FFFF'FFFF'FFFF` | user/plugin    | flat range                      |
| `0x8000'0000'0000'0000` - `0xFFFF'FFFF'FFFF'FFFF` | reserved       | never portable                  |

The flat SKL range did not say which module owned which number. That is exactly the part EPCD no longer manages.

## New mask layout

```text
63..60   owner kind
           0 = EPCD
           1 = SKL ecosystem
           2 = user/plugin
           8..15 = reserved
59..48   module id (12 bits), allocated by the owner
47..0    local domain id (48 bits), allocated by the module
```

Constants:

```cpp
skl::epcd::domain_owner_mask      // 0xF000'0000'0000'0000
skl::epcd::domain_module_mask     // 0x0FFF'0000'0000'0000
skl::epcd::domain_local_mask      // 0x0000'FFFF'FFFF'FFFF
skl::epcd::skl_domain_mask        // 0x1000'0000'0000'0000
skl::epcd::usr_domain_mask        // 0x2000'0000'0000'0000
```

Helpers:

```cpp
skl::epcd::make_skl_domain(module_id, local_id);
skl::epcd::make_usr_domain(module_id, local_id);
skl::epcd::domain_owner(id);
skl::epcd::domain_module(id);
skl::epcd::domain_local(id);
```

## Mapping rule

For a module that previously used an SKL flat ID:

```text
old:  0x0100 + local
new:  make_skl_domain(<module-owned id>, local)
```

The `local` value is the module's own domain selector. The module ID is chosen and documented by that module; EPCD does not assign it. Error **values** inside a domain are not part of `DomainId` and do not change during this migration.

Examples (module IDs are illustrative only):

| Owner | Module id      | Local id | `DomainId`                              |
| ----- | -------------- | -------- | --------------------------------------- |
| WCAS  | `<wcas-owned>` | `0x0001` | `make_skl_domain(<wcas-owned>, 0x0001)` |
| ABIX  | `<abix-owned>` | `0x0001` | `make_skl_domain(<abix-owned>, 0x0001)` |

EPCD built-ins are unchanged: `core = 1`, `condition = 2`, `std_compat = 3`, `diagnostic = 4`.

## Rules

- EPCD does not maintain a module-ID registry. The SKL ecosystem must agree on module-ID ownership outside EPCD; EPCD only reserves the mask and provides `make_skl_domain`.
- Do not reuse an old flat SKL ID as a new module-local ID without recording the mapping in the owning module.
- A module ID is unique within the SKL ecosystem; local IDs are unique within that module.
- Owner kinds `3..7` are unassigned and must not be used as provider descriptors.
- Released IDs are permanent. A new meaning needs a new ID.
- The reserved owner kinds (`8..15`) are never persisted or compared across builds.
