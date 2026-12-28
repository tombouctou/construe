#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# compare.sh <FTLC's program.wasm> <Emscripten's program.js> <out>: the same input in the same node, then a profile of each. Needs NODE, PART, SCREW.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) a=$1 b=$2 out=$3; mkdir -p "$out"; cd "$out"
F="ftlc=$NODE --no-warnings $here/wasi_run.mjs $a" E="emscripten=$NODE $b"
python3 "$here/speed.py" 7 "$PART" "$F" "$E"; python3 "$here/speed.py" 3 "$SCREW" "$F" "$E"
for n in ftlc emscripten; do
  [ $n = ftlc ] && p="$here/wasi_run.mjs $a" || p=$b
  for f in "$PART" "$SCREW"; do
    s=$n-$(basename "$f" .step); rm -rf "prof-$s"
    $NODE --no-warnings --cpu-prof --cpu-prof-interval 1000 --cpu-prof-dir "prof-$s" $p "$f" --out x.construe --log x.json > /dev/null 2>&1
    echo "== profile $s"; python3 "$here/profile.py" wasm prof-"$s"/*.cpuprofile | tee "$JOB_OUT/profile-$s.txt" | head -34
  done
done
