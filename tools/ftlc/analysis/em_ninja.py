#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""em_ninja.py <program.rsp> <folder> <em++> [flags]: the same sources with Emscripten, an object per file, no threads."""
import os
import shlex
import sys
from pathlib import Path
rsp, out, em, *extra = sys.argv[1:]
words = [w for l in open(rsp) for w in shlex.split(l)]
src = [w for w in words if w.endswith((".cpp", ".cxx", ".c")) and not w.startswith("-")]
flags = [w for w in words if w not in set(src) and w != "-pthread"] + extra
c = [f for f in flags if not f.startswith("-std=")]
q = lambda f: " ".join(shlex.quote(x) for x in f)
out = Path(out)
out.mkdir(parents=True, exist_ok=True)
link = "-sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=4GB -sSTACK_SIZE=8MB -sEXIT_RUNTIME=1 -sENVIRONMENT=node --profiling-funcs"
r = [f"rule cc\n  command = {em} {q(flags)} -MMD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc",
     f"rule ccs\n  command = {em} {q(flags)} -include set -c $in -o $out",  # a file that counts on the precompiled header
     f"rule c\n  command = {em.replace('em++', 'emcc')} {q(c)} -c $in -o $out",
     f"rule ld\n  command = {em} -O3 {q(extra)} {link} @$out.rsp -o $out\n  rspfile = $out.rsp\n  rspfile_content = $in"]
objs = []
for i, s in enumerate(src):
    objs.append(f"o/{i}_{os.path.basename(s)}.o")
    r.append(f"build {objs[-1]}: {'c' if s.endswith('.c') else 'ccs' if s.endswith('/rename_refs.cpp') else 'cc'} {s}")
r.append(f"build program.js: ld {' '.join(objs)}\ndefault program.js")
(out / "build.ninja").write_text("\n".join(r) + "\n")
print(len(src), "sources")
