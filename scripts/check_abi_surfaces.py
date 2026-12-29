#!/usr/bin/env python3
"""Check EPCD ABI surfaces and shared-library loading.

The EPCD C ABI packages publish only ``epcd_*`` entry points and must be
loadable on their own with ``dlopen(..., RTLD_NOW)``. This check is run after
the Linux CI build so a symbol leak or a broken shared-library dependency does
not silently ship.

Usage:
    python3 scripts/check_abi_surfaces.py [--bin <dir>]
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

# Library name -> package directory below target/<target>/<profile>/bin/.
# mcpp 2026.12.29.1 places each package's products in its own directory.
CAPI_LIBS = {
    "libcapi.so": "capi",
    "libinterface-capi.so": "interface-capi",
}

CXX_SYMBOL = re.compile(r"^_Z[A-Za-z0-9_]*skl")


def dynamic_symbols(path: Path) -> set[str]:
    output = subprocess.run(
        ["nm", "-D", "--defined-only", str(path)],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    return {line.split()[-1] for line in output.splitlines() if len(line.split()) >= 3}


def load_only(path: Path) -> str | None:
    # The products of a build live in target/<target>/<profile>/bin/<package>/;
    # dependency shared libraries are staged beside them for tests, or stay in
    # the engine's target/.build/*/bin/. Make both visible to the loader while
    # checking the C ABI library itself.
    search_dirs = [path.parent]
    search_dirs.extend(p for p in path.parent.parent.iterdir() if p.is_dir())
    search_dirs.extend(p for p in Path("target").glob(".build/*/bin") if p.is_dir())
    env = os.environ.copy()
    existing = env.get("LD_LIBRARY_PATH")
    entries = [str(p) for p in search_dirs]
    if existing:
        entries.append(existing)
    env["LD_LIBRARY_PATH"] = os.pathsep.join(entries)
    probe = "import ctypes, os, sys; ctypes.CDLL(sys.argv[1], mode=os.RTLD_NOW)"
    completed = subprocess.run(
        [sys.executable, "-c", probe, str(path)],
        env=env,
        capture_output=True,
        text=True,
    )
    if completed.returncode == 0:
        return None
    lines = [line for line in completed.stderr.splitlines() if line.strip()]
    return lines[-1] if lines else "RTLD_NOW failed"


def has_capi_libs(bin_dir: Path) -> bool:
    if all((bin_dir / pkg / name).is_file() for name, pkg in CAPI_LIBS.items()):
        return True
    # Older mcpp layouts placed the shared libraries directly in bin/.
    return all((bin_dir / name).is_file() for name in CAPI_LIBS)


def find_bin_dir() -> Path:
    candidates = sorted(
        (p for p in Path("target").glob("*/*/bin") if not p.parts[1].startswith(".") and has_capi_libs(p)),
        key=lambda p: p.stat().st_mtime,
        reverse=True,
    )
    if not candidates:
        raise SystemExit("no target/<triple>/<profile>/bin directory with EPCD C ABI libraries found")
    return candidates[0]


def library_path(bin_dir: Path, name: str) -> Path:
    packaged = bin_dir / CAPI_LIBS[name] / name
    return packaged if packaged.is_file() else bin_dir / name


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", type=Path, default=None)
    args = parser.parse_args()
    bin_dir = args.bin or find_bin_dir()
    print(f"checking {bin_dir}")

    failures: list[str] = []
    for name in CAPI_LIBS:
        lib = library_path(bin_dir, name)
        if not lib.is_file():
            failures.append(f"{name}: library not found in {bin_dir}")
            continue

        defined = dynamic_symbols(lib)
        cxx = {symbol for symbol in defined if CXX_SYMBOL.match(symbol)}
        exported = {symbol for symbol in defined if symbol.startswith("epcd_")}
        unexpected = {symbol for symbol in defined if not symbol.startswith("epcd_")}

        if cxx:
            failures.append(f"{name}: C ABI library exports {len(cxx)} C++ module symbols: {sorted(cxx)[:5]}")
        if not exported:
            failures.append(f"{name}: C ABI library defines no epcd_* symbol")
        if unexpected:
            failures.append(f"{name}: C ABI library exports non-epcd symbols: {sorted(unexpected)[:5]}")

        error = load_only(lib)
        if error is not None:
            failures.append(f"{name}: RTLD_NOW failed: {error}")

    if failures:
        print("\nFAIL")
        for failure in failures:
            print(f"  - {failure}")
        return 1

    print("OK: EPCD ABI surfaces and shared-library loading")
    return 0


if __name__ == "__main__":
    sys.exit(main())
