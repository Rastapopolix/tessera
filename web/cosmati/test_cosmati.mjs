// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Theo Dainis
// Online Cosmati's two halves (build/cosmati/srv.wasm and gui.wasm, web/cosmati/build.sh) wired together as app.js
// and worklet.js wire them, without a browser: the core boots and says what the panel needs, a demo plays on 8 tracks,
// the panel draws the view, a click on a section button changes the page, SAVE gives a .tsp that OPEN reads back,
// MIDI gives a .mid, the browser's copy of the project goes out, and the core renders well ahead of real time.
// Run: node web/cosmati/test_cosmati.mjs [build/cosmati]
import fs from "fs";
import path from "path";
import { imports } from "./wasi.js";

const dir = process.argv[2] || "build/cosmati";
const load = (f) => {
  const module = new WebAssembly.Module(fs.readFileSync(path.join(dir, f)));
  let ex;
  ex = new WebAssembly.Instance(module, imports(module, () => ex.memory)).exports;
  if (ex._initialize) ex._initialize();
  return ex;
};
const srv = load("srv.wasm"), gui = load("gui.wasm");
let fail = 0;
const check = (what, ok) => { console.log(`cosmati: ${what.padEnd(66)} ${ok ? "ok" : "FAIL"}`); if (!ok) fail = 1; };

// wire.h's kinds used here
const W = { OPEN: 12, P_SETTING: 205, DEMO: 16, MIDI_CLIP: 20, R_VIEW: 100, R_TOAST: 106, R_STYLES: 107, R_INKS: 108,
  P_FILE: 200, P_STORE: 201, P_DEMOS: 206, P_MIDI_CLIP: 207 };
const split = (b) => {
  const out = [], dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  for (let at = 0; at + 4 <= b.length;) { const n = dv.getUint32(at, true); out.push(b.subarray(at + 4, at + 4 + n)); at += 4 + n; }
  return out;
};
const str = (m, at) => { const n = new DataView(m.buffer, m.byteOffset).getUint32(at, true); return [new TextDecoder().decode(m.subarray(at + 4, at + 4 + n)), at + 4 + n]; };
const bytesAt = (m, at) => { const n = new DataView(m.buffer, m.byteOffset).getUint32(at, true); return m.subarray(at + 4, at + 4 + n).slice(); };
const msg = (kind, payload = new Uint8Array(0)) => {
  const b = new Uint8Array(5 + payload.length);
  b[0] = kind;
  new DataView(b.buffer).setUint32(1, payload.length, true);
  b.set(payload, 5);
  return b;
};
const u32msg = (kind, v) => { const b = new Uint8Array(5); b[0] = kind; new DataView(b.buffer).setUint32(1, v, true); return b; };

const page = [];   // the TO_PAGE messages seen
const seen = new Set();
let stored = 0, tracks = 0;
const toSrv = (m) => { const p = srv.srv_inbox(m.length); new Uint8Array(srv.memory.buffer, p, m.length).set(m); srv.srv_take(m.length); };
const toGui = (m) => { const p = gui.gui_inbox(m.length); new Uint8Array(gui.memory.buffer, p, m.length).set(m); gui.gui_take(m.length); };
function pumpSrv() {
  const n = srv.srv_outbox_size(), b = new Uint8Array(srv.memory.buffer, srv.srv_outbox(), n).slice();
  srv.srv_outbox_clear();
  for (const m of split(b)) {
    seen.add(m[0]);
    if (m[0] === W.P_STORE && str(m, 1)[0] === "session") stored++;
    if (m[0] === 102) tracks = new DataView(m.buffer, m.byteOffset).getUint32(36, true);   // (R_STATE's tracks)
    if (m[0] >= 200) page.push(m.slice()); else toGui(m);
  }
}
function pumpGui() {
  const n = gui.gui_outbox_size(), b = new Uint8Array(gui.memory.buffer, gui.gui_outbox(), n).slice();
  gui.gui_outbox_clear();
  for (const m of split(b)) { if (m[0] >= 200) page.push(m.slice()); else toSrv(m); }
}
let peak = 0;
const run = (blocks) => {
  for (let k = 0; k < blocks; k++) {
    srv.srv_render(128);
    for (const a of [srv.srv_out_l(), srv.srv_out_r()])
      for (const v of new Float32Array(srv.memory.buffer, a, 128)) peak = Math.max(peak, Math.abs(v));
    if (k % 12 === 0) { pumpSrv(); pumpGui(); }
  }
  pumpSrv();
  pumpGui();
};
const S = 344;   // blocks of 128 a second

srv.srv_boot(1);
gui.gui_init();
pumpSrv();
pumpGui();
const wide = gui.gui_mode(-1) === 1 && gui.gui_panel_w() === 1500;
const fm1 = gui.gui_mode(0) === 0 && gui.gui_panel_w() === 1000;
pumpGui();
check("a first visit opens WIDE (1500 x 624), MODE gives FM-1", wide && fm1 && page.some((m) => m[0] === W.P_SETTING));
check("the core tells the panel its styles, inks and demos", seen.has(W.R_STYLES) && seen.has(W.R_INKS) && seen.has(W.P_DEMOS));
const demos = page.find((m) => m[0] === W.P_DEMOS);
const ndemos = demos ? new DataView(demos.buffer).getUint32(1, true) : 0;
check(`the demos are listed (${ndemos})`, ndemos >= 4);
run(S / 2);
check("silent with a new project", peak === 0);
check("the view reaches the panel", gui.gui_has_view() === 1);

toSrv(u32msg(W.DEMO, 0));
run(S * 2);
check("a demo plays", peak > 0.01);
check(`8 tracks (${tracks})`, tracks === 8);

const lit = () => {
  gui.gui_draw(100);
  const px = new Uint32Array(gui.memory.buffer, gui.gui_pixels(), gui.gui_out_w() * gui.gui_out_h());
  let n = 0, h = 0;
  for (let i = 0; i < px.length; i++) { if ((px[i] & 0xFFFFFF) > 0x202020) n++; h = (h * 31 + px[i]) >>> 0; }
  return [n, h];
};
const [n0, h0] = lit();
check("the panel draws (1000 x 624)", gui.gui_out_w() === 1000 && gui.gui_out_h() === 624 && n0 > 10000);
gui.gui_mouse(0, 770, 197, 0, 0);   // GEN, a section button
gui.gui_mouse(2, 770, 197, 0, 0);
pumpGui();
run(S / 4);
const [, h1] = lit();
check("a click on GEN changes the page", h1 !== h0);

page.length = 0;
gui.gui_mouse(0, 437, 605, 0, 0);   // SAVE under the keys
gui.gui_mouse(2, 437, 605, 0, 0);
pumpGui();
run(4);
const file = page.find((m) => m[0] === W.P_FILE);
let name = "", rec = null;
if (file) { let at; [name, at] = str(file, 1); rec = bytesAt(file, at); }
check(`SAVE gives a .tsp (${name})`, name.endsWith(".tsp") && rec && rec.length > 64 && String.fromCharCode(...rec.subarray(0, 4)) === "TSP1");
seen.clear();
if (rec) {
  const p = new Uint8Array(4 + rec.length);
  new DataView(p.buffer).setUint32(0, rec.length, true);
  p.set(rec, 4);
  const m = new Uint8Array(1 + p.length);
  m[0] = W.OPEN;
  m.set(p, 1);
  toSrv(m);
  pumpSrv();
}
check("OPEN reads it back", seen.has(W.R_TOAST));

page.length = 0;
toSrv(msg(W.MIDI_CLIP, new TextEncoder().encode("2026-12-10 120000")));
run(S);
toSrv(msg(W.MIDI_CLIP, new TextEncoder().encode("2026-12-10 120001")));
run(4);
const mid = page.find((m) => m[0] === W.P_FILE);
let midName = "", midBytes = null;
if (mid) { let at; [midName, at] = str(mid, 1); midBytes = bytesAt(mid, at); }
check(`MIDI gives a .mid (${midName})`, midName.endsWith(".mid") && midBytes && String.fromCharCode(...midBytes.subarray(0, 4)) === "MThd");

check(`the project goes to the browser's storage (${stored} times)`, stored > 0);

const t0 = performance.now();
for (let k = 0; k < S * 10; k++) srv.srv_bench_render(128);
const x = 10000 / (performance.now() - t0);
check(`renders ${x.toFixed(0)}x real time (at least 5x)`, x >= 5);
process.exit(fail);
