# WCAS error-code snapshot

Source: WCAS repository, `include/SKL/WCAS/Error.h` Repository snapshot: WCAS `e18d56e` (2026-10-31)

WCAS owns this table. It is archived here only to make migration and review possible; EPCD must not include it in its own build.

## Current values

| Value    | Enumerator                   | Message                                                                                    | `std::errc` mapping      |
| -------- | ---------------------------- | ------------------------------------------------------------------------------------------ | ------------------------ |
| `0x0001` | `no_wayland_session`         | No Wayland session is available to proxy into.                                             | fallback to own category |
| `0x0002` | `missing_runtime_dir`        | XDG_RUNTIME_DIR is not set; no runtime directory for the seat socket.                      | fallback to own category |
| `0x0003` | `socket_bind_failed`         | Could not create or bind the agent seat socket.                                            | `address_in_use`         |
| `0x0004` | `xwayland_bridge_failed`     | XWayland bridge failed to start or serve.                                                  | `protocol_not_supported` |
| `0x0005` | `xwayland_authority_failed`  | XWayland xauth credential setup failed.                                                    | `permission_denied`      |
| `0x0006` | `peer_credentials_not_valid` | Kernel peer credentials could not be read or did not validate.                             | `permission_denied`      |
| `0x0007` | `frame_capture_failed`       | Reading or decoding the app's rendered frame failed.                                       | `io_error`               |
| `0x0008` | `input_injection_failed`     | Synthesizing or delivering input events to the app failed.                                 | `io_error`               |
| `0x0009` | `process_spawn_failed`       | Spawning or supervising a helper process or worker thread failed.                          | `no_child_process`       |
| `0x000A` | `io_error`                   | An underlying I/O operation failed.                                                        | `io_error`               |
| `0x000B` | `native_wayland_timeout`     | The application did not produce a stable capturable native Wayland surface before timeout. | `timed_out`              |
| `0x000C` | `feature_not_implemented`    | This capability is intentionally not implemented in the C++ phase-one migration.           | `not_supported`          |
| `0x00FF` | `unspecified`                | Any other failure that does not fit a dedicated variant.                                   | fallback to own category |

## Migration note

- Keep the numeric values above; they are WCAS's stable local error values.
- WCAS chooses its SKL module ID and local domain IDs, then builds domain IDs with `make_skl_domain`.
- The `std::error_category` adapter is WCAS's concern; EPCD only needs the provider/static table form.
- EPCD's own `CoreError` is not part of this table.
