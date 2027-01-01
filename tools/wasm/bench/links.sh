#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# How long an edit of one source takes with a cheaper link:
#     links.sh <build folder of ninja> <ninja> <object> <linked file> <out> [runs] [levels]
# The object is compiled again, then the same objects are linked with each -O. One thing runs at a time: the linker's
# optimiser takes all the cores. The first link of a level is not counted: Emscripten may build its libraries in it.
# The linked files are kept in <out>/<level>. The build folder is only read, except for the object.
set -uo pipefail
dir=$(cd "$1" && pwd) ninja=$2 object=$3 target=$4 runs=${6:-3} levels=${7:-O0 O1 O2 O3}
mkdir -p "$5"; out=$(cd "$5" && pwd)
cd "$dir" || exit 1
now() { date +%s%N; }
# ninja -t commands prints every command the target needs, the link last
link=$("$ninja" -t commands "$target" | tail -1)
[ -n "$link" ] || { echo "no link command for $target"; exit 1; }
rsp=$(sed -nE 's/.* @([^ ]+).*/\1/p' <<<"$link")
# ninja removes the response file after the link: link once more and keep it
if [ -n "$rsp" ] && [ ! -f "$rsp" ]; then rm -f "$target"; "$ninja" -d keeprsp "$target" >/dev/null || exit 1; fi
if [ -n "$rsp" ] && [ ! -f "$rsp" ]; then echo "the response file $rsp is not kept"; exit 1; fi
[[ $link =~ (^|[[:space:]])-O[0-3]([[:space:]]|$) ]] || { echo "no -O in the link command"; exit 1; }
name=$(basename "$target")
run_link() { # <level> <log>
  mkdir -p "$out/$1"
  local cmd; cmd=$(python3 -I -c 'import re, sys
c, level, old, new = sys.argv[1:]
print(re.sub(r"(?<!\S)-O[0-3](?!\S)", "-" + level, c).replace("-o " + old, "-o " + new))' "$link" "$1" "$target" "$out/$1/$name")
  bash -c "$cmd" >"$2" 2>&1
}
for l in $levels; do
  s=$(now); run_link "$l" "$out/$l.log" || { echo "$l: the link failed"; tail -5 "$out/$l.log"; levels=${levels/$l/}; continue; }
  echo "warm $l ms $((($(now) - s) / 1000000))"
done
for ((i = 1; i <= runs; i++)); do
  rm -f "$object"; s=$(now); "$ninja" "$object" >/dev/null || exit 1
  echo "run $i object ms $((($(now) - s) / 1000000))"
  for l in $levels; do
    s=$(now); run_link "$l" "$out/$l.log" || exit 1
    echo "run $i $l ms $((($(now) - s) / 1000000)) load $(cut -d' ' -f1 /proc/loadavg)"
  done
done
for l in $levels; do
  w=$out/$l/${name%.*}.wasm; [ -f "$w" ] && echo "size $l wasm $(stat -c %s "$w") gzip $(gzip -6 -c "$w" | wc -c)"
done
