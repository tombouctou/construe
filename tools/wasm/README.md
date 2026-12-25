# construe for WebAssembly

Work in progress in this fork: the geometry kernel and the console programs, without the Qt interface.

- Emscripten 4.0.7 (the version Qt 6.11.3 for WebAssembly is built with), pthreads, JavaScript exceptions.
  Run `python3 tools/wasm/patch_emscripten.py <emsdk>/upstream/emscripten` once: this version has a race that rarely
  hangs or crashes a threaded program; the script applies the fixes made in later versions.
- Libraries: vcpkg with the triplet `wasm32-construe-mt` (`tools/wasm/triplets`), versions of `vcpkg.json`;
  OpenH264 is not used, recording to MP4 is not available.
- All modules are linked statically.

```
source <emsdk>/emsdk_env.sh
export VCPKG_ROOT=<vcpkg> CONSTRUE_WASM_DEPS=<vcpkg installed folder of the triplet>
cmake --preset wasm-emscripten
cmake --build --preset wasm --target construe_rec_cli
node build/wasm/bin/construe_rec_cli.js part.step --out part.construe
```

## Checking the build

`construe_wasm_check` needs no reference build: it compares the kernel with values known from formulas and with
properties that every correct result has.

```
cmake --build --preset wasm --target construe_wasm_check
node build/wasm/bin/construe_wasm_check.js kernel
node build/wasm/bin/construe_wasm_check.js library $(find assets/library -name template.construe)
```

- `kernel`: volumes of primitives, fillets and booleans against formulas; vol(A+B) + vol(A*B) = vol A + vol B and
  vol(A-B) = vol A - vol(A*B) for pairs of bodies in many positions; STEP and BREP round trips; closed meshes.
- `library`: every part is rebuilt from its features; each body must be valid, with a closed mesh of the same volume.
  Features with errors fail the check, features with warnings are listed.

`tools/wasm/remote/verify.sh` does the build and the checks on another machine over ssh: it sends the working tree,
keeps the libraries and the build folder there between runs, and ends with GREEN, RED or NOT RUN. The address of the
machine is a local setting, see the header of the script.
