// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// The libraries start as many threads as there are cores, several of them at once. The page has a fixed number of
// threads ready (construe_wasm_page) and stops for good when it waits for one more, so the number of cores is limited.
(() => {
  const cores = Math.min(navigator.hardwareConcurrency || 4, 8);
  Object.defineProperty(navigator, 'hardwareConcurrency', { value: cores, configurable: true });
})();

// The folder of the program's data (settings of windows, recovery copies, versions) is kept in IndexedDB. One tab writes
// it: two would delete each other's files. Another tab opened meanwhile reads the data, and its own is lost with it.
if (typeof document !== 'undefined') {
  Module.preRun = [].concat(Module.preRun || [], () => {
    const DIR = '/home/web_user/.local/share', EVERY_MS = 3000;
    addRunDependency('construe-data');
    const start = owner => {
      FS.mkdirTree(DIR);
      FS.mount(IDBFS, {}, DIR);
      FS.syncfs(true, error => {
        if (error) console.warn('construe: the data of the last visit is not available', error);
        if (owner && !error) {
          let busy = false;
          const save = () => {
            if (busy) return;
            busy = true;
            FS.syncfs(false, e => { busy = false; if (e) console.warn('construe: the data is not saved', e); });
          };
          setInterval(save, EVERY_MS);
          document.addEventListener('visibilitychange', () => { if (document.hidden) save(); });
        } else if (!error) {
          // The recovery copies belong to the tab that is still open.
          const clean = dir => {
            for (const name of FS.readdir(dir)) {
              if (name === '.' || name === '..') continue;
              const path = dir + '/' + name;
              if (FS.isDir(FS.stat(path).mode)) clean(path);
              else if (name.startsWith('recovery-')) FS.unlink(path);
            }
          };
          clean(DIR);
        }
        removeRunDependency('construe-data');
      });
    };
    if (!navigator.locks) start(true);
    // The lock is held until the tab is closed.
    // After a reload the page before this one may still hold it for a moment, so it is waited for.
    else {
      let owner = false;
      navigator.locks.request('construe-data', { signal: AbortSignal.timeout(2000) }, () => { owner = true; start(true); return new Promise(() => {}); })
        .catch(() => { if (!owner) start(false); });
    }
  });
}
