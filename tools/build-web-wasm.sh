#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-se-web-compiler.mjs}"
em++ -std=c++20 -O2 -fexceptions -Iinclude \
  tools/web-wasm.cpp src/lexer/lexer.cpp src/lexer/token.cpp src/parser/parser.cpp \
  src/runtime/error.cpp src/compiler/web_compiler.cpp src/compiler/component_web.cpp \
  --no-entry -sMODULARIZE=1 -sEXPORT_ES6=1 -sSINGLE_FILE=1 \
  -sENVIRONMENT=web,node,worker -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 \
  -sEXPORTED_RUNTIME_METHODS=ccall \
  -o "$out"
