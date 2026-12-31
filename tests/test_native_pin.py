"""The source pin check must reject registry, stale and moving installs."""

import json
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.append(str(ROOT))

from utils.check_native_pin import REPOSITORY, check_origin  # noqa: E402

COMMIT = "ab" * 20


def origin(**kwargs):
    vcs = {"vcs": "git", "requested_revision": COMMIT, "commit_id": COMMIT, **kwargs}
    return json.dumps({"url": REPOSITORY, "vcs_info": vcs})


def test_full_revision():
    check_origin(origin(), COMMIT)
    with pytest.raises(ValueError, match="40-character"):
        check_origin(origin(), COMMIT[:7])


@pytest.mark.parametrize(
    "source",
    [
        None,
        "{}",
        "not JSON",
        json.dumps({"url": "file:///local-wheel.whl"}),
        origin().replace(REPOSITORY, "https://example.org/fork"),
        origin(commit_id="cd" * 20),
        origin(requested_revision="main"),
        origin(requested_revision=None),
        origin(vcs="hg"),
    ],
)
def test_wrong_source(source):
    with pytest.raises(ValueError):
        check_origin(source, COMMIT)
