#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# Looks for a rare deadlock: rebuilds templates in random order in several processes. A process without a new line for
# HANG_QUIET seconds is reported with the stacks of its threads. Run by box.sh; $node, $check and $JOBS are set there.
#     hang.sh <folder for the logs>
# HANG_SECONDS: length of the search (default 300). HANG_FILE: only this template.
set -u
: "${node:?}" "${check:?}"
export out=$1 quiet=${HANG_QUIET:-45} file=${HANG_FILE:-}
export end=$(($(date +%s) + ${HANG_SECONDS:-300}))
rm -rf "$out"; mkdir -p "$out"
find assets/library -name template.construe >"$out/files"

one() {
  [ "$(date +%s)" -lt "$end" ] || return 0
  local i=$1 log=$out/$1.txt p files
  mkdir "$out/$i"
  files=$(if [ -n "$file" ]; then for _ in $(seq 60); do echo "$file"; done; else shuf -n 60 "$out/files"; fi)
  "$node" --report-on-signal --report-signal=SIGUSR2 --report-directory="$out/$i" $check library $files >"$log" 2>&1 &
  p=$!
  while kill -0 $p 2>/dev/null; do
    sleep 2
    if [ $(($(date +%s) - $(stat -c %Y "$log"))) -gt "$quiet" ]; then
      echo "HANG: process $i after $(grep -c '^DONE' "$log") sessions" | tee "$out/$i.hang"
      ps -L -o tid,stat,time,wchan:24 -p $p
      kill -USR2 $p; sleep 15; kill -9 $p
      return 0
    fi
  done
  wait $p || echo "exit code $? of process $i" | tee "$out/$i.failed"
}
export -f one
seq 1 10000 | xargs -P "${JOBS:-8}" -I{} bash -c 'one {}' 2>&1

python3 -I - "$out" <<'P'
import glob, json, sys
for f in sorted(glob.glob(sys.argv[1] + '/*/*.json'))[:2]:
    d = json.load(open(f))
    print('stacks of', f)
    for w in [d] + d.get('workers', []):
        s = w.get('javascriptStack', {})
        print(' thread', w['header'].get('threadId'), s.get('message'))
        for line in (s.get('stack') or [])[:24]:
            print('   ', line[:180])
P
hangs=$(ls "$out"/*.hang 2>/dev/null | wc -l) failed=$(ls "$out"/*.failed 2>/dev/null | wc -l)
echo "hang: $(cat "$out"/*.txt | grep -c '^DONE') sessions, $hangs hangs, $failed failed processes"
[ "$hangs" = 0 ] && [ "$failed" = 0 ]
