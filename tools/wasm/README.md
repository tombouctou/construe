# construe for WebAssembly

Work in progress in this fork: the geometry kernel, the console programs and the first version of the page.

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

## The page

`tools/wasm/remote/verify.sh --step app` builds it quickly, `--step page` optimised for publishing. Here, with Qt
6.11.3 `wasm_multithread` in `CONSTRUE_QT_DIR` and a Qt of the same version for this machine in `CONSTRUE_QT_HOST_DIR`:

```
cmake --preset wasm-app
cmake --build --preset wasm --target construe
python3 tools/wasm/serve.py
```

The site must send the two headers of `serve.py`, otherwise the browser gives the page no threads.

- The 3D view is a `QRhiWidget` in the browser (`src/app_view/gl_widget.h`).
- There are no other processes: no restart after a fault of the kernel. Agents connect through a bridge, see below.
- `exec()` of menus and dialogs does not work yet.

A page has a fixed number of threads (32), made before the program starts. While it waits for a long operation it handles
no events, so a thread that is missing then never comes: `tools/wasm/page_pre.js` limits the number of cores the
libraries see, and the third fix of `patch_emscripten.py` returns finished threads at once.

## Agents

A page cannot listen for connections, so an MCP client reaches it through a small program, `tools/wasm/bridge`:

    Claude Code <- stdio -> construe-bridge (Node) <- WebSocket, 127.0.0.1:47610-47617 -> the page

File > Agents > Connect to Claude Code shows the command that runs it: `npx` takes `construe-bridge-1.tgz` from the folder
of the page, so the archive must be published next to it (`verify.sh --step app` and `--step page` make it). The bridge
lets in only a page of the site named in `--origin`, and the page takes commands only from a program that knows its
`--key`. The key is made in the browser and stays there and in the settings of the client.
