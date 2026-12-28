#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# libm.sh <folder of compilers> <out>: issue 543 again. Needs emcc in PATH, NODE, and CLANG for Linux (optional).
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) cc=$1 out=$2; mkdir -p "$out"; cd "$out"
FTLC_NOCACHE=1 "$cc/ftlc-wasm32" -O3 -mexec-model=reactor "$here/libm.c" -o ftlc.wasm && emcc -O3 -ffp-contract=off --no-entry -sSTANDALONE_WASM=1 "$here/libm.c" -o emcc.wasm || exit 1
ls -l ./*.wasm; echo "ms for a million calls: FTLC, Emscripten"; for i in 1 2 3; do $NODE --no-warnings "$here/libm.mjs" ftlc.wasm emcc.wasm; done
FTLC_NOCACHE=1 "$cc/ftlc-x64" -O3 "$here/libm.c" -o ftlc-x64 && { echo "Linux, FTLC"; ./ftlc-x64; }
g++ -x c -O3 -march=haswell "$here/libm.c" -o gcc-x64 -lm && { echo "Linux, gcc and glibc"; ./gcc-x64; }
