use std::env;
use std::path::PathBuf;

fn main() {
    println!("cargo:rerun-if-env-changed=DOCLANG_LIB_DIR");
    let input = env::var("DOCLANG_LIB_DIR")
        .expect("set DOCLANG_LIB_DIR to the installed DocLang library directory");
    assert!(
        !input.is_empty() && !input.contains(['\n', '\r']),
        "invalid DOCLANG_LIB_DIR"
    );
    let dir = PathBuf::from(&input)
        .canonicalize()
        .expect("cannot resolve DOCLANG_LIB_DIR");
    let resolved = dir.to_str().expect("library path must be valid UTF-8");
    assert!(
        !resolved.contains(['\n', '\r']),
        "invalid resolved library path"
    );
    let library = match env::var("CARGO_CFG_TARGET_OS").unwrap().as_str() {
        "windows" => "doclang.lib",
        "macos" => "libdoclang.dylib",
        _ => "libdoclang.so",
    };
    let file = dir.join(library);
    assert!(
        file.is_file(),
        "missing shared library or import library: {}",
        file.display()
    );
    println!("cargo:rerun-if-changed={}", file.display());
    println!("cargo:rustc-link-search=native={}", dir.display());
    println!("cargo:rustc-link-lib=dylib=doclang");
    println!("cargo:lib_dir={}", dir.display());
}
