# Contributing

Thanks for helping improve the DocLang standard and reference toolkit.

## Prerequisites

- [Python](https://www.python.org/) 3.10 or newer
- Git, a C++20 compiler and the LibXml2 development files for the [native build](docs/api/native.md#pin-a-native-python-source-build)
- [uv](https://docs.astral.sh/uv/) for dependency management and running scripts

## Getting started

Clone the repository and install dependencies (including the `dev` group used for reference generation and DOCX export):

```bash
uv sync
```

The `ci` group includes Typer for CLI tests and is inherited by `dev`. CI runs `uv sync --frozen --no-default-groups --group ci`. For full local development, use `uv sync` without those flags so `dev` dependencies are available.

## Repository layout

- **`spec.md`** — normative specification
- **`doclang/`** — reference toolkit (Python package, CLI); see [doclang/README.md](./doclang/README.md) for usage
- **`reference/`** — source data for Appendix A (Excel, examples)
- **`exports/`** — generated Word exports from `spec.md`
- **`utils/`** — maintenance scripts (version sync, reference generation, DOCX export, release preparation)
- **`include/`** and **`src/`** — C and C++ interfaces, native implementation and Python bindings
- **`rust/`** — generated C declarations and safe Rust API
- **`docs/api/`** — [build instructions and language guides](docs/api/native.md), conformance and performance
- **`tests/`** — Python, C and C++ tests and [shared fixtures](tests/conformance/)

## Changing the native API

See the [native build guide](docs/api/native.md) for C99 and C++20 consumers, installed wheels and Rust ABI checks. The Python module in `src/python/` uses the public C++ SDK. Keep the internal engine headers private to the engine and C adapter.

For each public operation, review the C contract, C++ wrapper, Python implementation and type stub, Rust declarations and safe wrapper in the same change. Update the API ledger, documentation and [shared examples](tests/conformance/). Exercise the same cases through each affected consumer. Review generated bindings and stub snapshots before committing them.

## Checks and tests

Run the Python test suite. For native changes, also run the [C and C++ tests](tests/cpp/README.md), [Rust tests and ABI checks](rust/README.md) and [installed-wheel checks](docs/api/native.md#building-the-python-extension).

```bash
uv run pytest
```

The CI pre-commit checks cover formatting, typing, Python tests, the generated reference and the lockfile.

```bash
uv sync --frozen --no-default-groups --group ci
uv run --no-sync pre-commit run --all-files
```

Install pre-commit hooks locally (optional):

```bash
uv run pre-commit install
```

## Version syncing

Choose one of the version sync commands below, then refresh the lockfile. A release sync writes the full release number to `pyproject.toml` and the schema. The specification and the versioned example use `MAJOR.MINOR`. An explicit development version changes only the distribution metadata. `doclang --version` reads that metadata from the installed distribution.

```bash
uv run python utils/sync_version.py 0.4.0        # explicit release
uv run python utils/sync_version.py              # latest release tag
uv run python utils/sync_version.py 0.12.1.dev2  # development build
uv lock
```

Use a fresh development number for each published preview. Record the full commit in the consumer lockfile. Development versions must never be passed to `prepare_release.py`. The release helper rejects them before changing files. CMake uses the numeric triple for the SDK and `MAJOR.MINOR` for library compatibility. Regenerate the [Rust bindings](rust/README.md) if that triple changes.

The reference generator needs Docling Core. Its temporary [CI source pin](pyproject.toml) selects a revision compatible with DocLang 0.12. Remove that pin and the direct CI dependency once a compatible release is available through `docling-slim`.

## Reference generation

To generate the reference from the input Excel file, example DocLang files, and images, and update Appendix A in `spec.md`, run:

```bash
uv run python utils/generate_reference.py reference/input
```

A pre-commit hook checks that Appendix A is up to date (`--check`), so don't edit it by hand.

## Word export

To export [spec.md](./spec.md) to Word:

```bash
uv run python utils/export_docx.py
```

Outputs are written under [exports/](./exports/) (`doclang.docx`, and `doclang-styled.docx` when `exports/templates/word.dotx` is present).

## Schema changes and migration steps

Schemas of earlier spec versions are bundled in `doclang/schemas/<MAJOR.MINOR>/`; `doclang/doclang.{xsd,sch}` are
the development head. When a change to the head schema cannot be expressed in the previous version (a new element,
a relaxed cardinality, ...), the same pull request adds a rule to `doclang/migration/_steps/from_next.py` that maps or drops it
for `doclang migrate`, plus a valid test fixture using it. `tests/test_migration.py` migrates every valid fixture
to the newest released version and validates the result, so a change without a rule fails the tests.

When a change gives existing documents a different meaning (e.g. how whitespace is read), the same pull request adds
a rule to `doclang/migration/_steps/to_next.py` that rewrites documents of the newest released version so that they
keep their meaning when migrated up.

## Release workflow

For maintainers preparing a release:

1. **Test** — `uv run pytest`
2. **Prepare release** — `uv run python utils/prepare_release.py TARGET_VERSION`
   (syncs version across artifacts, turns `from_next.py` and `to_next.py` into the released migration steps when the release starts a new minor version, snapshots the schemas into `doclang/schemas/`, regenerates Appendix A, writes DOCX exports, and prepends a section to `CHANGELOG.md`; optional `--reference-input reference/input`)
   - Make any manual changes needed (e.g. ToC regeneration on DOCX file, export to PDF etc.)
3. **Commit & tag** — once committed to `main`, create and push the tag.

## Working with DocLang files

To streamline working with the recommended file extensions, custom mappings can be provided to both the operating system and the IDE.

For example, in IDEs based on VS Code, you can add the following to your `settings.json` (or accordingly extend the `"files.associations"` key if already present):

```json
{
  "files.associations": {
    "*.dclg": "xml"
  }
}
```

On the OS level, e.g. on Mac, you can choose which app opens a certain file type (e.g. `.dclg` files) as described
[here](https://support.apple.com/guide/mac-help/choose-an-app-to-open-a-file-on-mac-mh35597/mac).
