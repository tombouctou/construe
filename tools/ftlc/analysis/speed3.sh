#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# speed3.sh <out> <name=command ...>: the same inputs in each program: times, hashes, and a profile of the first program. Needs NODE, PARTS ("file:runs ...").
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; cd "$1"; shift
for q in $PARTS; do python3 "$here/speed.py" "${q#*:}" "${q%:*}" "$@"; done
first=${1#*=}; args=${first#"$NODE"}
for q in $PARTS; do
  f=${q%:*} s=$(basename "${q%:*}" .step); rm -rf "prof-$s"
  $NODE --no-warnings --cpu-prof --cpu-prof-interval 1000 --cpu-prof-dir "prof-$s" ${args/--no-warnings/} "$f" --out x.construe --log x.json > /dev/null 2>&1
  echo "== profile $s"; python3 "$here/profile.py" wasm prof-"$s"/*.cpuprofile | tee "$JOB_OUT/profile-$s.txt" | head -45
done
