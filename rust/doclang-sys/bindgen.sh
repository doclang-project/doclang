#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${DOCLANG_INCLUDE_DIR:?set DOCLANG_INCLUDE_DIR to the installed C headers}"
if [ "$(bindgen --version)" != "bindgen 0.72.1" ]; then
  echo "Use bindgen-cli 0.72.1 and rustfmt from Rust 1.91.1" >&2
  exit 1
fi
bindgen "$DOCLANG_INCLUDE_DIR/doclang.h" \
  --rust-target 1.82 --rust-edition 2021 \
  --allowlist-function 'dcl[gx]_.*' --allowlist-type 'dcl[gx]_.*' --allowlist-var 'DCLG_.*' \
  --no-layout-tests --no-doc-comments --formatter rustfmt \
  --output src/bindings.rs -- -I"$DOCLANG_INCLUDE_DIR"
