#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# em_edit.sh <folder of em_ninja.py> <ninja> <source>: how long Emscripten builds after an edit of one source.
set -uo pipefail
f=$(realpath "$3"); cp "$f" "$1/keep.cpp"
for i in 1 2 3; do echo "// $i" >> "$f"; s=$(date +%s.%N); "$2" -C "$1" -j 8 --quiet; echo "Emscripten, one source edited: rc $? $(echo "$(date +%s.%N) - $s" | bc) s"; done
cp "$1/keep.cpp" "$f"
