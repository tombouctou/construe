#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""speed.py <runs> <input> <name=command ...>: run programs in turn on one input; medians and hashes of what they write.

The command is a shell command; the input, --out and --log are added."""
import collections
import hashlib
import json
import os
import re
import resource
import statistics
import subprocess
import sys
import tempfile
import time

runs, part, *progs = sys.argv[1:]
progs = [p.split("=", 1) for p in progs]
r = collections.defaultdict(list)
d = tempfile.mkdtemp(dir=os.getcwd())
for i in range(int(runs)):
    for name, cmd in progs:
        o, l = f"{d}/x.construe", f"{d}/x.json"
        for f in (o, l):
            if os.path.exists(f):
                os.remove(f)
        a, t = resource.getrusage(resource.RUSAGE_CHILDREN), time.time()
        q = subprocess.run(f"{cmd} {part} --out {o} --log {l}", shell=True, capture_output=True, text=True, errors="replace")
        w, b = time.time() - t, resource.getrusage(resource.RUSAGE_CHILDREN)
        h = hashlib.md5(open(o, "rb").read()).hexdigest()[:8] if os.path.exists(o) else "-"
        try:
            s = json.load(open(l))["seconds"]
        except Exception:
            s = float("nan")
        r[name].append((w, s, b.ru_utime + b.ru_stime - a.ru_utime - a.ru_stime, q.returncode, h))
        if q.returncode and i == 0:
            print(name, "rc", q.returncode, (q.stdout + q.stderr)[-1500:], flush=True)
print(os.path.basename(part), "load", os.getloadavg()[0])
for name, _ in progs:
    x, m = r[name], lambda k: statistics.median(v[k] for v in r[name])
    print(f"  {name:22} wall {m(0):7.2f} [{min(v[0] for v in x):.2f}..{max(v[0] for v in x):.2f}]  inside {m(1):7.2f}  cpu {m(2):7.2f}  {dict(collections.Counter(v[3:] for v in x))}", flush=True)
