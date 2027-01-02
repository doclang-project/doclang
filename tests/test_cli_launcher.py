"""A damaged CLI installation must expose the original import error."""

import builtins
from typing import Any

import pytest

from doclang._launcher import main


@pytest.mark.parametrize("missing", ["typer", "click", "typer.testing", "doclang.cli"])
def test_launcher_import_errors(monkeypatch: pytest.MonkeyPatch, missing: str) -> None:
    original = builtins.__import__

    def fail(name: str, *args: Any, **kwargs: Any) -> Any:
        if name == "doclang.cli":
            raise ModuleNotFoundError("unavailable CLI dependency", name=missing)
        return original(name, *args, **kwargs)

    monkeypatch.setattr(builtins, "__import__", fail)
    if missing == "typer":
        with pytest.raises(SystemExit, match=r"pip install 'doclang\[cli\]'"):
            main()
    else:
        with pytest.raises(ModuleNotFoundError) as caught:
            main()
        assert caught.value.name == missing
