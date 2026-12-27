"""Import the optional CLI only when the console entry point is invoked."""


def main() -> None:
    """Run the command line interface or explain how to install it."""
    try:
        from doclang.cli import app
    except ModuleNotFoundError as exc:
        if exc.name != "typer":
            raise
        raise SystemExit("The DocLang CLI requires Typer. Run: pip install 'doclang[cli]'") from None

    app()
