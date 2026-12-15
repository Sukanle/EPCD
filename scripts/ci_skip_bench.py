#!/usr/bin/env python3
"""Exclude benchmark test programs from the CI test gate.

Benchmarks are performance diagnostics, not functional tests, and are slow
enough to dominate a CI run. The package manifests keep them discoverable
locally so `mcpp test -p <pkg> bench` works; CI applies this narrowing to its
ephemeral checkout before `mcpp test --workspace`.
"""

from pathlib import Path

PACKAGES = ("epcd", "interface")
PATTERN = "!tests/bench/**"


def main() -> int:
    for name in PACKAGES:
        path = Path(f"packages/{name}/mcpp.toml")
        text = path.read_text(encoding="utf-8")
        if PATTERN in text:
            continue
        if "[test]" not in text:
            raise SystemExit(f"missing [test] section in {path}")
        updated = text.replace(
            'discover = ["tests/**/*.cpp"]',
            f'discover = ["tests/**/*.cpp", "{PATTERN}"]',
        )
        if updated == text:
            raise SystemExit(f"cannot update [test] discover in {path}")
        path.write_text(updated, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
