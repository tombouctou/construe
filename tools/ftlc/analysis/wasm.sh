#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# wasm.sh <prepared folder> <its .rsp> <compiler> <out> [flags]: syntax check, build and run for WASI. NODE, PART as in linux.sh.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) old=$1 rsp=$2 cc=$(realpath "$3") out=$(realpath -m "$4"); shift 4; mkdir -p "$out"
errors() { sed 's/\x1b\[[0-9;]*m//g' "$1" | grep -aE 'error' | cut -c1-260 | sort | uniq -c | sort -rn | head -80; echo "error lines: $(grep -acE 'error' "$1")"; }
[ -f "$out/program.rsp" ] || python3 "$here/prepare_wasm.py" "$old" "$rsp" "$out" || exit 1
s=$(date +%s); FTLC_NOCACHE=1 python3 "$here/mem.py" --limit "${LIMIT:-900}" "$cc" --time -j "${JOBS:-8}" "$@" "@$out/program.rsp" -o "$out/program.wasm" > "$out/build.log" 2>&1; rc=$?
echo "build rc=$rc $(( $(date +%s) - s )) s"; tail -c 3000 "$out/build.log"; errors "$out/build.log"; cp "$out/build.log" "$JOB_OUT/build-$(basename "$out").log"
[ $rc = 0 ] || exit $rc
ls -l "$out/program.wasm"; gzip -9 -c "$out/program.wasm" | wc -c
$NODE --no-warnings $NODEFLAGS "$here/wasi_run.mjs" "$out/program.wasm" "$PART" --out "$out/a.construe" --log "$out/a.json"; md5sum "$out/a.construe"; tail -3 "$out/a.json"
