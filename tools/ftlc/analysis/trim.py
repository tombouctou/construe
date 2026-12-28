#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""trim.py <program.rsp> <folder of clang's objects> <new.rsp> [--no-iges] [name of a source to add ...]

Keeps the sources a link with static libraries takes: construe's own and what they need, found in the symbols of clang's objects."""
import collections
import re
import subprocess
import sys
from pathlib import Path

rsp, objects, new, *add = sys.argv[1:]
lines = Path(rsp).read_text().splitlines()
iges = "--no-iges" in add
is_source = lambda l: re.search(r'\.(cxx|cpp|c)"?$', l)
sources = [l for l in lines if is_source(l)]
obj = {}
for p in Path(objects).glob("*.o"):
    i, name = p.name[:-2].split("_", 1)
    obj[int(i)] = p
    if Path(sources[int(i)].strip('"')).name != name:
        sys.exit(f"other order of sources: {p.name} {sources[int(i)]}")
if len(obj) != len(sources):
    sys.exit(f"{len(obj)} objects, {len(sources)} sources")
defs, needs, by = collections.defaultdict(set), collections.defaultdict(set), {str(p): i for i, p in obj.items()}
paths = list(by)
for k in range(0, len(paths), 500):
    q = subprocess.run(["nm", "-A", "-P", *paths[k:k + 500]], capture_output=True, text=True, check=True)
    for l in q.stdout.splitlines():
        f, rest = l.split(".o: ", 1) if ".o: " in l else l.split(".o]: ", 1)
        name, kind = rest.split()[:2]
        i = by[f + ".o"]
        if kind == "U":
            needs[i].add(name)
        elif kind.isupper() or kind in "vwu":
            if kind not in "wv":
                defs[name].add(i)
own = {i for i, s in enumerate(sources) if "/occt/" not in s} | {i for i, s in enumerate(sources) if Path(s.strip('"')).name in add}
kept, todo = set(own), list(own)
while todo:
    for n in needs[todo.pop()]:
        d = {i for i in defs.get(n, ()) if not (iges and "/TKDEIGES/" in sources[i])}
        if d and not d & kept:
            i = min(d)
            kept.add(i)
            todo.append(i)
out, k = [], 0
for l in lines:
    if not is_source(l):
        out.append(l)
        continue
    if k in kept:
        out.append(l)
    k += 1
if iges:
    out[0:0] = ["-DCONSTRUE_NO_IGES"]
Path(new).write_text("\n".join(out) + "\n")
print(f"kept {len(kept)} of {len(sources)} sources, {len(own)} of them construe's")
