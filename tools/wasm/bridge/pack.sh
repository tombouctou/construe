#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# Put the npm package of the bridge next to the page, so that "npx <the site>/construe-bridge-N.tgz" runs it:
#     pack.sh <folder of the page>
# N is BRIDGE_FILE in src/app_agent/contract.cpp.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) bin=$(cd "$1" && pwd)
name=$(grep -o 'construe-bridge-[0-9]*\.tgz' "$here/../../../src/app_agent/contract.cpp" | head -1)
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/package"
cp "$here"/{construe-bridge.mjs,websocket.mjs,package.json} "$here/../../../LICENSE" "$bin/construe_bridge_core.mjs" "$tmp/package/"
chmod 755 "$tmp/package/construe-bridge.mjs"
rm -f "$bin"/construe-bridge-*.tgz
tar -C "$tmp" -czf "$bin/$name" package
