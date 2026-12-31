"""Tests for release preparation helpers."""

import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    # Keep the installed distribution first when testing an isolated wheel.
    sys.path.append(str(ROOT))

from utils.rotate_migration_steps import _FRESH_TO_NEXT, rotate_migration_steps  # noqa: E402
from utils.snapshot_schemas import snapshot_schemas  # noqa: E402


def _version_files(root):
    sources = {
        "pyproject.toml": '[project]\nname = "doclang"\nversion = "0.12.0"  # generated\n',
        "spec.md": "# DocLang\n\nVersion: 0.12\n",
        "doclang/doclang.xsd": '<xs:schema version="0.12.0"/>',
        "tests/data/valid/ok_namespaced_and_versioned.dclg": '<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.12"/>',
        "CHANGELOG.md": "## Unreleased\n",
    }
    for name, contents in sources.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(contents.encode())
    return sources


@pytest.mark.parametrize("target", ["0.12.1.dev1", "v0.12.1.dev12"])
def test_development_sync_only_updates_distribution(tmp_path, target):
    from utils.sync_version import sync_version

    sources = _version_files(tmp_path)
    expected = target.removeprefix("v")
    assert sync_version(target, project_root=tmp_path) == expected
    for name, original in sources.items():
        contents = (tmp_path / name).read_bytes()
        if name == "pyproject.toml":
            assert contents.decode().splitlines() == original.replace("0.12.0", expected).splitlines()
        else:
            assert contents == original.encode()


def test_release_sync_after_development_build(tmp_path):
    from utils.sync_version import sync_version

    _version_files(tmp_path)
    sync_version("0.12.1.dev2", project_root=tmp_path)
    assert sync_version("v0.13", project_root=tmp_path) == "0.13.0"
    assert 'version = "0.13.0"' in (tmp_path / "pyproject.toml").read_text(encoding="utf-8")
    assert "Version: 0.13" in (tmp_path / "spec.md").read_text(encoding="utf-8")
    assert 'version="0.13.0"' in (tmp_path / "doclang/doclang.xsd").read_text(encoding="utf-8")
    fixture = tmp_path / "tests/data/valid/ok_namespaced_and_versioned.dclg"
    assert 'version="0.13"' in fixture.read_text(encoding="utf-8")


@pytest.mark.parametrize("target", ["0.12.1.dev1", "v0.12.1.dev12", "0.12.1.dev", "0.12.1.2", "0.12.1+local"])
def test_release_refuses_non_release_before_changes(tmp_path, target):
    from utils.prepare_release import prepare_release

    originals = _version_files(tmp_path)
    with pytest.raises(ValueError):
        prepare_release(target, project_root=tmp_path)
    assert {p.relative_to(tmp_path).as_posix(): p.read_bytes() for p in tmp_path.rglob("*") if p.is_file()} == {
        name: content.encode() for name, content in originals.items()
    }


def test_sync_version_from_tag_keeps_release_triple(monkeypatch):
    from utils import sync_version

    monkeypatch.setattr(sync_version, "_version_from_git", lambda: "0.12.0+gabc1234")
    assert sync_version.resolve_sync_version(None) == "0.12.0"


def test_snapshot_schemas_copies_head_to_minor_folder(tmp_path):
    package_dir = tmp_path / "doclang"
    package_dir.mkdir()
    (package_dir / "doclang.xsd").write_text("xsd", encoding="utf-8")
    (package_dir / "doclang.sch").write_text("sch", encoding="utf-8")

    target = snapshot_schemas("0.8.3", tmp_path)

    assert target == package_dir / "schemas" / "0.8"
    assert (target / "doclang.xsd").read_text(encoding="utf-8") == "xsd"
    assert (target / "doclang.sch").read_text(encoding="utf-8") == "sch"


def _project_with_steps(tmp_path, schema_versions):
    migrate_dir = tmp_path / "doclang" / "migration" / "_steps"
    migrate_dir.mkdir(parents=True)
    # a copy of the real development step, so the rotation is exercised on realistic content
    (migrate_dir / "from_next.py").write_text(
        (ROOT / "doclang" / "migration" / "_steps" / "from_next.py").read_text(encoding="utf-8")
    )
    for version in schema_versions:
        (tmp_path / "doclang" / "schemas" / version).mkdir(parents=True)
    return migrate_dir


def test_rotate_renames_next_to_released_step_and_creates_a_fresh_one(tmp_path):
    migrate_dir = _project_with_steps(tmp_path, ["0.6", "0.7"])
    original = (migrate_dir / "from_next.py").read_text(encoding="utf-8")

    released = rotate_migration_steps("0.8.2", tmp_path)

    assert released == migrate_dir / "v0_8_to_0_7.py"
    released_source = released.read_text(encoding="utf-8")
    assert released_source.startswith('"""Steps from spec version 0.8 to 0.7 (internal)."""')
    assert released_source.split('"""', 2)[2] == original.split('"""', 2)[2]  # same code, new docstring
    fresh = (migrate_dir / "from_next.py").read_text(encoding="utf-8")
    assert "def migrate(" in fresh and "_drop_tracks" not in fresh
    compile(released_source, "released", "exec")
    compile(fresh, "fresh", "exec")


def test_rotate_renames_to_next_to_released_up_step(tmp_path):
    migrate_dir = _project_with_steps(tmp_path, ["0.7"])
    to_next = (ROOT / "doclang" / "migration" / "_steps" / "to_next.py").read_text(encoding="utf-8")
    (migrate_dir / "to_next.py").write_text(to_next, encoding="utf-8")

    rotate_migration_steps("0.8.0", tmp_path)

    released = (migrate_dir / "v0_7_to_0_8.py").read_text(encoding="utf-8")
    assert released.startswith('"""Steps from spec version 0.7 to 0.8 (internal)."""')
    assert released.split('"""', 2)[2] == to_next.split('"""', 2)[2]
    fresh = (migrate_dir / "to_next.py").read_text(encoding="utf-8")
    assert "def migrate(" in fresh and "No rules yet" in fresh
    compile(fresh, "fresh", "exec")
    assert sorted(p.name for p in migrate_dir.iterdir()) == [
        "from_next.py",
        "to_next.py",
        "v0_7_to_0_8.py",
        "v0_8_to_0_7.py",
    ]


def test_rotate_skips_patch_releases_and_first_versions(tmp_path):
    migrate_dir = _project_with_steps(tmp_path, ["0.7", "0.8"])
    before = (migrate_dir / "from_next.py").read_text(encoding="utf-8")

    assert rotate_migration_steps("0.8.1", tmp_path) is None  # schemas/0.8 already exist: a patch release
    assert (migrate_dir / "from_next.py").read_text(encoding="utf-8") == before
    assert sorted(p.name for p in migrate_dir.iterdir()) == ["from_next.py"]

    assert rotate_migration_steps("0.7.0", tmp_path) is None  # nothing before 0.7


def test_released_steps_migrate_as_the_development_steps_did(tmp_path, monkeypatch):
    """Simulate the release of the head: the rotated steps load with the same versions and directions, and migrate
    the file-based cases exactly as before."""
    import shutil

    import pytest
    from lxml import etree

    from doclang._schemas import _available_versions, _version_key
    from doclang.migration import _steps as steps_package
    from doclang.migration._api import _head_version
    from doclang.migration._plan import _load_steps, _plan
    from doclang.migration._tree import Changes

    newest = max(_available_versions(), key=_version_key)
    head = _head_version(newest)
    if head is None:
        pytest.skip("the development head has no changes of its own")
    before = _load_steps(newest, head)

    steps_dir = tmp_path / "doclang" / "migration" / "_steps"
    shutil.copytree(ROOT / "doclang" / "migration" / "_steps", steps_dir, ignore=shutil.ignore_patterns("__pycache__"))
    for version in _available_versions():
        (tmp_path / "doclang" / "schemas" / version).mkdir(parents=True)
    rotate_migration_steps(f"{head}.0", tmp_path)

    monkeypatch.setattr(steps_package, "__path__", [str(steps_dir)])
    for name in [n for n in sys.modules if n.startswith(f"{steps_package.__name__}.")]:
        monkeypatch.delitem(sys.modules, name)  # import the rotated modules, not the cached ones
    after = _load_steps(head, None)  # right after the release, the head has no changes of its own

    assert sorted((s.source, s.target) for s in after) == sorted((s.source, s.target) for s in before)

    def migrated(source_file, target, steps):
        root = etree.parse(str(source_file)).getroot()
        for step in _plan(root.get("version"), target, steps):
            step.apply(root, Changes())
        return etree.tostring(root)

    cases = sorted((ROOT / "tests" / "data" / "migration").glob("*/*in.dclg"))
    assert cases
    for case in cases:
        target = case.parent.name.split("_to_")[1]
        assert migrated(case, target, after) == migrated(case, target, before), case.name


def test_rotate_retargets_tests_importing_the_development_steps(tmp_path):
    migrate_dir = _project_with_steps(tmp_path, ["0.7"])
    (migrate_dir / "to_next.py").write_text(_FRESH_TO_NEXT, encoding="utf-8")
    tests_dir = tmp_path / "tests"
    tests_dir.mkdir()
    (tests_dir / "test_steps.py").write_text(
        "from doclang.migration._steps import from_next, to_next\n\nto_next.migrate(root, from_next._X)\n",
        encoding="utf-8",
    )
    other = 'path = steps_dir / "to_next.py"\n'  # no import of a step: left alone
    (tests_dir / "test_other.py").write_text(other, encoding="utf-8")

    rotate_migration_steps("0.8.0", tmp_path)

    assert (tests_dir / "test_steps.py").read_text(encoding="utf-8") == (
        "from doclang.migration._steps import v0_8_to_0_7, v0_7_to_0_8\n\nv0_7_to_0_8.migrate(root, v0_8_to_0_7._X)\n"
    )
    assert (tests_dir / "test_other.py").read_text(encoding="utf-8") == other
