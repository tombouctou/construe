#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""same.py <documents>: how each document differs from the first: places, and the largest relative difference of numbers."""
import json
import sys
import zipfile


def load(p):
    if zipfile.is_zipfile(p):
        z = zipfile.ZipFile(p)
        return {n: parse(z.read(n)) for n in sorted(z.namelist())}
    return parse(open(p, "rb").read())


def parse(b):
    try:
        return json.loads(b)
    except ValueError:
        return b.hex() if len(b) < 200 else f"{len(b)} bytes, hash {hash(b)}"


def walk(a, b, at, out):
    if type(a) is type(b) and isinstance(a, dict):
        for k in sorted(a.keys() | b.keys()):
            walk(a.get(k), b.get(k), f"{at}/{k}", out)
    elif type(a) is type(b) and isinstance(a, list):
        if len(a) != len(b):
            out.append((at, f"length {len(a)}", f"length {len(b)}", None))
        for i, (x, y) in enumerate(zip(a, b)):
            walk(x, y, f"{at}/{i}", out)
    elif a != b:
        num = all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in (a, b))
        out.append((at, a, b, abs(a - b) / max(abs(a), abs(b)) if num else None))


first = load(sys.argv[1])
for p in sys.argv[2:]:
    d = []
    walk(first, load(p), "", d)
    r = [x[3] for x in d if x[3] is not None]
    print(f"{p} against {sys.argv[1]}: {len(d)} places, {len(r)} numbers, the largest relative difference {max(r, default=0):.3g}")
    for at, a, b, q in d[:12]:
        print("   ", at[:110], str(a)[:70], "|", str(b)[:70])
