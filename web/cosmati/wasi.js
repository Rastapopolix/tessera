// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Theo Dainis
// The few system calls srv.wasm and gui.wasm ask for (Emscripten's STANDALONE_WASM: WASI's names), answered here for
// the page and the AudioWorklet alike: the clock, text out to the console, the rest nothing. Any import not known gets
// a function that answers 0, so a module built with a newer Emscripten still starts.
export function imports(module, mem, clock = () => (globalThis.performance ? performance.now() : Date.now())) {
  const line = { 1: "", 2: "" };
  const known = {
    clock_time_get(id, precision, out) {
      const ns = BigInt(Math.round(clock() * 1e6));
      new DataView(mem().buffer).setBigUint64(out, ns, true);
      return 0;
    },
    fd_write(fd, iovs, n, nwritten) {
      const dv = new DataView(mem().buffer);
      let total = 0;
      for (let i = 0; i < n; i++) {
        const p = dv.getUint32(iovs + 8 * i, true), len = dv.getUint32(iovs + 8 * i + 4, true);
        const bytes = new Uint8Array(mem().buffer, p, len);
        for (const b of bytes) {
          if (b === 10) { (fd === 2 ? console.warn : console.log)("cosmati: " + line[fd]); line[fd] = ""; }
          else line[fd] = (line[fd] || "") + String.fromCharCode(b);
        }
        total += len;
      }
      dv.setUint32(nwritten, total, true);
      return 0;
    },
    random_get(p, n) {
      const b = new Uint8Array(mem().buffer, p, n);
      for (let i = 0; i < n; i++) b[i] = (Math.random() * 256) | 0;
      return 0;
    },
    proc_exit(code) { throw new Error("cosmati: exit " + code); },
  };
  const out = {};
  for (const imp of WebAssembly.Module.imports(module)) {
    if (imp.kind !== "function") continue;
    (out[imp.module] ||= {})[imp.name] = known[imp.name] || (() => 0);
  }
  return out;
}
