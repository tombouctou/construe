#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""profile.py native <program> <samples> <nm> | profile.py wasm <file.cpuprofile>: where the time goes, by function and by group."""
import bisect
import collections
import json
import os
import re
import subprocess
import sys

GROUPS = [("log exp pow", r"log|exp(?!a|l|r)|pow"), ("sin cos tan", r"sin|cos|tan(?!d)"), ("atan acos", r"atan|acos|asin"), ("fma in software", r"fma"),
          ("sqrt hypot", r"sqrt|hypot")]
MATH = re.compile(r"^_*(ftl_|ieee754_|kernel_)*(log|log2|log10|log1p|exp|exp2|expm1|pow|sin|cos|sincos|tan|atan|atan2|acos|asin|sqrt|hypot|cbrt|rem_pio2|rem_pio2_large|fma)[a-z0-9_]*$")
MEMORY = re.compile(r"^_*(ftl_)?(emscripten_builtin_)?(malloc|free|calloc|realloc|memset|memcpy|memmove|memcmp|dlmalloc|dlfree|operator new|operator delete|_Zn[wa]|_Zd[la])|^(Zn|Zd)|Allocat")

def group(n):
    if n.startswith("[libm"):
        return "maths: libm, all functions"
    if n.startswith("[libc"):
        return "libc: memory, strings, locks"
    if n.startswith("[libstdc") or n.startswith("[libgcc"):
        return "types, exceptions"
    if MATH.match(n):
        for g, r in GROUPS:
            if re.search(r, n):
                return "maths: " + g
        return "maths: other"
    if MEMORY.search(n):
        return "memory"
    if re.search(r"dynamic_cast|DynamicType|IsKind|SubType|exc_|throw|unwind|personality|Unwind", n):
        return "types, exceptions"
    return "other"

c = collections.Counter()
if sys.argv[1] == "native":
    _, _, prog, samples, nm = sys.argv
    syms = []
    for l in subprocess.run([nm, "-C", prog], capture_output=True, text=True).stdout.splitlines():
        w = l.split(" ", 2)
        if len(w) == 3 and w[0] and w[1] in "tTwWiVu":
            syms.append((int(w[0], 16), w[2]))
    syms.sort()
    at = [s[0] for s in syms]
    maps = []
    for l in open(samples + ".maps"):
        w = l.split()
        if len(w) > 5:
            lo, hi = (int(x, 16) for x in w[0].split("-"))
            maps.append((lo, hi, w[5]))
    exe = os.path.realpath(prog)
    moves = open(prog, "rb").read(18)[16] == 3
    base = min((m[0] for m in maps if m[2] == exe), default=0) if moves else 0
    for l in open(samples):
        a = int(l, 16)
        m = next((m for m in maps if m[0] <= a < m[1]), None)
        if m and m[2] != exe and "/" in m[2]:
            c["[" + os.path.basename(m[2]) + "]"] += 1
            continue
        k = bisect.bisect_right(at, a - base) - 1
        c[syms[k][1] if k >= 0 else "?"] += 1
else:
    p = json.load(open(sys.argv[2]))
    names = {n["id"]: n["callFrame"]["functionName"] + ("" if n["callFrame"]["url"].startswith("wasm") or not n["callFrame"]["url"] else " [js]") for n in p["nodes"]}
    for i, d in zip(p["samples"], p["timeDeltas"]):
        c[names[i]] += d / 1000
for x in ("(idle)", "(program)"):
    c.pop(x, None)
total = sum(c.values())
g = collections.Counter()
for n, v in c.items():
    g[group(n)] += v
print(f"total {total:.0f} ms of samples")
for n, v in g.most_common():
    print(f"  {100 * v / total:5.1f} %  {n}")
print("functions")
for n, v in c.most_common(45):
    print(f"  {100 * v / total:5.1f} %  {n[:150]}")
