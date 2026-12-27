"""Check explicit sdist contents against the tracked inputs in the legacy manifest."""

import subprocess
import sys
import tarfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]


def main(source: Path) -> None:
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
    expected = {"PKG-INFO"}
    for line in (ROOT / "MANIFEST.in").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        operation, *names = line.split()
        if operation == "include":
            expected.update(names)
        elif operation == "graft":
            expected.update(name for name in tracked if name.startswith(names[0] + "/"))
        elif operation == "global-exclude":
            expected = {name for name in expected if not any(PurePosixPath(name).match(glob) for glob in names)}
        else:
            raise ValueError(f"Unverified manifest rule: {line}")
    with tarfile.open(source, "r:gz") as archive:
        actual = {member.name.partition("/")[2] for member in archive if member.isfile()}
    if actual != expected:
        raise SystemExit(f"Missing inputs: {sorted(expected - actual)}\nUnexpected files: {sorted(actual - expected)}")
    print(f"Verified {len(actual)} sdist members in {source.name}")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
