# shellcheck shell=bash disable=SC2154
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
#
# Sourced by box.sh in the root of the tree: Emscripten and the libraries, built once in $base/deps, and the
# environment of a build. Nothing is installed on the machine itself.
EMSDK_VERSION=4.0.7
VCPKG_COMMIT=84281172fbfc99aa9f24eb48f67009c6a777f228
deps=$base/deps
tools_stamp="$EMSDK_VERSION $VCPKG_COMMIT" stamp="$EMSDK_VERSION $VCPKG_COMMIT $(cat tools/wasm/triplets/*.cmake | sha256sum | cut -c1-16)"

export EMSDK_QUIET=1 VCPKG_ROOT=$deps/vcpkg CONSTRUE_WASM_DEPS=$deps/installed VCPKG_BINARY_SOURCES=clear VCPKG_MAX_CONCURRENCY=$JOBS

deps_env() {
  . "$deps/emsdk/emsdk_env.sh"
  export EMSCRIPTEN_ROOT=$EMSDK/upstream/emscripten
  local cm nj
  cm=$(find "$VCPKG_ROOT/downloads/tools" -path '*bin/cmake' -type f 2>/dev/null | head -1)
  nj=$(find "$VCPKG_ROOT/downloads/tools" -name ninja -type f 2>/dev/null | head -1)
  export PATH=${cm:+$(dirname "$cm"):}${nj:+$(dirname "$nj"):}$deps/bin:$PATH
}

deps_tools() (
  set -e
  for t in git python3 curl unzip tar xz make c++; do command -v $t >/dev/null || { echo "missing tool: $t"; exit 1; }; done
  rm -rf "$deps"; mkdir -p "$deps/bin"; cd "$deps"
  # vcpkg only checks that zip exists; it is used for the binary cache, which is off
  command -v zip >/dev/null || { printf '#!/bin/sh\necho "zip is not installed here" >&2\nexit 1\n' >bin/zip; chmod +x bin/zip; }
  export PATH=$deps/bin:$PATH
  if ! command -v pkg-config >/dev/null; then
    curl -fsSL https://distfiles.ariadne.space/pkgconf/pkgconf-2.3.0.tar.xz | tar -xJ
    (cd pkgconf-2.3.0 && ./configure --prefix="$deps/pkgconf" --disable-shared && make -j "$JOBS" && make install) >pkgconf.log 2>&1
    ln -s ../pkgconf/bin/pkgconf bin/pkg-config
  fi
  git clone -q https://github.com/emscripten-core/emsdk
  (cd emsdk && ./emsdk install $EMSDK_VERSION && ./emsdk activate $EMSDK_VERSION) >emsdk.log 2>&1
  git clone -q https://github.com/microsoft/vcpkg
  git -C vcpkg checkout -q $VCPKG_COMMIT
  ./vcpkg/bootstrap-vcpkg.sh -disableMetrics >bootstrap.log 2>&1
  echo "$tools_stamp" >tools-stamp
)

deps_build() (
  set -e
  echo "== libraries: built once, about 20 minutes"
  cd "$deps"; rm -rf installed stamp; mkdir -p manifest
  deps_env
  cat >manifest/vcpkg.json <<'J'
{"name":"construe-wasm-deps","version-string":"0","builtin-baseline":"e456309491fd875487bf02b8a0dca76c1b1b00cc","dependencies":["clipper2","eigen3","nlohmann-json",{"name":"opencascade","default-features":false}],"overrides":[{"name":"opencascade","version":"8.0.1"}]}
J
  (cd manifest && ../vcpkg/vcpkg install --triplet wasm32-construe-mt --overlay-triplets="$root/tools/wasm/triplets" --x-install-root="$deps/installed") >vcpkg.log 2>&1 ||
    { tail -30 vcpkg.log; exit 1; }
  rm -rf vcpkg/buildtrees
  echo "$stamp" >stamp
)

QT_VERSION=6.11.3
export CONSTRUE_QT_DIR=$deps/qt/$QT_VERSION/wasm_jspi CONSTRUE_QT_HOST_DIR=$deps/qt/$QT_VERSION/gcc_64

# Qt for WebAssembly and its tools for this machine. The published Qt cannot wait in exec(): this one is built with JSPI,
# which lets the browser suspend the program. JSPI needs the exceptions of WebAssembly in every library.
deps_qt() (
  [ -e "$CONSTRUE_QT_DIR.ready" ] && return
  set -e
  echo "== Qt: built once, about 10 minutes"
  mkdir -p "$deps/bin" "$deps/qt"
  [ -x "$deps/bin/uv" ] || curl -fsSL https://github.com/astral-sh/uv/releases/latest/download/uv-x86_64-unknown-linux-gnu.tar.gz | tar -xz -C "$deps/bin" --strip-components=1
  export UV_CACHE_DIR=$deps/uv-cache UV_PYTHON_INSTALL_DIR=$deps/uv-python
  [ -x "$CONSTRUE_QT_HOST_DIR/bin/qmake" ] ||
    "$deps/bin/uv" tool run --python 3.12 --from aqtinstall==3.3.0 aqt install-qt linux desktop $QT_VERSION linux_gcc_64 --archives qtbase icu -O "$deps/qt" >"$deps/qt.log" 2>&1
  local src=$deps/qt/src
  rm -rf "$src" "$CONSTRUE_QT_DIR"; mkdir -p "$src/build"
  curl -fsSL "https://download.qt.io/archive/qt/${QT_VERSION%.*}/$QT_VERSION/submodules/qtbase-everywhere-src-$QT_VERSION.tar.xz" | tar -xJ -C "$src" --strip-components=1
  cd "$src/build"
  { ../configure -qt-host-path "$CONSTRUE_QT_HOST_DIR" -platform wasm-emscripten -prefix "$CONSTRUE_QT_DIR" -release -static \
      -nomake tests -nomake examples -feature-thread -feature-wasm-exceptions -feature-wasm-jspi &&
    cmake --build . --parallel "$JOBS" && cmake --install .; } >"$deps/qt-build.log" 2>&1 || { tail -30 "$deps/qt-build.log"; exit 1; }
  rm -rf "$src"
  touch "$CONSTRUE_QT_DIR.ready"
)

if [ "$(cut -d' ' -f1,2 "$deps/tools-stamp" 2>/dev/null)" != "$tools_stamp" ]; then deps_tools || { echo "the tools are not ready"; return 1; }; fi
if [ "$(cat "$deps/stamp" 2>/dev/null)" != "$stamp" ]; then deps_build || { echo "the libraries are not ready"; return 1; }; fi
deps_env
python3 -I tools/wasm/patch_emscripten.py "$EMSCRIPTEN_ROOT" || return 1
