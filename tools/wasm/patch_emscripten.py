#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
"""Three fixes for hangs of threaded programs in Emscripten 4.0.7 (the version Qt 6 is built with).

    patch_emscripten.py <emsdk>/upstream/emscripten

1. system/lib/pthread/proxying.c: a call proxied to the main thread was finished by unlocking its mutex and only then
   signalling its condition variable. Both live on the stack of the calling thread, which may have returned by then, so
   the main thread could take a lock in someone else's memory: it spun forever, or crashed.
   Upstream: https://github.com/emscripten-core/emscripten/pull/26582 (5.0.5).
2. src/lib/libpthread.js: an exited thread left an Atomics.waitAsync waiter on its freed memory, where it could take the
   wake-up meant for a lock allocated there later. Upstream: pull request 27501 (6.0.7).
3. src/lib/libpthread.js: the worker of a thread joined by another thread went back to the pool through a message, which
   the page reads only between its events. While the page waited in a long operation, every short thread took a worker
   for good; with none left the next pthread_create() waited for the page and the page for the operation. Now it goes
   through the queue of proxied calls, which the page also reads while it waits. (Not from upstream.)

The libraries already built from the old source are removed from the cache; emcc builds them again when it needs them.
Running the script again changes nothing.
"""
import pathlib
import sys

UNLOCK = "    pthread_mutex_unlock(&ctx->sync.mutex);\n"
SIGNAL = "    pthread_cond_signal(&ctx->sync.cond);\n"
FREE = "      __emscripten_thread_free_data(pthread_ptr);\n"
NOTIFY = "      Atomics.notify(HEAP32, {{{ getHeapOffset('pthread_ptr', 'i32') }}});\n"
CLEANUP = "    else postMessage({ cmd: 'cleanupThread', thread });\n  },\n"
# A detached thread cleans up after itself and has no pthread_self() any more: it cannot make a proxied call.
CLEANUP_NOW = """    else if (_pthread_self()) __emscripten_thread_cleanup_on_main(thread);
    else postMessage({ cmd: 'cleanupThread', thread });
  },
  _emscripten_thread_cleanup_on_main__proxy: 'async',
  _emscripten_thread_cleanup_on_main__sig: 'vp',
  _emscripten_thread_cleanup_on_main__deps: ['$cleanupThread'],
  _emscripten_thread_cleanup_on_main: (thread) => cleanupThread(thread),
"""
CLEANUP_DEPS = "  _emscripten_thread_cleanup: (thread) => {\n"
CLEANUP_DEPS_NEW = "  _emscripten_thread_cleanup__deps: ['_emscripten_thread_cleanup_on_main', 'pthread_self'],\n" + CLEANUP_DEPS

PATCHES = [
    ("system/lib/pthread/proxying.c", UNLOCK + SIGNAL, SIGNAL + UNLOCK, 2),
    ("src/lib/libpthread.js", FREE, NOTIFY + FREE, 1),
    ("src/lib/libpthread.js", CLEANUP, CLEANUP_NOW, 1),
    ("src/lib/libpthread.js", CLEANUP_DEPS, CLEANUP_DEPS_NEW, 1),
]


def main() -> int:
    root = pathlib.Path(sys.argv[1])
    changed = []
    for name, old, new, count in PATCHES:
        path = root / name
        text = path.read_text()
        if text.count(new) == count:
            continue
        if text.count(old) != count:
            print(f"{path}: unexpected contents, is this Emscripten 4.0.7?", file=sys.stderr)
            return 1
        path.write_text(text.replace(old, new))
        changed.append(name)
    if changed:
        for lib in (root / "cache/sysroot/lib").rglob("libc-*mt*.a"):
            lib.unlink()
    print("patched: " + (", ".join(changed) or "nothing to do"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
