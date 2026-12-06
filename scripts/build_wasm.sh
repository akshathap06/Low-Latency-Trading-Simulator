#!/usr/bin/env bash
# Build the engine to WebAssembly for the browser demo (web/engine.wasm).
# Needs clang with the wasm32 target plus a WASI sysroot. On Ubuntu 24.04:
#   sudo apt-get install clang lld wasi-libc libc++-18-dev-wasm32 libclang-rt-18-dev-wasm32
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-clang++}
"$CXX" --target=wasm32-wasi -std=c++20 -O3 -flto -fno-exceptions -fno-rtti \
  -mexec-model=reactor -mbulk-memory -msimd128 \
  -Iinclude wasm/llt_wasm.cpp \
  -Wl,--strip-all -Wl,--gc-sections -Wl,-z,stack-size=1048576 \
  -o web/engine.wasm
echo "built web/engine.wasm ($(wc -c < web/engine.wasm) bytes)"
