#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# fit.sh <rsp> <compiler> <out> <seconds> <"flags" ...>: which settings let the whole program fit into the memory of the job.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) rsp=$1 cc=$2 out=$3 lim=$4; shift 4; mkdir -p "$out"
for f in "$@"; do
  n=rec$(echo "$f" | tr -d ' '); echo "== $f"
  FTLC_NOCACHE=1 python3 "$here/mem.py" --limit "$lim" "$cc" --time $f "@$rsp" -o "$out/$n" > "$out/$n.log" 2>&1; tail -c 2500 "$out/$n.log"
  [ -x "$out/$n" ] || continue
  for p in "$PART" "$SCREW"; do "$out/$n" "$p" --out "$out/x.construe" --log "$out/x.json" > /dev/null 2>&1; echo "run rc=$? $(md5sum < "$out/x.construe" | cut -c1-8) $(grep -a '"seconds"' "$out/x.json" | tail -1)"; rm -f "$out/x.construe"; done
done
