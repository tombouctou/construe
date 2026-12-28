// SPDX-License-Identifier: AGPL-3.0-only
// node wasi_run.mjs <program.wasm> [arguments]: run a WASI program that sees the whole file system. Times go to stderr.
import { readFileSync } from 'node:fs';
import { WASI } from 'node:wasi';
const t0 = performance.now(), wasi = new WASI({ version: 'preview1', args: process.argv.slice(2), env: { TMPDIR: '/tmp', PWD: '/' }, preopens: { '/': '/' }, returnOnExit: true });
const m = await WebAssembly.compile(readFileSync(process.argv[2])), t1 = performance.now();
const i = await WebAssembly.instantiate(m, wasi.getImportObject()), t2 = performance.now();
let rc = 1;
try { rc = wasi.start(i); } catch (e) { console.error(String(e.stack).split('\n').slice(0, 25).join('\n')); }
const mem = i.exports.memory.buffer.byteLength / 2 ** 20;
console.error(`rc ${rc} compile ${(t1 - t0).toFixed(0)} ms, instantiate ${(t2 - t1).toFixed(0)} ms, run ${(performance.now() - t2).toFixed(0)} ms, memory ${mem.toFixed(0)} MiB`);
process.exitCode = rc;
