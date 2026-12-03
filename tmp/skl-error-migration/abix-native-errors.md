# ABIX native status enums snapshot

Source: ABIX repository, `include/SKL/ABIX/` Repository snapshot: ABIX `6d3a34c` (2026-10-25)

ABIX owns these native status enums. They are not EPCD error domains and must stay defined by ABIX; this archive is only a migration inventory.

## `CallError` (`DLL/Object.h`)

| Value | Name               |
| ----- | ------------------ |
| `0`   | `none`             |
| `1`   | `not_loaded`       |
| `2`   | `not_found`        |
| `3`   | `sig_mismatch`     |
| `4`   | `version_mismatch` |
| `5`   | `stale_handle`     |
| `6`   | `table_changed`    |
| `7`   | `invalid`          |
| `8`   | `load_failed`      |
| `9`   | `unloading`        |
| `10`  | `lock_timeout`     |

## `InterfaceStatus` (`Interface/Contract.h`)

| Value | Name                       |
| ----- | -------------------------- |
| `0`   | `ok`                       |
| `1`   | `invalid_table`            |
| `2`   | `duplicate_implementation` |
| `3`   | `capacity_exceeded`        |
| `4`   | `interface_not_found`      |
| `5`   | `version_mismatch`         |
| `6`   | `method_not_found`         |
| `7`   | `method_capacity_exceeded` |
| `8`   | `signature_mismatch`       |

## `ModuleStatus` (`Interface/ModuleRegistry.h`)

| Value | Name                          |
| ----- | ----------------------------- |
| `0`   | `ok`                          |
| `1`   | `already_registered`          |
| `2`   | `invalid_manifest`            |
| `3`   | `invalid_state`               |
| `4`   | `capacity_exceeded`           |
| `5`   | `interface_capacity_exceeded` |
| `6`   | `duplicate_interface`         |
| `7`   | `not_registered`              |
| `8`   | `busy`                        |

## `ManifestStatus` (`Interface/Module.h`)

| Value | Name                  |
| ----- | --------------------- |
| `0`   | `ok`                  |
| `1`   | `null_manifest`       |
| `2`   | `unsupported_version` |
| `3`   | `invalid_interface`   |
| `4`   | `invalid_binding`     |
| `5`   | `too_many_interfaces` |
| `6`   | `too_many_methods`    |

## Migration note

ABIX keeps these values as its own host-side compatibility surface. If ABIX later exposes an EPCD category, the EPCD `DomainId` must be chosen by ABIX under the SKL mask; EPCD does not renumber or reinterpret these enums.
