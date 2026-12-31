#!/usr/bin/env python3
"""
Version Sync Script for DocLang

When no target version is given, the release triple is derived from git tags
(vMAJOR.MINOR.PATCH). That version is synced to:
- pyproject.toml
- spec.md
- doclang/doclang.xsd
- tests/data/valid/ok_namespaced_and_versioned.dclg

An explicit MAJOR.MINOR.PATCH.devN changes the distribution version only.
Development builds do not publish a new specification or schema.

`doclang --version` reads the installed package metadata (see doclang.version).

Usage:
    python utils/sync_version.py              # release triple from latest git tag
    python utils/sync_version.py 0.4.0        # explicit target release version
    python utils/sync_version.py v0.4.0       # v-prefix accepted
    python utils/sync_version.py 0.12.1.dev1  # development build
"""

import argparse
import re
import sys
from pathlib import Path

from doclang.version import (
    _normalize_version,
    _release_version_triple,
    _validate_version,
    _version_from_git,
)


def resolve_sync_version(version_arg: str | None) -> str:
    """Explicit CLI version, or release triple from the latest git tag."""
    if version_arg is not None:
        try:
            return _normalize_version(version_arg)
        except ValueError as exc:
            print(f"Error: {exc}")
            sys.exit(1)

    current = _version_from_git()
    if current is None or not _validate_version(current):
        print(f"Error: Could not resolve version from git (got '{current}')")
        print("Run from a git checkout or pass an explicit version (e.g. 0.4.0)")
        sys.exit(1)

    return _release_version_triple(current)


def sync_version_in_xsd(file_path: Path, version: str) -> None:
    """Update version in doclang.xsd"""
    content = file_path.read_text(encoding="utf-8")

    # Schema version attribute in <xs:schema>: full MAJOR.MINOR.PATCH
    content = re.sub(r'(<xs:schema[^>]*\s+version=")[\d.]+(")', rf"\g<1>{version}\g<2>", content, flags=re.DOTALL)
    file_path.write_text(content, encoding="utf-8")


def sync_version_in_spec(file_path: Path, version: str) -> None:
    """Insert or update the Version line in spec.md immediately after the first h1."""
    major_minor = ".".join(version.split(".")[:2])
    content = file_path.read_text(encoding="utf-8")
    version_line = f"Version: {major_minor}"

    if re.search(r"^Version: [\d.]+$", content, re.MULTILINE):
        content = re.sub(
            r"^Version: [\d.]+$",
            version_line,
            content,
            count=1,
            flags=re.MULTILINE,
        )
    else:
        content = re.sub(
            r"^(# .+)\n",
            rf"\1\n\n{version_line}\n",
            content,
            count=1,
            flags=re.MULTILINE,
        )

    file_path.write_text(content, encoding="utf-8")


def sync_version_in_pyproject(file_path: Path, version: str) -> None:
    """Update the distribution version in pyproject.toml."""
    content = file_path.read_text(encoding="utf-8")

    content = re.sub(
        r'^dynamic\s*=\s*\["version"\]\s*\n',
        "",
        content,
        flags=re.MULTILINE,
    )

    if re.search(r"^version\s*=", content, re.MULTILINE):
        content = re.sub(
            r'^(version\s*=\s*")[^"]+("(?:\s+#.*)?)$',
            rf"\g<1>{version}\g<2>",
            content,
            count=1,
            flags=re.MULTILINE,
        )
    else:
        content = re.sub(
            r'^(name\s*=\s*"doclang"\s*\n)',
            rf'\g<1>version = "{version}"\n',
            content,
            count=1,
            flags=re.MULTILINE,
        )

    file_path.write_text(content, encoding="utf-8")


def sync_version_in_valid_fixture(file_path: Path, version: str) -> None:
    """Update version attribute in ok_namespaced_and_versioned.dclg test fixture."""
    major_minor = ".".join(version.split(".")[:2])
    content = file_path.read_text(encoding="utf-8")
    content = re.sub(
        r'(<doclang xmlns="https://www\.doclang\.ai/ns/v0" version=")[\d.]+(")',
        rf"\g<1>{major_minor}\g<2>",
        content,
    )
    file_path.write_text(content, encoding="utf-8")


def sync_version(version_arg: str | None = None, project_root: Path | None = None) -> str:
    """Sync version across pyproject.toml, spec.md, doclang.xsd, and test fixtures."""
    if project_root is None:
        project_root = Path(__file__).resolve().parent.parent

    pyproject_path = project_root / "pyproject.toml"
    spec_path = project_root / "spec.md"
    xsd_path = project_root / "doclang" / "doclang.xsd"
    fixture_path = project_root / "tests" / "data" / "valid" / "ok_namespaced_and_versioned.dclg"

    version = resolve_sync_version(version_arg)

    if not pyproject_path.exists():
        raise FileNotFoundError(f"{pyproject_path} not found")
    if ".dev" in version:
        sync_version_in_pyproject(pyproject_path, version)
        print(f"Distribution version synced to {version}")
        return version
    if not spec_path.exists():
        raise FileNotFoundError(f"{spec_path} not found")
    if not xsd_path.exists():
        raise FileNotFoundError(f"{xsd_path} not found")

    sync_version_in_pyproject(pyproject_path, version)
    sync_version_in_spec(spec_path, version)
    sync_version_in_xsd(xsd_path, version)
    if fixture_path.exists():
        sync_version_in_valid_fixture(fixture_path, version)

    print(f"Version synced to: {version}")
    return version


def main():
    parser = argparse.ArgumentParser(
        description="Sync DocLang version across pyproject.toml, spec.md, doclang.xsd, and test fixtures",
    )
    parser.add_argument(
        "version",
        nargs="?",
        help="Release (e.g. 0.4.0) or development build (e.g. 0.12.1.dev1). Defaults to the latest release tag.",
    )
    args = parser.parse_args()

    try:
        sync_version(args.version)
    except FileNotFoundError as exc:
        print(f"Error: {exc}")
        sys.exit(1)


if __name__ == "__main__":
    main()
