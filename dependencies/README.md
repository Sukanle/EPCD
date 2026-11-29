# Dependency checkout

This directory holds the dependency checkouts that EPCD's CMake fallback creates
when an installed package cannot be found.

When `find_package(ABIX 0.4.0 CONFIG COMPONENTS runtime)` fails, the build uses CMake
`FetchContent` to clone ABIX (including its MICS submodule) here:

```text
dependencies/
└── ABIX/          # https://github.com/Sukanle/ABIX.git (MICS in ABIX/MICS)
```

ABIX is configured as a runtime-only subproject. Its bundled MICS is kept
build-tree-only. No other dependency is fetched: Catch2 is only needed for the
test suite and must be installed by the user (for example through the system
package manager or `find_package(Catch2 3 CONFIG)`).

Notes:

- This is **not** a source directory for EPCD. Do not edit files here.
- These checkouts are **not tracked** by Git; only this README is tracked.
- There is no separate requirements list or maintenance workflow for this
  directory. Delete it at any time and CMake will re-create it on the next
  configure. An existing checkout is reused directly; passing a different
  `EPCD_ABIX_TAG` does not update it automatically, so delete `ABIX/` (or the
  whole directory) when you need a refresh.
- To use a specific ABIX revision (the default is the released `v0.4.0`
  branch/tag), pass `-DEPCD_ABIX_TAG=<ref>` when configuring. The MICS revision
  comes from ABIX's submodule pointer.
- Set `-DEPCD_DEPENDENCIES_DIR=<path>` to cache the checkouts somewhere other
  than this directory.
- Set `-DFETCHCONTENT_SOURCE_DIR_ABIX=<path>` to build against an existing ABIX
  source tree without fetching or modifying this directory.
- Prefer installing ABIX and passing `-DABIX_DIR=<prefix>/lib/cmake/ABIX` when
  you want a reproducible build that does not download dependencies.
- On CI, cache this directory with `actions/cache` keyed by the resolved ABIX
  revision.
