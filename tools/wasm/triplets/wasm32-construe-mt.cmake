# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.

set(VCPKG_ENV_PASSTHROUGH_UNTRACKED EMSCRIPTEN_ROOT EMSDK PATH)
set(VCPKG_TARGET_ARCHITECTURE wasm32)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Emscripten)
set(VCPKG_BUILD_TYPE release)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${VCPKG_ROOT_DIR}/scripts/toolchains/emscripten.cmake")
# OpenCASCADE turns signals of the processor into exceptions with setjmp() in every try block. A page has no such signals,
# and the compiler makes invalid code of setjmp() together with the exceptions of WebAssembly.
set(VCPKG_C_FLAGS "-fwasm-exceptions -ffp-contract=off -pthread")
set(VCPKG_CXX_FLAGS "-UOCC_CONVERT_SIGNALS -fwasm-exceptions -ffp-contract=off -pthread")
