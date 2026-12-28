#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# em_edit.sh <folder of em_ninja.py> <ninja> <name of a source>: how long Emscripten builds after an edit of one source: its object and the link.
set -uo pipefail
for i in 1 2 3; do rm "$1"/o/*_"$3".o; s=$(date +%s%N); "$2" -C "$1" -j 8 --quiet; echo "Emscripten, one source again: rc $? $(( ($(date +%s%N) - s) / 1000000 )) ms"; done
