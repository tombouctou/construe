# construe for WebAssembly

Work in progress in this fork: the geometry kernel and the console programs, without the Qt interface.

- Emscripten 4.0.7 (the version Qt 6.11.3 for WebAssembly is built with), pthreads, JavaScript exceptions.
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
