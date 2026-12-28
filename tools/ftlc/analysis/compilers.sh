#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# compilers.sh <FTLC sources> <seed compiler> <out>: ftlc for x64-linux, and cross compilers for wasm32-wasi and wasm64-wasi, from source.
# A second stage is compiled by the first, so that the seed's version does not matter.
set -euo pipefail
src=$(realpath "$1") seed=$(realpath "$2") out=$(realpath -m "$3")
mkdir -p "$out"; cd "$src"; f=(-std=c++23 -O3 -w)
stage() {  # compiler, result
  mkdir -p build/gen
  "$1" "${f[@]}" src/tools/mkembed.cpp -o build/mkembed; build/mkembed src build/gen >/dev/null
  "$1" "${f[@]}" -Isrc -Ibuild/gen src/tools/mkimage.cpp -o build/mkimage
  build/mkimage build/gen/libimage.bin build/gen/libimage_embed.cpp >/dev/null
  "$1" "${f[@]}" -Isrc -Ibuild/gen src/unity.cpp -static -o "$2"
}
stage "$seed" "$out/stage1"; stage "$out/stage1" "$out/ftlc-x64"
for t in wasm32 wasm64; do
  d="-DFTL_ARCH_${t^^} -DFTL_OS_WASI" gen=build/gen/$t-wasi; mkdir -p $gen
  build/mkembed src $gen $t-wasi >/dev/null
  "$out/ftlc-x64" "${f[@]}" $d -Isrc -I$gen src/tools/mkimage.cpp -o build/mkimage-$t
  build/mkimage-$t $gen/libimage.bin $gen/libimage_embed.cpp >/dev/null
  "$out/ftlc-x64" "${f[@]}" $d -Isrc -I$gen src/unity.cpp -static -o "$out/ftlc-$t"
done
for c in "$out"/ftlc-*; do "$c" --version | head -1; done
