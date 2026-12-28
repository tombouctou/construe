// SPDX-License-Identifier: AGPL-3.0-only
// node libm.mjs <a.wasm> <b.wasm>: median of 7 runs of a million calls, in ms, and the relative difference of the sums.
import { readFileSync } from 'node:fs';
import { WASI } from 'node:wasi';
const load = async (f) => {
  const wasi = new WASI({ version: 'preview1' });
  const m = await WebAssembly.compile(readFileSync(f)), imp = { ...wasi.getImportObject() };
  for (const i of WebAssembly.Module.imports(m)) { imp[i.module] ??= {}; imp[i.module][i.name] ??= () => 0; }
  const i = await WebAssembly.instantiate(m, imp);
  if (i.exports._initialize) wasi.initialize(i);
  return i.exports;
};
const [a, b] = [await load(process.argv[2]), await load(process.argv[3])], pick = (e, n) => e['bench_' + n] ?? e['_bench_' + n];
for (const n of ['log', 'exp', 'sin', 'cos', 'tan', 'atan2', 'pow', 'sqrt', 'acos', 'hypot', 'nothing']) {
  const row = [a, b].map((e) => {
    const f = pick(e, n), t = []; let v; f(1000000, 0.5);
    for (let i = 0; i < 7; i++) { const s = performance.now(); v = f(1000000, 0.5); t.push(performance.now() - s); }
    return [t.sort((x, y) => x - y)[3], v];
  });
  console.log(n.padEnd(8), row.map((r) => r[0].toFixed(2).padStart(9)).join(''), (row[0][0] / row[1][0]).toFixed(1).padStart(7) + 'x', Math.abs(row[0][1] / row[1][1] - 1).toExponential(1));
}
