# SKL error-code migration archive

> Snapshot date: 2026-10-31
>
> This directory is an archive, not a build input. It can be deleted once every SKL module has migrated its error table to its own repository.

## Decision

EPCD no longer owns or defines SKL-ecosystem error codes. It provides only:

- the 64-bit `DomainId` owner/module/local mask layout;
- the `SKL` and `USR` masks;
- the static-domain X-macro and the provider/registry infrastructure.

Every SKL module owns its error enum, messages, condition mapping and domain IDs. EPCD only reserves the SKL mask; it does not assign module IDs or local domain IDs.

EPCD's own `CoreError` table stays in `include/SKL/EPCD/Core/CoreErrors.h`; it is not part of this archive.

## Current state at snapshot

- EPCD production code contains only `CoreError`.
- The WCAS error table lives in the WCAS repository at `include/SKL/WCAS/Error.h`.
- ABIX native status enums live in ABIX's DLL/Interface headers.
- AMC, SICU and SRCU had no error table in this workspace snapshot.
- EPCD tests previously used the flat `0x100..0xFFFF` SKL range for fixtures. They now use the USR/plugin mask, so test data is not presented as an SKL error table.

## Files

| File                                                                 | Contents                                                   |
| -------------------------------------------------------------------- | ---------------------------------------------------------- |
| [`domain-id-migration.md`](domain-id-migration.md)                   | Old flat ranges, new mask layout and mapping rules         |
| [`wcas-errors.md`](wcas-errors.md)                                   | WCAS error-code snapshot (source: WCAS `e18d56e`)          |
| [`abix-native-errors.md`](abix-native-errors.md)                     | ABIX native status enums snapshot (source: ABIX `6d3a34c`) |
| [`legacy-static-domain-example.md`](legacy-static-domain-example.md) | The WCAS-style example removed from EPCD documentation     |

## Migration steps for an SKL module

1. Keep its existing `ErrorValue` numbers; they remain the stable local codes.
2. Choose a 12-bit module ID and one or more 48-bit local domain IDs. Record them in the module's own documentation.
3. Build its `DomainId` values with `skl::epcd::make_skl_domain(module_id, local_id)`.
4. Define its static table in its own repository using `EPCD_DEFINE_STATIC_DOMAIN`, or expose a dynamic `ErrorCategory` provider.
5. Register the static table or provider with EPCD's `CategoryRegistry` when the module is active.
6. Remove any use of the legacy flat SKL range (`0x100..0xFFFF`).

Do not copy another module's error enum into EPCD. A module's error table stays with that module's source and release cycle.
