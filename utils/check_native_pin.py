"""Verify a consumer's Git installation of the native DocLang preview."""

import argparse
import json
import re
from importlib.machinery import EXTENSION_SUFFIXES
from importlib.metadata import PackageNotFoundError, distribution
from pathlib import Path

REPOSITORY = "https://github.com/doclang-project/doclang"


def check_origin(direct_url: str | None, revision: str) -> None:
    """Check the immutable revision used by the source build."""
    if not re.fullmatch("[0-9a-f]{40}", revision):
        raise ValueError("Expected a full 40-character Git commit")
    if not direct_url:
        raise ValueError("No direct_url.json found. Install DocLang from the pinned Git source.")
    origin = json.loads(direct_url)
    if not isinstance(origin, dict) or origin.get("url") not in (REPOSITORY, REPOSITORY + ".git"):
        raise ValueError("Expected the DocLang GitHub repository")
    vcs = origin.get("vcs_info")
    if not isinstance(vcs, dict) or vcs.get("vcs") != "git" or vcs.get("commit_id") != revision:
        raise ValueError(f"DocLang was not installed from commit {revision}")
    if vcs.get("requested_revision") != revision:
        raise ValueError("Pin the full commit in the source declaration instead of a branch or tag")


def check_installation(revision: str, version: str) -> Path:
    package = distribution("doclang")
    check_origin(package.read_text("direct_url.json"), revision)
    if package.version != version:
        raise ValueError(f"Expected doclang {version}, found {package.version}")

    from doclang import DoclangDocument, _native

    extension = Path(_native.__file__).resolve()
    if (
        not extension.name.endswith(tuple(EXTENSION_SUFFIXES))
        or extension.parent != Path(str(package.locate_file("doclang"))).resolve()
    ):
        raise ValueError("The loaded extension belongs to another installation")
    doc = DoclangDocument(
        '<doclang version="0.12"><heading level="2">A</heading>'
        '<picture><heading level="1">Inside</heading></picture><heading level="3">B</heading>'
        "<table><fcel/><text>[</text> <text>Map</text> <text>]</text><nl/></table></doclang>"
    )
    index = doc.document_index()
    if index.item_text("/doclang[1]/table[1]/fcel[1]") != "[Map]":
        raise ValueError("Unexpected structured cell reading")
    if [h.label for h in index.headings()] != ["A", "B"] or len(index.headings(with_nested=True)) != 3:
        raise ValueError("Unexpected outline")
    if doc.quad("/doclang[1]/heading[1]") is not None:
        raise ValueError("An unlocated heading acquired coordinates")
    return extension


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("commit", help="full DocLang Git revision")
    parser.add_argument("version", help="expected distribution version")
    args = parser.parse_args()
    try:
        extension = check_installation(args.commit, args.version)
    except (PackageNotFoundError, ImportError, AttributeError, ValueError) as exc:
        parser.exit(1, f"DocLang source installation failed verification. {exc}\n")
    print(f"Verified doclang {args.version} at {args.commit}\nLoaded {extension}")


if __name__ == "__main__":
    main()
