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
import ctypes
import os
import re
import subprocess
import sys
from pathlib import Path

CAPI_LIBS = (
    "libepcd-capi.so",
    "libepcd-interface-capi.so",
)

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
    try:
        ctypes.CDLL(str(path), mode=os.RTLD_NOW)
        return None
    except OSError as exc:
        return str(exc)


def find_bin_dir() -> Path:
    candidates = sorted(
        (p for p in Path("target").glob("*/[0-9a-f]*/bin") if (p / CAPI_LIBS[0]).is_file()),
        key=lambda p: p.stat().st_mtime,
        reverse=True,
    )
    if not candidates:
        raise SystemExit("no target/<triple>/<fingerprint>/bin directory with EPCD C ABI libraries found")
    return candidates[0]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", type=Path, default=None)
    args = parser.parse_args()
    bin_dir = args.bin or find_bin_dir()
    print(f"checking {bin_dir}")

    failures: list[str] = []
    for name in CAPI_LIBS:
        lib = bin_dir / name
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
