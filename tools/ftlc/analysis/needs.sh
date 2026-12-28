#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# needs.sh <folder of compilers: patched, only1, only2> <trimmed rsp> <prepared: linux> <out>: which patches and which edits of prepare.py version 0.5.1 still needs.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../../.." && pwd) cc=$(realpath "$1") trim=$2 x=$3 out=$4; mkdir -p "$out"; cd "$out"
export FTLC_NOCACHE=1
e() { sed 's/\x1b\[[0-9;]*m//g' "$1" | grep -aE 'error|mem.py' | sed -E 's#/home/[^ ]*/(tree|x|w)/##' | cut -c1-230 | sort | uniq -c | sort -rn | head -"${2:-14}"; }
for v in only1 only2; do echo "== patch $v"; python3 "$here/mem.py" --limit 500 "$cc/$v/ftlc-x64" -ferror-limit=0 -j 8 "@$x/program.rsp" -o rec-$v > $v.log 2>&1; e $v.log
  [ -x rec-$v ] && { ./rec-$v "$PART" --out o --log l > /dev/null 2>&1; echo "run rc=$? $(md5sum < o | cut -c1-8)"; rm -f o; }; done
for w in eigen dump,step,intool,minfunction,conversions order; do
  python3 "$here/prepare_without.py" $w --build "$BUILD" --occt "$CONSTRUE_OCCT_SRC" --include "$CONSTRUE_INCLUDE_DIR" --out "$out/w" --target construe_rec_cli | tail -1
  python3 - "$trim" "$out/w/construe_rec_cli.rsp" <<'P'
import re, sys
from pathlib import Path
name = lambda l: Path(l.strip('"')).name
src = lambda l: re.search(r'\.(cxx|cpp|c)"?$', l)
keep = {name(l) for l in open(sys.argv[1]).read().splitlines() if src(l)}
l = [x for x in open(sys.argv[2]).read().splitlines() if not src(x) or name(x) in keep]
Path(sys.argv[2]).write_text("-DCONSTRUE_NO_IGES\n" + "\n".join(l) + "\n")
P
  echo "== without $w"; python3 "$here/mem.py" --limit 500 "$cc/patched/ftlc-x64" -fsyntax-only -ferror-limit=0 -j 8 "@$out/w/construe_rec_cli.rsp" > "w.log" 2>&1; e w.log 30
done
