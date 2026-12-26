#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# Put together the folder that is published:  pack.sh <folder with the built page> <new folder>
# The page links to the source of the commit it is built from, so the tree must be committed (and pushed).
# The program lies in a folder named by the commit: browsers keep it for good, a new build has another address.
set -euo pipefail
bin=$(cd "$1" && pwd) out=$2
cd "$(dirname "$0")/../../.."
[ -z "$(git status --porcelain --untracked-files=no)" ] || { echo "pack.sh: commit the changes first" >&2; exit 1; }
[ ! -e "$out" ] || { echo "pack.sh: $out exists" >&2; exit 1; }
commit=$(git rev-parse --short=12 HEAD)
mkdir -p "$out/app/$commit" "$out/licenses"
cp "$bin"/{construe.js,construe.wasm,construe.data,qtloader.js} "$out/app/$commit/"
cp "$bin"/construe-bridge-*.tgz "$out/"
sed "s/@COMMIT@/$commit/g" tools/wasm/site/index.html >"$out/index.html"
cp tools/wasm/site/vercel.json "$out/"
cp LICENSE "$out/licenses/construe-AGPL-3.0.txt"
cp THIRD_PARTY_NOTICES "$out/licenses/THIRD_PARTY_NOTICES.txt"
cp licenses/* "$bin"/licenses-emscripten/* "$out/licenses/"
{
  echo '<!doctype html><meta charset="utf-8"><title>construe: licences</title><h1>Licences</h1><p>construe is under AGPL-3.0; the libraries it is built with are listed in THIRD_PARTY_NOTICES.txt.</p><ul>'
  (cd "$out/licenses" && for f in *; do [ "$f" = index.html ] || echo "<li><a href=\"$f\">$f</a></li>"; done)
  echo '</ul>'
} >"$out/licenses/index.html"
du -sh "$out"
