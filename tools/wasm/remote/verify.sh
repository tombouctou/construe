#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# Build and check the WebAssembly port on another machine instead of this one.
#
#     tools/wasm/remote/verify.sh                     # this tree as it is, new files too: build, kernel, library
#     tools/wasm/remote/verify.sh --step kernel       # some steps: build, app (quick link), page (for publishing), kernel, library, all, hang
#     tools/wasm/remote/verify.sh --step kernel,hang
#     tools/wasm/remote/verify.sh --run 'ls build'    # a command in the tree there, with the build environment
#     tools/wasm/remote/verify.sh --clean             # drop the build folder first
#     tools/wasm/remote/verify.sh --drop              # remove the tree of this branch from the machine
#
# The last line is the answer: GREEN (exit 0), RED (1: a build or a check failed), NOT RUN (2: nothing was checked).
#
# The settings are not in the repository: tools/wasm/remote/verify.env is read if it exists (keep it out of git).
#   CONSTRUE_REMOTE_HOST     ssh destination, required
#   CONSTRUE_REMOTE_SSH      ssh command with options
#   CONSTRUE_REMOTE_DIR      folder for the trees and the libraries there (default: build/construe-wasm in the home)
#   CONSTRUE_REMOTE_JOBS     cores of a run (default 8)
#   CONSTRUE_REMOTE_MEMORY   memory limit of a run (default 12G)
#   CONSTRUE_REMOTE_TIMEOUT  seconds (default 3600)
#   CONSTRUE_REMOTE_RUNS     folder there where runs are announced for a monitor: <id>.start, <id>.step, <id>.end
#                            (default: none)
set -uo pipefail

{ # bash reads this block whole, so the file may be edited during a run

not_run() { printf 'NOT RUN: %s\n' "$*"; exit 2; }
q() { printf "'%s'" "${1//\'/\'\\\'\'}"; }

steps=build,kernel,library run="" clean=0 drop=0
while [ $# -gt 0 ]; do
  case "$1" in
    --step) [ $# -ge 2 ] || not_run "--step needs a value"; steps=$2; shift ;;
    --run) [ $# -ge 2 ] || not_run "--run needs a command"; run=$2 steps=run; shift ;;
    --clean) clean=1 ;;
    --drop) drop=1 ;;
    *) not_run "unknown option $1 (see the header of $0)" ;;
  esac
  shift
done

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel 2>/dev/null) || not_run "not inside a git checkout"
cd "$root" || not_run "cannot enter $root"
[ -f tools/wasm/remote/verify.env ] && . tools/wasm/remote/verify.env
host=${CONSTRUE_REMOTE_HOST:-}
[ -n "$host" ] || not_run "CONSTRUE_REMOTE_HOST is not set (tools/wasm/remote/verify.env)"
read -r -a ssh_cmd <<<"${CONSTRUE_REMOTE_SSH:-ssh -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 -o ServerAliveCountMax=4}"
base=${CONSTRUE_REMOTE_DIR:-build/construe-wasm}
jobs=${CONSTRUE_REMOTE_JOBS:-8} mem=${CONSTRUE_REMOTE_MEMORY:-12G} secs=${CONSTRUE_REMOTE_TIMEOUT:-3600}
branch=$(git symbolic-ref --quiet --short HEAD || echo detached)
tree="$base/tree-${branch//[^A-Za-z0-9._-]/-}"

if [ "$drop" = 1 ]; then
  "${ssh_cmd[@]}" "$host" "if [ -f $(q "$tree")/.git/construe-remote ]; then rm -rf $(q "$tree") && echo dropped; else echo 'no such tree'; fi" || not_run "$host did not answer"
  exit 0
fi

# The tree travels as a commit made aside, without touching the index or the branch: git there writes only the files
# that changed, so the build stays incremental.
tmp=$(mktemp -d) || not_run "mktemp failed"
ref=refs/construe-remote/$$
trap 'rm -rf "$tmp"; git update-ref -d "$ref" 2>/dev/null' EXIT
export GIT_INDEX_FILE="$tmp/index"
git read-tree HEAD && git add -A || not_run "cannot read the working tree"
t=$(git write-tree) || not_run "git write-tree failed"
unset GIT_INDEX_FILE
commit=$(git rev-parse HEAD) what="commit ${commit:0:8}"
if [ "$t" != "$(git rev-parse 'HEAD^{tree}')" ]; then
  when=$(git show -s --format=%ct HEAD)
  commit=$(GIT_AUTHOR_NAME=remote GIT_AUTHOR_EMAIL=remote@localhost GIT_AUTHOR_DATE="$when +0000" \
    GIT_COMMITTER_NAME=remote GIT_COMMITTER_EMAIL=remote@localhost GIT_COMMITTER_DATE="$when +0000" \
    git commit-tree "$t" -p HEAD -m "working tree") || not_run "git commit-tree failed"
  what="$what with $(git diff --name-only HEAD "$commit" | wc -l | tr -d ' ') changed file(s)"
fi
git update-ref "$ref" "$commit"
: >"$tmp/bundle"
[ -z "$(git rev-list -1 "$commit" --not --remotes=origin)" ] || git bundle create -q "$tmp/bundle" "$ref" --not --remotes=origin ||
  not_run "git bundle failed"
url=$(git remote get-url origin)
case "$url" in git@github.com:*) url=https://github.com/${url#git@github.com:} ;; esac

# Who asked for the run and what it is, for the monitor.
runs=${CONSTRUE_REMOTE_RUNS:-} id="construe-$(date +%s)-$$"
agent=person; [ "${CLAUDECODE:-}" = 1 ] && agent=claude-code
kind=verify; [ "$steps" = run ] && kind=run
info="project=construe
script=$kind
label=$(printf '%s %s' "$branch" "$steps" | LC_ALL=C tr -c 'A-Za-z0-9 ._/:#()+,-' '_' | cut -c1-120)
plan=prepare,$steps
agent=$agent"
[ -z "${CLAUDE_CODE_SESSION_ID:-}" ] || info="$info
session=$(printf '%s' "$CLAUDE_CODE_SESSION_ID" | LC_ALL=C tr -cd 'A-Za-z0-9-' | cut -c1-8)"

echo "remote: $what, steps $steps"
"${ssh_cmd[@]}" "$host" "set -e
mkdir -p $(q "$base"); cd $(q "$base"); base=\$PWD; cd; mkdir -p $(q "$tree"); cd $(q "$tree")
runs=$(q "$runs"); [ -n \"\$runs\" ] && [ -d \"\$runs\" ] && [ -w \"\$runs\" ] || runs=
t0=\$(date +%s) verdict=not-run code=2
announce() { [ -z \"\$runs\" ] || { printf '%s\n' $(q "$info") \"pid=\$\$\" \"start=\$t0\" \"\$@\" >\"\$runs/.$id.tmp\" && mv -f \"\$runs/.$id.tmp\" \"\$runs/$id.start\"; } || true; }
finish() { [ -z \"\$runs\" ] || [ -e \"\$runs/$id.end\" ] || { printf 'verdict=%s\ncode=%s\nend=%s\n' \$verdict \$code \"\$(date +%s)\" >\"\$runs/.$id.end.tmp\" && mv -f \"\$runs/.$id.end.tmp\" \"\$runs/$id.end\"; } || true; }
trap finish EXIT
announce state=queued
exec 9>\"\$base/lock\"; flock -n 9 || { echo 'waiting for another run'; flock 9; }
announce slot=1 \"slot_start=\$(date +%s)\"
[ -z \"\$runs\" ] || export CONSTRUE_REMOTE_STEPS=\"\$runs/$id.step\"
cat >\"\$base/bundle\"
[ -f .git/construe-remote ] || { git init -q; git remote add origin $(q "$url"); touch .git/construe-remote; }
git fetch -q origin
[ ! -s \"\$base/bundle\" ] || git fetch -q \"\$base/bundle\" $(q "$ref")
git checkout -q -f --detach $commit; git clean -fdq -e build
[ $clean = 0 ] || rm -rf build
export CONSTRUE_WASM_BASE=\$base JOBS=$jobs CONSTRUE_REMOTE_RUN=$(q "$run")
cage=; if systemd-run --user --scope --quiet -p MemoryMax=$mem true >/dev/null 2>&1; then
  cage='systemd-run --user --scope --quiet -p MemoryMax=$mem -p CPUQuota=$((jobs * 100))% -p CPUWeight=20 -p IOWeight=20'; fi
code=0; timeout --signal=TERM --kill-after=30 $secs \$cage nice -n 19 bash tools/wasm/remote/box.sh $(q "$steps") || code=\$?
case \$code in 0) verdict=green ;; 1 | 124 | 137) verdict=red ;; esac
exit \$code" <"$tmp/bundle"
rc=$?
case $rc in
  0) echo "GREEN: $what, steps $steps" ;;
  1) echo "RED: $what, steps $steps"; exit 1 ;;
  124 | 137) echo "RED: stopped after $secs s (or out of $mem)"; exit 1 ;;
  *) not_run "exit code $rc from $host" ;;
esac
exit 0
}
