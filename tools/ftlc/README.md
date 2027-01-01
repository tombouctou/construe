# construe with FTLC

A build of the console programs for x86-64 Linux with [FTLC](https://github.com/rysana-os/ftlc) 0.4.28. FTLC compiles a
whole program in one command and links nothing it has not compiled, so OpenCASCADE is compiled from its sources too.

The page and the WebAssembly programs are not built with it: FTLC makes WebAssembly for WASI only, without threads, and
knows nothing of Emscripten and Qt. They stay with Emscripten, see [tools/wasm](../wasm/README.md).

```
cmake --preset wasm-emscripten                 # or another Ninja preset: the lists of sources are taken from it
export CONSTRUE_OCCT_SRC=<OpenCASCADE 8.0.1>   # <vcpkg>/buildtrees/opencascade/src/V8_0_1-....clean
export CONSTRUE_INCLUDE_DIR=<installed headers>  # <vcpkg installed>/<triplet>/include
tools/ftlc/build.sh
build/ftlc/construe_rec_cli part.step --out part.construe
```

FTLC is the default of `build.sh`: a clean build is about 7 times faster. `build.sh --compiler clang` builds the same
sources with clang, an object per file: take it when you edit sources and build again and again.

| 8 cores of an EPYC 9754, `-O3`, construe and OpenCASCADE, 5429 sources | FTLC 0.4.28 | clang 21 |
|---|---|---|
| clean build | 155 s | 1072 s (construe alone 320 s) |
| one source edited | 146 s | 4.9 s |
| one header edited that 124 files include | 148 s | 224 s |
| nothing changed | 0.3 s | 0.15 s |
| memory | 15 GiB | 0.9 GiB for one compiler, 8 of them |

The programs write the same documents byte for byte, but the one made by FTLC is slower: a part of 26 faces takes
1.83 s against 0.35 s (medians of 20 runs), a screw 20.8 s against 14.2 s (of 3 runs). The cause is not known.
Take clang for a program that will be used and not only checked.

FTLC reads the whole program again after any edit (its issue 675): the cache helps only when nothing has changed.
It was killed with a memory limit of 14 GB. `bench.py` measures both.

- `build.sh`: gets the release, checks its hash, builds the compiler again with `patches/`, then builds the program.
- `prepare.py`: the lists of sources and the copies of OpenCASCADE and Eigen with the edits FTLC needs. Run
  `build.sh --prepare` after files are added or removed.

## Patches of the compiler

They are for the commit 1786465 (0.4.28, MIT licence); the release without them does not build this program.

- `0001`: a `using namespace` seen in one file was not seen in later ones (issue 37, closed, still happens).
- `0002`: with C files in the program, `void(Json&)` and `void(const Json&)` were called through one signature.

`patches/0.5.1` holds two more, for the trial of the kernel on WebAssembly (MATH-1158). `build.sh` does not use them: they
are for 0.5.1 (commit a183aae), on top of `0001` and `0002`, and apply to 0.5.11 too.

- `0003`: the size, the destructor, the offset of a cast and the type of an object were found by comparing its class with
  every class of the program in turn; now with a `switch`.
- `0004`: quick `sin`, `cos`, `atan`, `atan2`, `asin`, `acos` for WebAssembly, which has no fused multiply-add. When the
  rounding of the quick result is in doubt, the exact version is called, so the bits are the same.

`tests/run.sh` tests both; `analysis/speed3.sh` and `analysis/same.sh` compare the speed and the documents of programs.

## Known faults of FTLC and what is done about them

| Fault | Here |
|---|---|
| `std::is_base_of` is instantiated too early (issues 10, 92) | two traits of Eigen are written with overloads |
| A default argument that names a member enumerator: "redefinition" | an overload in `Transform.h` of Eigen |
| A header read by an earlier file is not read again: macros and names are missing (issues 253, 390) | explicit includes in 11 files of OpenCASCADE |
| A header read under other macros: "redefinition" (issues 179, 407) | `step.tab.cxx`, two `TheIntersector...` headers |
| Classes with one name in two files are one class | `MinFunction` is renamed in one of them |
| Some conversions between handles are not found | written out in `TDF`, `TopOpeBRepTool`, `AIS`, `BRepMeshData` |
| A name of the standard library wins over ours | `(quoted)(...)` and `kernel::exchange(...)` in the sources of construe |
| The result depends on the order of files | sources of construe first, sorted |
| No call stack (`execinfo.h`) | turned off in `Standard_StackTrace.cxx` |
