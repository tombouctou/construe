#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
"""Measure builds: bench.py ftlc|clang <results.json>, after tools/ftlc/build.sh with the same settings.

A clean build, a build with nothing changed, a build after an edit of one source and of one header included widely.
The edits are undone. Use a machine that does nothing else.
"""
import json
import os
import re
import resource
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(os.environ.get("CONSTRUE_FTLC_OUT", ROOT / "build/ftlc"))
JOBS = os.environ.get("CONSTRUE_JOBS", str(os.cpu_count()))
SOURCE, HEADER = ROOT / "src/regen/eval_import.cpp", ROOT / "src/doc/types.h"
which, report = sys.argv[1:3]
results = []


def run(name, cmd):
    a, t = resource.getrusage(resource.RUSAGE_CHILDREN), time.time()
    p = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT)
    wall, b = time.time() - t, resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu = b.ru_utime + b.ru_stime - a.ru_utime - a.ru_stime
    results.append({"name": name, "rc": p.returncode, "wall": round(wall, 2), "cpu": round(cpu, 1),
                    "max_rss_gib": round(b.ru_maxrss / 2**20, 2), "load": os.getloadavg()[0]})
    Path(report).write_text(json.dumps(results, indent=1))
    print(results[-1], flush=True)
    if p.returncode:
        sys.exit((p.stdout + p.stderr)[-3000:])


def edits(name, cmd):
    source, header = SOURCE.read_text(), HEADER.read_text()
    try:
        for i in range(3):
            SOURCE.write_text(source.replace('"/brep"', f'"/brep{i}"', 1))
            run(f"{name}, one source edited", cmd)
        SOURCE.write_text(source)
        run(f"{name}, edit undone", cmd)
        for i in range(2):
            HEADER.write_text(header + f"\nnamespace construe {{ inline int benchEdit{i}() {{ return {i}; }} }}\n")
            run(f"{name}, one header edited", cmd)
    finally:
        SOURCE.write_text(source)
        HEADER.write_text(header)
    run(f"{name}, edit undone", cmd)


# The files in memory, as in the second of two builds.
for d in (OUT / "occt", OUT / "include", ROOT / "src"):
    for f in d.rglob("*"):
        if f.is_file():
            f.read_bytes()
if which == "ftlc":
    build = ["tools/ftlc/build.sh"]
    for _ in range(3):
        run("ftlc, clean", [*build, "--clean"])
else:
    build = ["ninja", "-C", str(OUT / "clang"), "-j", JOBS, "--quiet"]
    for d in ("o", "pch"):
        shutil.rmtree(OUT / "clang" / d, ignore_errors=True)
    for f in (".ninja_log", ".ninja_deps"):
        (OUT / "clang" / f).unlink(missing_ok=True)
    rules = (OUT / "clang/build.ninja").read_text().splitlines()
    own = [r.split(":")[0][6:] for r in rules if re.match(r"build o/\S+: cc? ", r) and f"{OUT}/occt/" not in r]
    run("clang, clean: construe", [*build, *own])
    run("clang, clean: the rest, OpenCASCADE and link", build)
    build = ["tools/ftlc/build.sh", "--compiler", "clang"]
for _ in range(3):
    run(f"{which}, nothing changed", build)
edits(which, build)
