#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# linux2.sh <prepared by prepare_wasm.py ... linux> <new compiler> <old compiler> <full program of clang> <full program of the old one> <out>
# 1. Clean builds and builds after an edit. 2. Speed of the programs. 3. A profile. Needs PART, SCREW.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../../.." && pwd) rsp=$1/program.rsp new=$2 old=$3 clang=$4 full=$5 out=$6; mkdir -p "$out"; cd "$out"
f=$root/src/regen/eval_import.cpp; cp "$f" keep.cpp
b() { python3 "$here/mem.py" --limit 700 "$@" 2>&1 | grep -a 'mem.py\|error' | cut -d'|' -f1 | tail -3; }
for v in new old; do
  c=${!v}; export FTLC_CACHE_DIR=$out/cache-$v
  for i in 1 2 3; do rm -rf "$FTLC_CACHE_DIR"; echo -n "$v clean: "; b "$c" --cache -j 8 "@$rsp" -o "$out/rec-$v"; done
  for i in 1 2 3; do sed "s#\"/brep\"#\"/brep$i\"#" keep.cpp > "$f"; echo -n "$v one source edited: "; b "$c" --cache -j 8 "@$rsp" -o "$out/x"; done
  cp keep.cpp "$f"; rm -rf "$FTLC_CACHE_DIR"
done
export FTLC_NOCACHE=1
ls -l rec-* "$clang" "$full"
python3 "$here/speed.py" 15 "$PART" "clang=$clang" "ftlc-0.4.28=$out/rec-old" "ftlc-0.5.1=$out/rec-new" "ftlc-0.4.28-all-sources=$full"
python3 "$here/speed.py" 3 "$SCREW" "clang=$clang" "ftlc-0.4.28=$out/rec-old" "ftlc-0.5.1=$out/rec-new"
echo "== profile"
cp "$rsp" g.rsp; echo "$here/sampler.c" >> g.rsp
b "$new" -g -j 8 @g.rsp -o rec-g
gcc -O2 -shared -fPIC "$here/sampler.c" -o sampler.so
for p in "$PART" "$SCREW"; do
  n=$(basename "$p" .step)
  SAMPLES=$out/s.txt ./rec-g "$p" --out x --log y > /dev/null 2>&1; echo "== FTLC $n"; python3 "$here/profile.py" native rec-g s.txt nm | tee "$JOB_OUT/native-ftlc-$n.txt" | head -34
  SAMPLES=$out/s.txt LD_PRELOAD=$out/sampler.so "$clang" "$p" --out x --log y > /dev/null 2>&1; echo "== clang $n"; python3 "$here/profile.py" native "$clang" s.txt nm | tee "$JOB_OUT/native-clang-$n.txt" | head -34
done
