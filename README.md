<p align="center">
  <a href="https://github.com/doclang-project/doclang">
    <img loading="lazy" alt="DocLang" src="https://github.com/doclang-project/doclang/raw/main/resources/logo.png" width="30%"/>
  </a>
</p>

# DocLang

[![PyPI version](https://img.shields.io/pypi/v/doclang)](https://pypi.org/project/doclang/)
![Python](https://img.shields.io/badge/python-3.10%20%7C%20%203.11%20%7C%203.12%20%7C%203.13%20%7C%203.14-blue)
[![uv](https://img.shields.io/endpoint?url=https://raw.githubusercontent.com/astral-sh/uv/main/assets/badge/v0.json)](https://github.com/astral-sh/uv)
[![Ruff](https://img.shields.io/endpoint?url=https://raw.githubusercontent.com/astral-sh/ruff/main/assets/badge/v2.json)](https://github.com/astral-sh/ruff)
[![Checked with mypy](https://www.mypy-lang.org/static/mypy_badge.svg)](https://mypy-lang.org/)
[![pre-commit](https://img.shields.io/badge/pre--commit-enabled-brightgreen?logo=pre-commit&logoColor=white)](https://github.com/pre-commit/pre-commit)
[![License Apache 2.0](https://img.shields.io/github/license/doclang-project/doclang)](https://opensource.org/licenses/Apache-2.0)

**[DocLang](https://www.doclang.ai/) is the AI-native markup format for unstructured content** — including documents, images, and more. It maps cleanly to LLM tokens while preserving structure, semantics, layout, and geometry in a single, unambiguous representation.

This repository is the home of the normative specification and the reference toolkit for DocLang. If you build with LLMs and VLMs on real-world content, this is where the standard lives.

For additional background information see [MOTIVATION.md](https://github.com/doclang-project/doclang/blob/main/MOTIVATION.md).

## Specification

The source of the specification is available in [spec.md](spec.md)
and exports to different formats can be found in the [exports/](https://github.com/doclang-project/doclang/tree/main/exports)
directory.

In case of discrepancies, the authoritative version of the specification is the original Markdown document.

## Reference Toolkit

The [toolkit guide](doclang/README.md) covers CLI commands, packaging, validation and Python APIs. The [native SDK guide](docs/api/native.md) explains how to build the library, install the Python extension and check the installation.

| Use the native API from | Guide |
| --- | --- |
| C99 | [Handles, ownership and document operations](docs/api/native-c-api.md) |
| C++20 | [Documents, nodes and archive operations](docs/api/native-cpp-api.md) |
| Python | [Editing, annotations and indexes](docs/api/native-py-api.md) |
| Rust | [Safe wrappers and DCLX operations](docs/api/native-rust-api.md) |

Use the native APIs to [connect thread members](docs/api/native-py-api.md#edit-thread-membership), [group a range of blocks](docs/api/native-py-api.md#group-a-range-of-blocks) or [switch between flat and nested section headings](docs/api/native-py-api.md#convert-flat-and-nested-sections). The same operations are available in all four languages. Editing the main document of a DCLX archive keeps reviewed annotation paths and curated TOC links attached to their original targets.

Each guide includes runnable examples for both [DCLG XML](spec.md) and [DCLX archives](spec.md#annex-b-normative-doclang-archive-format). The [conformance register](docs/api/native-conformance.md) maps specification requirements to implementation and tests.

### Installation

For the native preview, run the following from this checkout in a fresh Python 3.10+ environment with a C++20 compiler and LibXml2 development files. To install from another project, [pin a Git revision](docs/api/native.md#pin-a-native-python-source-build).

```bash
python -m pip install '.[cli,schematron-saxon]'
```

The `cli` extra adds the console commands. The `schematron-saxon` extra adds SaxonC for file validation. For the library alone, run `python -m pip install .`. Native document validation is built into the extension.

### Validation

```bash
doclang validate -n my_document.dclg
```

### Packaging

```bash
doclang pack my_document.dclg
```

## Citation

If you use DocLang in academic or technical work, please cite the specification:

```bibtex
@misc{doclang_2026,
  title        = {DocLang: Universal AI Document Format},
  author       = {{DocLang Project}},
  year         = {2026},
  version      = {main},
  howpublished = {\url{https://github.com/doclang-project/doclang}},
}
```

## Development

To work on this repository — setup, tests, reference generation, releases — see [CONTRIBUTING.md](CONTRIBUTING.md).

## We ❤️ Open Source AI

DocLang is developed in the open and supported by the [LF AI & Data Foundation](https://lfaidata.foundation/projects/). Learn more about the project at [doclang-project](https://github.com/doclang-project).

## Acknowledgements

The following people have contributed to the DocLang specification.

| Name | Company |
|------|---------|
| Peter Staar | IBM |
| Panos Vagenas | IBM |
| Maksym Lysak | IBM |
| Nikolaos Livathinos | IBM |
| Christoph Auer | IBM |
| Michele Dolfi | IBM |
| Said Gürbüz | IBM |
| Santosh Borse | IBM |
| Yousaf Shah | IBM |
| Maroun Touma | IBM |
| Christopher Giblin | IBM |
| Marlene Wolfgruber | ABBYY |
| Maxime Vermeir | ABBYY |
| Morgan Logue | ABBYY |
| Andrew Pery | ABBYY |
| Jehlum Vitasta Pandit | RedHat |
| Ali Maredia | RedHat |
| Micaela Kaplan | HumanSignal |
| Ryan Chesler | NVIDIA |
| Riccardo Maggioni | Forgis |

## License

DocLang is licensed under the Apache License 2.0. See [LICENSE](https://github.com/doclang-project/doclang/blob/main/LICENSE) for details.
