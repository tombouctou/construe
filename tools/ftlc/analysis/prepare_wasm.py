#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""prepare_wasm.py <prepared folder> <program.rsp> <new folder>: the prepared sources again for wasm32-wasi, without threads and signals."""
import re
import shutil
import sys
from pathlib import Path

old, rsp, new = Path(sys.argv[1]).resolve(), sys.argv[2], Path(sys.argv[3]).resolve()
root = Path(__file__).resolve().parents[3]
for d in ("occt", "include"):
    shutil.rmtree(new / d, ignore_errors=True)
    shutil.copytree(old / d, new / d)
where = {p.name: p for p in (new / "occt").rglob("*") if p.is_file()}
read = lambda p: p.read_text(encoding="utf-8", errors="surrogateescape")
write = lambda p, s: p.write_text(s, encoding="utf-8", errors="surrogateescape")


def sub(name, a, b):
    s = read(where[name])
    if a not in s:
        sys.exit(f"{name}: no {a!r}")
    write(where[name], s.replace(a, b))


for n in ("OSD_Process.cxx", "OSD_Path.cxx", "Message_PrinterOStream.cxx", "OSD_Chronometer.cxx", "Font_FontMgr.cxx", "STEPConstruct_AP203Context.cxx"):
    if n in where:
        sub(n, "defined(__EMSCRIPTEN__)", "(defined(__EMSCRIPTEN__) || defined(__wasi__))")
# No signals: a fault is a trap.
write(where["OSD_signal.cxx"], """#include <OSD.hxx>
#include <OSD_Exception_CTRL_BREAK.hxx>
void OSD::SetSignal(OSD_SignalMode, bool) {}
void OSD::SetThreadLocalSignal(OSD_SignalMode, bool) {}
void OSD::SetFloatingSignal(bool) {}
OSD_SignalMode OSD::SignalMode() { return OSD_SignalMode_AsIs; }
bool OSD::ToCatchFloatingSignals() { return false; }
void OSD::ControlBreak() {}
int OSD::SignalStackTraceLength() { return 0; }
void OSD::SetSignalStackTraceLength(int) {}
""")
# size_t has 8 bytes here and a pointer has 4; this allocator is not the default one.
sub("Standard_MMgrOpt.cxx", "Standard_STATIC_ASSERT(sizeof(size_t) == sizeof(void*));", "")
s = read(where["OSD_SharedLibrary.cxx"])
s = s.replace("#include <dlfcn.h>", "#define RTLD_LAZY 1\n#define RTLD_NOW 2\nstatic void* dlopen(const char*, int) { return nullptr; }\n"
              "static void* dlsym(void*, const char*) { return nullptr; }\nstatic int dlclose(void*) { return 0; }\nstatic const char* dlerror() { return \"\"; }")
write(where["OSD_SharedLibrary.cxx"], s)
out = []
for l in Path(rsp).read_text().splitlines():
    if l == "-pthread":
        continue
    # the sources of this checkout; the generated files stay where they were made
    out.append(l.replace(str(old) + "/", str(new) + "/").replace(str(old.parents[1]) + "/src", str(root / "src")))
k = next(i for i, l in enumerate(out) if re.search(r"\.(cxx|cpp|c)\"?$", l))
out[k:k] = ["-DCONSTRUE_NO_THREADS",
            # off Linux Eigen uses alloca only where a macro of this name is seen: then its headers differ from file to file
            "-DEIGEN_ALLOCA=__builtin_alloca"]
write(new / "program.rsp", "\n".join(out) + "\n")
print("prepared", new)
