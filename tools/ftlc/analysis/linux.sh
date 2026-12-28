#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# linux.sh <folder of compilers> <seconds a syntax check may take>: the Linux build with a newer FTLC.
# Settings as for build.sh. 1. With and without the two patches. 2. bench.py. 3. What still fails without the edits of prepare.py.
set -uo pipefail
cc=$(realpath "$1") lim=$2 here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../../.." && pwd); cd "$root"
O=$CONSTRUE_FTLC_OUT id=$(cat tools/ftlc/patches/*.patch | sha256sum | cut -c1-12); slot=$O/tool/ftlc-0.4.28-$id; mkdir -p "$O/tool"
errors() { grep -aE 'error' "$1" | sed 's/\x1b\[[0-9;]*m//g' | cut -c1-230 | sort | uniq -c | sort -rn | head -${2:-25}; echo "error lines: $(grep -acE 'error' "$1")"; }
printf '#!/bin/sh\nexit 0\n' > "$slot"; chmod +x "$slot"; tools/ftlc/build.sh --prepare | tail -2
for v in plain patched; do
  echo "== 0.5.1 $v: build"; s=$(date +%s)
  FTLC_NOCACHE=1 "$cc/$v/ftlc-x64" -j "$CONSTRUE_JOBS" "@$O/construe_rec_cli.rsp" -o "$O/rec-$v" > "$O/$v.log" 2>&1; echo "rc=$? $(( $(date +%s) - s )) s"; errors "$O/$v.log"
  [ -x "$O/rec-$v" ] && for f in "$PART" "$SCREW"; do "$O/rec-$v" "$f" --out "$O/x.construe" --log "$O/x.json" >/dev/null 2>&1; echo "run rc=$? $(md5sum < "$O/x.construe" | cut -c1-8) $(grep -a '"seconds"' "$O/x.json" | tail -1)"; rm -f "$O/x.construe"; done
done
best=patched; cp "$cc/$best/ftlc-x64" "$slot"
echo "== bench, $best"; python3 tools/ftlc/bench.py ftlc "$JOB_OUT/ftlc-0.5.1.json"
cp "$O/construe_rec_cli.rsp" "$O/full.rsp"
echo "== without the edits of prepare.py"
for w in eigen,dump,step,intool,minfunction,conversions order; do
  python3 "$here/prepare_without.py" $w --build "$root/build/wasm" --occt "$CONSTRUE_OCCT_SRC" --include "$CONSTRUE_INCLUDE_DIR" --out "$O/w" --target construe_rec_cli | tail -1
  FTLC_NOCACHE=1 timeout "$lim" "$cc/$best/ftlc-x64" -fsyntax-only -j "$CONSTRUE_JOBS" "@$O/w/construe_rec_cli.rsp" > "$JOB_OUT/without-$w.log" 2>&1; echo "without $w: rc=$?"; errors "$JOB_OUT/without-$w.log" 60
done
