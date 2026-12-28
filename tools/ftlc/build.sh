#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# Build a console program of construe for x86-64 Linux from the sources of construe and OpenCASCADE, with FTLC or clang.
#
#     tools/ftlc/build.sh                      # build, or build again after an edit
#     tools/ftlc/build.sh --compiler clang     # the same sources with clang, an object per file
#     tools/ftlc/build.sh --prepare            # first make the copies and lists again (new files, another configuration)
#     tools/ftlc/build.sh --clean              # without the cache of FTLC, or without the objects of clang
#
# Settings (environment):
#   CONSTRUE_BUILD_DIR    configured CMake folder, any platform (default build/wasm)
#   CONSTRUE_OCCT_SRC     sources of OpenCASCADE 8.0.1, required to prepare
#   CONSTRUE_INCLUDE_DIR  folder with the installed headers (opencascade, eigen3, nlohmann), required to prepare
#   CONSTRUE_FTLC_OUT     default build/ftlc
#   CONSTRUE_CLANG        clang++ for --compiler clang (default clang++)
#   CONSTRUE_JOBS         default: all cores
set -euo pipefail

version=0.4.28 commit=1786465
sum=aa745a5c199ed656c109e4dc41fb6d251168a2a8b29cbc4eab0aae382271665c
compiler=ftlc target=construe_rec_cli prepare=0 clean=0
while [ $# -gt 0 ]; do
  case "$1" in
    --compiler) compiler=${2:?}; shift ;;
    --target) target=${2:?}; shift ;;
    --prepare) prepare=1 ;;
    --clean) clean=1 ;;
    *) echo "unknown option $1 (see the header of $0)" >&2; exit 2 ;;
  esac
  shift
done
case "$compiler" in ftlc|clang) ;; *) echo "--compiler: ftlc or clang" >&2; exit 2 ;; esac
[ "$(uname -sm)" = "Linux x86_64" ] || { echo "this build is for x86-64 Linux" >&2; exit 2; }

here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../.." && pwd)
out=${CONSTRUE_FTLC_OUT:-$root/build/ftlc} jobs=${CONSTRUE_JOBS:-$(nproc)}
mkdir -p "$out"

if [ "$prepare" = 1 ] || [ ! -f "$out/$target.rsp" ]; then
  python3 -I "$here/prepare.py" --build "${CONSTRUE_BUILD_DIR:-$root/build/wasm}" --occt "${CONSTRUE_OCCT_SRC:?}" \
    --include "${CONSTRUE_INCLUDE_DIR:?}" --out "$out" --target "$target" --clang "${CONSTRUE_CLANG:-clang++}"
fi

bash "$out/generate.sh" >/dev/null

if [ "$compiler" = clang ]; then
  [ "$clean" = 0 ] || rm -rf "$out/clang/o" "$out/clang/pch" "$out/clang/$target" "$out/clang/.ninja_deps" "$out/clang/.ninja_log"
  ninja -C "$out/clang" -j "$jobs" --quiet "$target"
  echo "$out/clang/$target"
  exit
fi

# FTLC of a fixed version, with the patches of this folder: a release without them does not build this program.
id=$(cat "$here"/patches/*.patch | sha256sum | cut -c1-12)
ftlc=$out/tool/ftlc-$version-$id
if [ ! -x "$ftlc" ]; then
  mkdir -p "$out/tool"
  curl -fsSL -o "$out/tool/release" "https://github.com/rysana-os/ftlc/releases/download/$version/ftlc-x64-linux"
  echo "$sum  $out/tool/release" | sha256sum -c --quiet
  chmod +x "$out/tool/release"
  rm -rf "$out/tool/src"
  git clone -q https://github.com/rysana-os/ftlc "$out/tool/src"
  ( cd "$out/tool/src"
    git checkout -q "$commit"
    for p in "$here"/patches/*.patch; do git apply "$p"; done
    f=("$out/tool/release" -std=c++23 -O3 -w)
    mkdir -p build/gen
    "${f[@]}" src/tools/mkembed.cpp -o build/mkembed && build/mkembed src build/gen >/dev/null
    "${f[@]}" -Isrc -Ibuild/gen src/tools/mkimage.cpp -o build/mkimage
    build/mkimage build/gen/libimage.bin build/gen/libimage_embed.cpp >/dev/null
    "${f[@]}" -Isrc -Ibuild/gen src/unity.cpp -static -o "$ftlc" )
fi

[ "$clean" = 0 ] || rm -rf "$out/cache"
FTLC_CACHE_DIR=$out/cache "$ftlc" --cache -j "$jobs" "@$out/$target.rsp" -o "$out/$target"
echo "$out/$target"
