#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.
"""Serve the built page on this machine: serve.py [folder] [port], by default build/wasm/bin and 8123.

A page may share memory between threads only when it is isolated from other sites, hence the two headers.
"""
import functools
import http.server
import sys


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()


folder = sys.argv[1] if len(sys.argv) > 1 else "build/wasm/bin"
port = int(sys.argv[2]) if len(sys.argv) > 2 else 8123
print(f"http://127.0.0.1:{port}/construe.html")
http.server.ThreadingHTTPServer(("127.0.0.1", port), functools.partial(Handler, directory=folder)).serve_forever()
