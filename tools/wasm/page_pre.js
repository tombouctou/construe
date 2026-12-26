// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// The libraries start as many threads as there are cores, several of them at once. The page has a fixed number of
// threads ready (construe_wasm_page) and stops for good when it waits for one more, so the number of cores is limited.
(() => {
  const cores = Math.min(navigator.hardwareConcurrency || 4, 8);
  Object.defineProperty(navigator, 'hardwareConcurrency', { value: cores, configurable: true });
})();
