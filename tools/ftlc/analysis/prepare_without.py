#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""prepare_without.py <names,comma separated | none> <arguments of prepare.py>: prepare without some of the edits FTLC needed.

Names: eigen, dump, step, intool, minfunction, conversions, order. The moves of headers into one folder always stay."""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import prepare as p

skip = set(sys.argv.pop(1).split(","))
prepend, replace, write, eigen = p.prepend, p.replace, p.write, p.edit_eigen
conv = ("TopOpeBRepTool_BoxSort.cxx", "TDF_Data.cxx", "AIS_Manipulator.cxx")


def my_prepend(f, *h):
    if ("step" if Path(f).name == "step.tab.cxx" else "dump") not in skip:
        prepend(f, *h)


def my_replace(f, a, b):
    n = Path(f).name
    if n == "Contap_TheSearch_0.cxx" and "minfunction" in skip:
        return
    if (n in conv or n.startswith("BRepMeshData_")) and "conversions" in skip:
        return
    replace(f, a, b)


def my_write(f, s):
    f = Path(f)
    if f.name.endswith(("IntersectorOfTheIntConicCurveOfGInter.hxx", "IntersectorOfTheIntConicCurveOfCInter.hxx")) and "theImplicitTool" in s and "intool" in skip:
        return
    if f.suffix == ".rsp" and "order" in skip:
        lines = s.splitlines()
        k = next(i for i, l in enumerate(lines) if not l.startswith(("-", '"-')) and re.search(r"\.(cxx|cpp|c)\"?$", l))
        s = "\n".join(lines[:k] + sorted(lines[k:], key=lambda l: "/occt/" not in l)) + "\n"
    write(f, s)


p.prepend, p.replace, p.write = my_prepend, my_replace, my_write
p.edit_eigen = (lambda e: None) if "eigen" in skip else eigen
p.main()
