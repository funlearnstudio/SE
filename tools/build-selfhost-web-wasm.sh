#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
compiler="${SE_SELFHOST_COMPILER:-$(pwd)/build/se-selfhost}"
out="${1:-se-selfhost-web-compiler.mjs}"
test -x "$compiler" || { echo "Build and verify the independent compiler first: $compiler" >&2; exit 1; }
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
SE_SELFHOST_TARGET=native SE_SELFHOST_SOURCE="$(pwd)/selfhost/web_wasm_entry.se" \
  SE_SELFHOST_OUTPUT="$work/selfhost_web_generated.cpp" "$compiler"
em++ -std=c++20 -O2 -fexceptions -Iselfhost -I"$work" tools/selfhost-web-wasm.cpp \
  --no-entry -sMODULARIZE=1 -sEXPORT_ES6=1 -sSINGLE_FILE=1 \
  -sENVIRONMENT=web,node,worker -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4194304 \
  -sEXPORTED_RUNTIME_METHODS=ccall -o "$out"
