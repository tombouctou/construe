#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
"""Prepare a one-command build of a console program for x86-64 Linux, see tools/ftlc/README.md.

    prepare.py --build <configured cmake folder> --occt <OpenCASCADE source> --include <installed headers> --out <folder>
               [--target construe_rec_cli] [--clang <clang++>]

The list of sources, definitions and generated files comes from the configured CMake folder (Ninja; any platform).
Written to --out:
    occt/, include/   copies of the OpenCASCADE sources and of all headers, with the edits FTLC needs
    generate.sh       makes the generated sources again
    <target>.rsp      arguments and sources, one per line
    clang/build.ninja the same sources for clang, an object per file, precompiled headers as in CMake (with --clang)
The sources of construe are not copied: they are compiled where they are.
"""
import argparse
import os
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

HEADERS = (".hxx", ".lxx", ".gxx", ".pxx", ".h")
SOURCES = (".cxx", ".cpp", ".c")
# The same functions, word for word, are in io_mesh/deflate.cpp and io_mesh/stl.cpp. Archives hide that, one command does not.
DUPLICATES = ("src/io_sheet/deflate.cpp", "src/io_sheet/file_write.cpp")


def read(p):
    return Path(p).read_text(encoding="utf-8", errors="surrogateescape")


def write(p, s):
    Path(p).write_text(s, encoding="utf-8", errors="surrogateescape")


def replace(p, old, new):
    s = read(p)
    if old not in s:
        sys.exit(f"prepare: {p}: the text to edit is not there (another version of the library?): {old[:70]!r}")
    write(p, s.replace(old, new))


def prepend(p, *headers):
    write(p, "".join(f"#include <{h}>\n" for h in headers) + read(p))


def edit_eigen(eigen):
    """std::is_base_of is instantiated too early (FTLC issues 10, 92); a default argument that names Mode."""
    p = eigen / "Eigen/src/Core/util/XprHelper.h"
    for name, base in (("matrix", "MatrixBase"), ("permutation", "PermutationBase")):
        replace(p, f"template <typename XprType>\nstruct is_{name}_base_xpr : std::is_base_of<{base}<remove_all_t<XprType>>, remove_all_t<XprType>> {{}};",
                f"template <typename D>\nstd::true_type {name}_base_test(const volatile {base}<D>*);\n"
                f"std::false_type {name}_base_test(const volatile void*);\ntemplate <typename XprType>\n"
                f"struct is_{name}_base_xpr : decltype({name}_base_test(static_cast<remove_all_t<XprType>*>(nullptr))) {{}};")
    replace(eigen / "Eigen/src/Geometry/Transform.h",
            "inline Transform inverse(TransformTraits traits = (TransformTraits)Mode) const;",
            "inline Transform inverse(TransformTraits traits) const;\n"
            "  EIGEN_DEVICE_FUNC inline Transform inverse() const { return inverse(TransformTraits(int(Mode_))); }")


def edit_occt(occt, headers):
    where = {}
    for r, _, files in os.walk(occt):
        for f in files:
            where[f] = os.path.join(r, f)
    # All headers in one folder: the same file reached by two paths is two files for the program.
    for f, p in list(where.items()):
        if f.endswith(HEADERS):
            if (headers / f).exists():
                os.remove(p)
            else:
                shutil.move(p, headers / f)
    up = re.compile(r'(#\s*include\s*")(?:\.\./)+(?:[^"/]+/)*([^"/]+")')
    for p in [*(p for f, p in where.items() if f.endswith(SOURCES)), *(headers / f for f in os.listdir(headers))]:
        a = read(p)
        b = up.sub(r"\1\2", a)
        if a != b:
            write(p, b)
    # A header another file has read already is not read again: its includes and macros must be asked for here.
    for f in ("Geom2d_BoundedCurve Geom2d_BSplineCurve Geom_SurfaceOfLinearExtrusion Geom_Conic Geom_BoundedCurve "
              "Geom_OffsetCurve Geom_SweptSurface Geom_ElementarySurface Poly_Polygon2D Poly_Polygon3D XCAFDoc_Centroid").split():
        prepend(where[f + ".cxx"], "Standard_Dump.hxx", "TCollection_AsciiString.hxx")
    # Headers read while a macro changes their names.
    prepend(where["step.tab.cxx"], "step.tab.hxx")
    for f in ("Geom2dInt_TheIntersectorOfTheIntConicCurveOfGInter.hxx", "HLRBRep_TheIntersectorOfTheIntConicCurveOfCInter.hxx"):
        write(headers / f, re.sub(r"\bTheImpTool\b", "theImplicitTool", read(headers / f)))
    # Two classes with one name in two files.
    replace(where["Contap_TheSearch_0.cxx"], "#include <IntStart_SearchOnBoundaries.gxx>",
            "#define MinFunction Contap_MinFunction\n#include <IntStart_SearchOnBoundaries.gxx>")
    # Conversions FTLC does not find.
    replace(where["TopOpeBRepTool_BoxSort.cxx"], "*((MTOhbt*)&myHBT) =", "const_cast<MTOhbt&>(myHBT) =")
    replace(where["TDF_Data.cxx"], "new (anIncAllocator) TDF_LabelNode", "new (myLabelNodeAllocator) TDF_LabelNode")
    replace(where["AIS_Manipulator.cxx"], ": gce_MakeDir(aPosLoc, myStartPick);", ": gce_MakeDir(aPosLoc, myStartPick).Value();")
    for f, p in where.items():
        if f.startswith("BRepMeshData_") and f.endswith(".cxx") and "new (myAllocator)" in read(p):
            replace(p, "new (myAllocator)", "new (occ::handle<NCollection_BaseAllocator>(myAllocator))")
    # No call stack in messages: there is no execinfo.h.
    replace(where["Standard_StackTrace.cxx"], "defined(__ANDROID__)", "(defined(__ANDROID__) || defined(__FTLC__))")


def main():
    a = argparse.ArgumentParser()
    for o in ("build", "occt", "include", "out"):
        a.add_argument("--" + o, required=True, type=lambda s: Path(s).resolve())
    a.add_argument("--target", default="construe_rec_cli")
    a.add_argument("--clang")
    a = a.parse_args()
    root = Path(__file__).resolve().parents[2]

    ninja = ["ninja", "-C", str(a.build)]
    say = lambda *c: subprocess.run([*ninja, *c], check=True, capture_output=True, text=True).stdout
    made = [l.split(":")[0] for l in say("-t", "targets", "all").splitlines() if ": CUSTOM_COMMAND" in l]
    made = [m for m in made if m.endswith((".cpp", ".h", ".inc")) and not os.path.isabs(m)]
    # Their own commands only: ninja would first compile everything these files are ordered after. They hold the hash of
    # the sources of a module, so build.sh runs them before every build; a file with the same text is not written.
    steps = "".join("(" + say("-t", "commands", "-s", m).strip() + ")\n" for m in made)
    a.out.mkdir(parents=True, exist_ok=True)
    write(a.out / "generate.sh", "set -e\ncd " + shlex.quote(str(a.build)) + "\n" + steps)
    subprocess.run(["bash", str(a.out / "generate.sh")], check=True, stdout=subprocess.DEVNULL)

    commands = say("-t", "commands", a.target).splitlines()
    jobs, defines, pch = [], [], {}
    for c in commands:
        if " -c " not in c or " && " in c:
            continue
        w = shlex.split(c)
        src = os.path.normpath(os.path.join(a.build, w[w.index("-c") + 1]))
        d = [x for x in w if x.startswith("-D")]
        if "cmake_pch" in os.path.basename(src):
            pch[os.path.dirname(src)] = d
            continue
        if os.path.relpath(src, root) in DUPLICATES:
            continue
        use = next((os.path.dirname(x) for x in w if x.endswith("cmake_pch.hxx.pch")), None)
        jobs.append((src, d, use and os.path.normpath(os.path.join(a.build, use))))
        defines += [x for x in d if x not in defines]
    toolkits = sorted(set(re.findall(r"lib(TK\w+)\.a", commands[-1])))
    if not jobs or not toolkits:
        sys.exit(f"prepare: {a.build}: no sources or no OpenCASCADE libraries in the commands of {a.target}")

    for d in ("occt", "include"):
        shutil.rmtree(a.out / d, ignore_errors=True)
    shutil.copytree(a.occt / "src", a.out / "occt",
                    ignore=lambda r, names: [n for n in names if n in ("GTests", "TKOpenGl", "TKOpenGles", "Draw")])
    shutil.copytree(a.include, a.out / "include")
    inc = a.out / "include"
    edit_eigen(inc / "eigen3")
    edit_occt(a.out / "occt", inc / "opencascade")

    occt = []
    for tk in toolkits:
        d = next((a.out / "occt").glob(f"*/{tk}"))
        occt += sorted(str(p) for p in d.rglob("*") if p.suffix in SOURCES)
    includes = [f"-I{root}/src", f"-I{a.build}/generated"]
    includes += [x for d in ("", "/eigen3", "/opencascade") for x in ("-isystem", f"{inc}{d}")]
    # No_Exception and NDEBUG are what a release build of OpenCASCADE has; the empty macro turns off a check for xlocale.h.
    defines = [x for x in defines if x not in ("-DOCC_CONVERT_SIGNALS", "-DHAVE_GLES2_EXT")]
    defines += ["-DNDEBUG", "-DOCCT_NO_PLUGINS", "-DNo_Exception", "-DOCCT_CLOCALE_POSIX2008="]
    flags = ["-std=c++20", "-O3", "-ffp-contract=off", "-pthread", "-w", *defines, *includes]
    # The order matters to FTLC: OpenCASCADE first gives names of the standard library to later files.
    sources = sorted(j[0] for j in jobs) + occt
    quote = lambda s: '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"' if re.search(r'[\s"\\]', s) else s
    write(a.out / f"{a.target}.rsp", "\n".join(map(quote, flags + sources)) + "\n")

    if a.clang:
        # The clang of emsdk has lld, but not under the name for ELF.
        beside = Path(shutil.which(a.clang) or a.clang).resolve().parent
        (a.out / "clang").mkdir(exist_ok=True)
        linker = ""
        if shutil.which("ld.lld") or (beside / "ld.lld").exists():
            linker = "-fuse-ld=lld"
        elif (beside / "lld").exists():
            link = a.out / "clang/ld.lld"
            link.unlink(missing_ok=True)
            link.symlink_to(beside / "lld")
            linker = f"--ld-path={link}"
        esc = lambda s: s.replace("$", "$$").replace(" ", "$ ").replace(":", "$:")
        out = [f"cxx = {a.clang}", f"flags = -march=haswell {' '.join(shlex.quote(x) for x in flags)}",
               "rule cc", "  command = $cxx $flags $pch -MMD -MF $out.d -c $in -o $out", "  depfile = $out.d", "  deps = gcc",
               "rule c", "  command = $cxx -x c -march=haswell -O3 -pthread -w " + " ".join(shlex.quote(x) for x in defines + includes)
               + " -MMD -MF $out.d -c $in -o $out", "  depfile = $out.d", "  deps = gcc",
               "rule pch", "  command = $cxx $flags -fpch-instantiate-templates -x c++-header -MMD -MF $out.d -c $in -o $out",
               "  depfile = $out.d", "  deps = gcc",
               "rule ld", f"  command = $cxx -pthread {linker} -Wl,--gc-sections @$out.rsp -o $out -ldl",
               "  rspfile = $out.rsp", "  rspfile_content = $in"]
        names = {d: f"pch/{i}.pch" for i, d in enumerate(sorted(pch))}
        out += [f"build {n}: pch {esc(d)}/cmake_pch.hxx" for d, n in names.items()]
        use = {j[0]: j[2] for j in jobs}
        objects = []
        for i, s in enumerate(sources):
            o = f"o/{i}_{os.path.basename(s)}.o"
            objects.append(o)
            p = names.get(use.get(s))
            out.append(f"build {o}: {'c' if s.endswith('.c') else 'cc'} {esc(s)}" + (f" | {p}\n  pch = -include-pch {p}" if p else ""))
        out += [f"build {a.target}: ld {' '.join(objects)}", f"default {a.target}"]
        write(a.out / "clang/build.ninja", "\n".join(out) + "\n")
    print(f"prepared: {len(jobs)} sources of construe, {len(occt)} of OpenCASCADE ({len(toolkits)} toolkits)")


if __name__ == "__main__":
    main()
