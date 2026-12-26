#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# The part of verify.sh that runs on the other machine, in the root of the tree.
#     box.sh build,kernel,library
# CONSTRUE_WASM_BASE is the folder where the tools and the libraries are kept between runs; JOBS is the number of cores.
# Exit code: 0 all steps passed, 1 a step failed, 3 the machine cannot run them.
set -uo pipefail
base=${CONSTRUE_WASM_BASE:?} JOBS=${JOBS:-8} root=$PWD
out=$base/out; mkdir -p "$out"
step() { # tells the monitor which step runs now, see CONSTRUE_REMOTE_RUNS in verify.sh
  [ -z "${CONSTRUE_REMOTE_STEPS:-}" ] || echo "step=$1 $(date +%s)" >>"$CONSTRUE_REMOTE_STEPS" || true
}
step prepare
. tools/wasm/remote/deps.sh || exit 3

node=${EMSDK_NODE:-node}
check=build/wasm/bin/construe_wasm_check.js
export node check

build() {
  # cmake does not see a change in the system libraries of Emscripten
  local tools; tools=$(sha256sum tools/wasm/patch_emscripten.py)
  if [ "$(cat build/wasm/.emscripten 2>/dev/null)" != "$tools" ]; then
    rm -f build/wasm/bin/*.js; mkdir -p build/wasm; echo "$tools" >build/wasm/.emscripten
  fi
  cmake --preset "${preset:-wasm-emscripten}" -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" "$@" >"$out/configure.log" 2>&1 || { tail -20 "$out/configure.log"; return 1; }
}
make() { # <target>...
  cmake --build --preset wasm --target "$@" -- -k 0 -j "$JOBS" >"$out/build.log" 2>&1 && return
  grep -E "error:|undefined symbol|FAILED:" "$out/build.log" | cut -c1-260 | sort | uniq -c | sort -rn | head -40
  return 1
}

tool_licenses() { # the page contains the system libraries of Emscripten
  local em=${EMSDK:?}/upstream/emscripten to=build/wasm/bin/licenses-emscripten
  mkdir -p $to && cp "$em/LICENSE" $to/Emscripten.txt && cp "$em/system/lib/libc/musl/COPYRIGHT" $to/musl.txt &&
    cp "$em/system/lib/libcxx/LICENSE.TXT" $to/libcxx.txt
}
valid_module() { # the compiler has written functions that browsers refuse
  "$node" --experimental-wasm-jspi -e 'new WebAssembly.Module(require("fs").readFileSync("build/wasm/bin/construe.wasm"))'
}
pack_bridge() { bash tools/wasm/bridge/pack.sh build/wasm/bin; }

step_build() { build && make construe_wasm_check; }
step_all() { build && make all; }
step_app() { deps_qt && preset=wasm-app build -DCMAKE_EXE_LINKER_FLAGS="--profiling-funcs -O1" && make construe construe_bridge_core && pack_bridge; }
step_page() { deps_qt && preset=wasm-app build -DCMAKE_EXE_LINKER_FLAGS= && make construe construe_bridge_core && pack_bridge && tool_licenses && valid_module; }
step_kernel() {
  local rc=0
  timeout 900 "$node" $check kernel >"$out/kernel.txt" 2>&1 || rc=1
  grep -E '^(FAIL|LOG|TOTAL)' "$out/kernel.txt" | cut -c1-260 | head -60
  return $rc
}
step_library() {
  rm -rf "$out/library"; mkdir -p "$out/library"
  find assets/library -name template.construe | LC_ALL=C sort | split -l 12 -d -a 3 - "$out/library/list."
  printf '%s\n' "$out"/library/list.* | xargs -P "$JOBS" -I{} bash -c 'timeout 300 "$node" $check library $(cat {}) >{}.txt 2>&1; echo "EXIT $?" >>{}.txt'
  cat "$out"/library/*.txt >"$out/library.txt"
  local files done_ failed
  files=$(cat "$out"/library/list.??? | wc -l) done_=$(grep -c '^DONE' "$out/library.txt") failed=$(grep -c '^FAIL' "$out/library.txt")
  echo "library: $files files, $done_ done, $failed failures, $(grep -c '^WARN' "$out/library.txt") warnings"
  grep -E '^FAIL' "$out/library.txt" | cut -c1-260 | head -40
  if grep -qv '^EXIT [01]$' <(grep '^EXIT' "$out/library.txt"); then
    echo "processes that did not finish (124: no answer in 300 s):"
    grep -L -E '^EXIT [01]$' "$out"/library/*.txt | while read -r f; do echo "  $(tail -1 "$f") after $(grep '^START' "$f" | tail -1)"; done
  fi
  [ "$files" = "$done_" ] && [ "$failed" = 0 ]
}
step_hang() { build -DCMAKE_EXE_LINKER_FLAGS=--profiling-funcs && make construe_wasm_check && bash tools/wasm/remote/hang.sh "$out/hang"; }
step_run() { bash -c "$CONSTRUE_REMOTE_RUN"; }

result=0
for s in ${1//,/ }; do
  case $s in build | all | app | page | kernel | library | hang | run) ;; *) echo "unknown step $s"; exit 3 ;; esac
  t=$(date +%s) rc=0
  echo "== $s"; step "$s"
  "step_$s" || rc=1 result=1
  echo "== $s: $([ $rc = 0 ] && echo passed || echo FAILED), $(($(date +%s) - t)) s"
  case $s-$rc in build-1 | all-1 | app-1 | page-1) break ;; esac
done
exit $result
