#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# same.sh <input> <out> <name=command ...>: run all the programs at once on one input, keep the documents, say how they differ.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd) part=$1; mkdir -p "$2"; cd "$2"; shift 2
for q in "$@"; do (n=${q%%=*}; eval "${q#*=} $part --out $PWD/$n.construe --log $PWD/$n.json" > "$n.txt" 2>&1; echo "$n rc $?" > "$n.rc") & done; wait; cat ./*.rc; md5sum ./*.construe
python3 -I "$here/same.py" ./*.construe
