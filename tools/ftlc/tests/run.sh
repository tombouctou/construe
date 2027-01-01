#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# run.sh <FTLC sources with the patches> <folder of analysis/compilers.sh> <out> [arguments of each kind a thread]: the tests of patches 0003 and 0004.
# Needs NODE and a processor with a fused multiply-add.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) src=$(realpath "$1") cc=$(realpath "$2") n=${4:-4000000}; mkdir -p "$3"; cd "$3"
export FTLC_NOCACHE=1; bad=0
maths() {
  python3 -I "$here/maths_cut.py" "$src/src/rt/runtime/math_trig2.c" > cut.h && g++ -x c -O2 -mfma -ffp-contract=off -DSEED="${SEED:-1}" -w -I. "$here/maths.c" -o maths -lm -lpthread && ./maths "$n" 4
}
classes() {  # <number of classes>
  python3 -I "$here/gen_delete.py" "$1" > d$1.cpp && g++ -std=c++23 -O1 -w d$1.cpp -o g$1 && ./g$1 > want$1 || return 1
  for o in -O0 -O3; do
    "$cc/ftlc-x64" -std=c++23 $o -w d$1.cpp -o x$1$o && ./x$1$o | cmp - want$1 || { echo "classes $1 $o x64: different"; return 1; }
    "$cc/ftlc-wasm32" -std=c++23 $o -w d$1.cpp -o w$1$o.wasm && $NODE --no-warnings "$here/../analysis/wasi_run.mjs" w$1$o.wasm 2>/dev/null | cmp - want$1 || { echo "classes $1 $o wasm32: different"; return 1; }
  done
  echo "delete, casts, typeid: $(cat want$1): the same with g++, x64, wasm32, -O0 and -O3"
}
made() {  # what the compiler made of the maths, with and without the instruction
  "$cc/ftlc-x64" -O3 -march=haswell -w "$here/maths_bits.c" -o bits -lm && ./bits 400000 > bits.x64 || return 1
  for o in -O0 -O3; do
    "$cc/ftlc-wasm32" $o -w "$here/maths_bits.c" -o bits$o.wasm && $NODE --no-warnings "$here/../analysis/wasi_run.mjs" bits$o.wasm 400000 2>/dev/null > bits$o.wasm32
    diff bits.x64 bits$o.wasm32 > bits$o.diff || { echo "maths, wasm32 $o: different from x64:"; grep '^>' bits$o.diff | cut -c1-60; return 1; }
  done
  echo "maths: the same bits from x64 and wasm32, $(wc -l < bits.x64) lines"
}
maths > maths.log 2>&1 & p=($!)
made > made.log 2>&1 & p+=($!)
for k in 4 7 140 1500; do classes $k > classes$k.log 2>&1 & p+=($!); done
for q in "${p[@]}"; do wait "$q" || bad=1; done
cat maths.log made.log classes4.log classes7.log classes140.log classes1500.log; [ $bad = 0 ] && echo "tests: passed" || echo "tests: FAILED"; exit $bad
