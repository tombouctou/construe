#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""mem.py [--small-pages] [--limit seconds] <command>: run it; print time, processor time, peak memory and how the memory grew."""
import ctypes
import os
import resource
import subprocess
import sys
import time

a = sys.argv[1:]
if a[0] == "--small-pages":
    a.pop(0)
    ctypes.CDLL(None).prctl(41, 1, 0, 0, 0)  # PR_SET_THP_DISABLE, kept over exec
limit = 1e9
if a[0] == "--limit":
    limit = float(a[1])
    a = a[2:]
t, grew, last = time.time(), [], 0
p = subprocess.Popen(a)
while p.poll() is None:
    time.sleep(0.2)
    w = time.time() - t
    if w - last >= 10:
        last = w
        try:
            s = dict(l.split(":", 1) for l in open(f"/proc/{p.pid}/status"))
            grew.append(f"{w:.0f}s:{int(s['VmRSS'].split()[0]) / 2**20:.1f}")
        except (OSError, KeyError):
            pass
    if w > limit:
        p.kill()
    try:  # stop before the whole job is stopped
        if int(open(f"/proc/{p.pid}/statm").read().split()[1]) * 4096 > float(os.environ.get("MAX_GIB", 15.7)) * 2**30:
            print("mem.py: stopped, too much memory", flush=True)
            p.kill()
    except (OSError, IndexError):
        pass
u = resource.getrusage(resource.RUSAGE_CHILDREN)
print(f"mem.py: rc {p.returncode} wall {time.time() - t:.1f} s cpu {u.ru_utime + u.ru_stime:.1f} s peak {u.ru_maxrss / 2**20:.2f} GiB major faults {u.ru_majflt} | {' '.join(grew)}", flush=True)
sys.exit(p.returncode)
