# DocLang for Rust

The workspace consumes an installed shared DocLang library. `doclang-sys` provides the generated C declarations. `doclang` provides safe DCLG and DCLX document types, traversal, detached nodes, validation, annotation editing and queries. Use the [structural editing API](doclang/src/structure.rs) to [connect threads](../docs/api/native-rust-api.md#edit-thread-membership), [group blocks](../docs/api/native-rust-api.md#group-a-range-of-blocks) and [normalize sections](../docs/api/native-rust-api.md#convert-flat-and-nested-sections). The [Rust API guide](../docs/api/native-rust-api.md) includes runnable examples for [source parts](../docs/api/native-rust-api.md#inspect-and-extract-the-original), [sidecars](../docs/api/native-rust-api.md#edit-companion-documents), [annotation tables](../docs/api/native-rust-api.md#edit-annotation-tables) and [document indexes](../docs/api/native-rust-api.md#read-a-semantic-index). Both crates are experimental path dependencies.

Use the same SDK release for the [C99 program](../tests/install/document.c), [C++20 program](../tests/install/document.cpp) and Rust clients. The [Python wheel](../docs/api/native.md#building-the-python-extension) ships its own paired runtime.

## Build and run

From the repository root, build the Python-disabled SDK as described in the [native installation guide](../docs/api/native.md#c20-sdk). Use the installation directory that contains the unversioned library or import library. Set the loader path in the shell that launches Cargo and any installed executable.

```sh
export DOCLANG_LIB_DIR="$PWD/build/sdk/lib"
export DOCLANG_INCLUDE_DIR="$PWD/build/sdk/include"
# Linux
export LD_LIBRARY_PATH="$DOCLANG_LIB_DIR${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# macOS
export DYLD_LIBRARY_PATH="$DOCLANG_LIB_DIR${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
```

For MSVC, point Cargo at the directory containing `doclang.lib`. Put the matching versioned DLL and its dependencies on the loader path.

```powershell
$env:DOCLANG_LIB_DIR = "$PWD\build\sdk\lib"
$env:DOCLANG_INCLUDE_DIR = "$PWD\build\sdk\include"
$env:PATH = "$PWD\build\sdk\bin;$env:PATH"
```

The build script resolves `DOCLANG_LIB_DIR` and provides `DEP_DOCLANG_LIB_DIR` to build scripts with a direct dependency on `doclang-sys`. Keep the SDK and your Rust target architecture aligned. `doclang::initialize()` checks the ABI generation and major/minor version once per process. Constructors perform that check automatically. An incompatible loader name can fail before the program starts.

```sh
cargo test --manifest-path rust/Cargo.toml --workspace --locked
cargo fmt --manifest-path rust/Cargo.toml --all -- --check
cargo clippy --manifest-path rust/Cargo.toml --workspace --all-targets --locked -- -D warnings
```

## Safe API

For a standalone program, follow the [Cargo project setup](../docs/api/native-rust-api.md#run-the-examples) and save this example as `src/main.rs`.

```rust
use doclang::{DoclangDocument, DoclangXDocument, Node, Result, WriteOptions};

fn main() -> Result<()> {
    let doc = DoclangDocument::empty()?;
    let path = doc.append_child("/doclang[1]", &Node::text("Hello")?)?;
    assert_eq!(doc.at(&path, "text")?, "Hello");
    for entry in doc.children()? {
        println!("{}", entry?.text);
    }

    let mut dclx = DoclangXDocument::from_document(&doc)?;
    dclx.set_source(b"A\0B", "application/pdf")?;
    let archive = dclx.write_bytes(WriteOptions::default())?;
    let mut copy = DoclangXDocument::new()?;
    copy.read_bytes(archive.as_bytes(), None)?;
    assert_eq!(copy.source()?.unwrap().data.as_bytes(), b"A\0B");
    Ok(())
}
```

- Clone retains a shared document or node. Edits through any alias invalidate open cursors. Each cursor retains the document, returns owned items and stops after exhaustion or a terminal error. Native handles stay on the creating thread. Owned record strings and diagnostics can outlive their source.
- `DoclangXDocument::from_document` snapshots XML. `DoclangXDocument::document` borrows the live XML document. Role reads produce independent copies. Archive writes reject stale annotations and sidecars until their respective write options permit reuse.
- `Buffer::as_bytes` borrows the buffer. `Buffer::as_str` checks UTF-8. Source files and parts retain arbitrary bytes. Missing optional values use `None`. A failed operation has an `ErrorKind`, the original numeric status and a copied diagnostic. A negative validation report is a successful call.
- An unfiltered query returns a vector of typed owned records. Use the corresponding filter with `..Default::default()` for a subset. Hashes and offsets use `u64`.

## Header changes

Normal Cargo builds consume [checked-in bindings](doclang-sys/src/bindings.rs). Regeneration needs the installed C headers from this revision, libclang, bindgen-cli 0.72.1 and rustfmt from Rust 1.91.1. The installed version header supplies the release constants.

```sh
rustup toolchain install 1.91.1 --profile minimal --component rustfmt
export RUSTUP_TOOLCHAIN=1.91.1
cargo install bindgen-cli --version 0.72.1 --locked
sh rust/doclang-sys/bindgen.sh
git diff --exit-code -- rust/doclang-sys/src/bindings.rs
python3 rust/check_abi.py
```

The probe uses a C11 compiler and rustc on the same host to compare integer constants, sizes, alignments and offsets. On Windows run the probe from a Visual Studio developer shell. CI runs the consumers against its installed SDK on Linux, macOS and Windows. The Linux regeneration job also checks the generated diff.
