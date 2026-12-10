// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Theo Dainis
// Online Cosmati's page: gui.wasm (the plugin's window, gui_web.cpp) on this thread, drawing into the canvas;
// srv.wasm (the core, srv_web.cpp) in an AudioWorklet (worklet.js). They talk in wire.h's messages, carried here as
// they are; the few meant for the page (TO_PAGE and up: a file to save, the browser's storage, MIDI out, a picker)
// are read here. Projects open and save through the browser's file pickers; slots A..D, the last project and the
// window's settings stay in the browser (IndexedDB, localStorage); MIDI in and out through Web MIDI.
import { imports } from "./wasi.js";

const W = {   // wire.h
  INPUT: 1, OPEN: 12, DEMO: 16, NEW: 17, SESSION_LOAD: 18, SLOTS_LOAD: 19, MIDI_CLIP: 20, GROUND: 21, FM1_IN: 22,
  R_VIEW: 100, TO_PAGE: 200, P_FILE: 200, P_STORE: 201, P_MIDI: 202, P_PICK_OPEN: 203, P_URL: 204, P_SETTING: 205,
  P_DEMOS: 206, P_MIDI_CLIP: 207, P_FM1: 208,
};

const $ = (id) => document.getElementById(id);
const canvas = $("panel"), ctx = canvas.getContext("2d");
const status = (t) => { $("status").textContent = t; };

// ---- little-endian bytes, as wire.h writes them
const enc = new TextEncoder(), dec = new TextDecoder();
class Rd {
  constructor(b) { this.b = b; this.dv = new DataView(b.buffer, b.byteOffset, b.byteLength); this.at = 1; }
  u32() { const v = this.dv.getUint32(this.at, true); this.at += 4; return v; }
  bytes() { const n = this.u32(), v = this.b.subarray(this.at, this.at + n); this.at += n; return v; }
  str() { return dec.decode(this.bytes()); }
}
function msg(kind, ...parts) {   // a message: kind, then each part (a number: u32; bytes / a string: u32 length + them)
  const chunks = [Uint8Array.of(kind)];
  for (const p of parts) {
    if (typeof p === "number") { const b = new Uint8Array(4); new DataView(b.buffer).setUint32(0, p >>> 0, true); chunks.push(b); }
    else { const v = typeof p === "string" ? enc.encode(p) : p; chunks.push(msg.len(v.length), v); }
  }
  const out = new Uint8Array(chunks.reduce((n, c) => n + c.length, 0));
  let at = 0;
  for (const c of chunks) { out.set(c, at); at += c.length; }
  return out;
}
msg.len = (n) => { const b = new Uint8Array(4); new DataView(b.buffer).setUint32(0, n, true); return b; };
function* split(bytes) {   // an outbox: u32 length, then the message, again
  const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  for (let at = 0; at + 4 <= bytes.length;) {
    const n = dv.getUint32(at, true);
    yield bytes.subarray(at + 4, at + 4 + n);
    at += 4 + n;
  }
}

// ---- the browser's storage: IndexedDB for projects (slots, the last one), localStorage for the window's settings
const SETTING = "cosmati:";
const db = new Promise((ok) => {
  if (!globalThis.indexedDB) return ok(null);
  const r = indexedDB.open("cosmati", 1);
  r.onupgradeneeded = () => r.result.createObjectStore("kv");
  r.onsuccess = () => ok(r.result);
  r.onerror = () => ok(null);
});
async function kvGet(key) {
  const d = await db;
  if (!d) return null;
  return new Promise((ok) => {
    const r = d.transaction("kv").objectStore("kv").get(key);
    r.onsuccess = () => ok(r.result || null);
    r.onerror = () => ok(null);
  });
}
async function kvPut(key, value) {
  const d = await db;
  if (d) d.transaction("kv", "readwrite").objectStore("kv").put(value, key);
}

// ---- the two halves
let gui = null, node = null, ac = null, toWorklet = [];
function guiPut(bytes) {
  const p = gui.gui_inbox(bytes.length);
  new Uint8Array(gui.memory.buffer, p, bytes.length).set(bytes);
}
function fromCore(bytes) {   // the worklet's messages
  for (const m of split(bytes)) {
    if (m[0] >= W.TO_PAGE) page(m);
    else if (gui) { guiPut(m); gui.gui_take(m.length); }
  }
}
function guiFlush() {   // the panel's messages: to the core, or for the page
  const n = gui.gui_outbox_size();
  if (!n) return;
  const bytes = new Uint8Array(gui.memory.buffer, gui.gui_outbox(), n).slice();
  gui.gui_outbox_clear();
  for (const m of split(bytes)) {
    if (m[0] >= W.TO_PAGE) page(m);
    else toWorklet.push(m.slice().buffer);
  }
  sendWorklet();
}
function sendWorklet() {
  if (!node || !toWorklet.length) return;
  const list = toWorklet;
  toWorklet = [];
  node.port.postMessage({ type: "msgs", list }, list);
}
function toCore(bytes) { toWorklet.push(bytes.buffer); sendWorklet(); }

// what the page does itself
async function page(m) {
  const r = new Rd(m);
  switch (m[0]) {
    case W.P_FILE: saveFile(r.str(), r.bytes().slice()); break;
    case W.P_STORE: kvPut(r.str(), r.bytes().slice()); break;
    case W.P_MIDI: midiOut(r, (m.length - 1) / 4); break;
    case W.P_PICK_OPEN: $("file").click(); break;
    case W.P_URL: window.open(r.str(), "_blank", "noopener"); break;
    case W.P_SETTING: {
      const name = r.str(), v = r.str();
      try { localStorage.setItem(SETTING + name, v); } catch (e) { /* (private mode: not kept) */ }
      break;
    }
    case W.P_FM1: if (r.u32()) fm1On(); else fm1Off(); break;
    case W.P_MIDI_CLIP: {   // (the clip's name: the project's and the time here)
      const d = new Date(), z = (n) => String(n).padStart(2, "0");
      toCore(msg(W.MIDI_CLIP, `${d.getFullYear()}-${z(d.getMonth() + 1)}-${z(d.getDate())} ${z(d.getHours())}${z(d.getMinutes())}${z(d.getSeconds())}`));
      break;
    }
    case W.P_DEMOS: {
      const sel = $("demo"), n = r.u32();
      sel.length = 1;
      for (let i = 0; i < n; i++) {
        const name = r.str(), about = r.str(), o = new Option(name, i);
        o.title = about;
        sel.add(o);
      }
      break;
    }
  }
}

async function saveFile(name, bytes) {
  const mid = name.toLowerCase().endsWith(".mid");
  const blob = new Blob([bytes], { type: mid ? "audio/midi" : "application/octet-stream" });
  if (window.showSaveFilePicker) {
    try {
      const h = await showSaveFilePicker({ suggestedName: name, types: [mid ? { description: "MIDI clip", accept: { "audio/midi": [".mid"] } }
        : { description: "Tessera project", accept: { "application/octet-stream": [".tsp"] } }] });
      const w = await h.createWritable();
      await w.write(blob);
      await w.close();
      return;
    } catch (e) {
      if (e && e.name === "AbortError") return;   // (cancelled)
    }
  }
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}
$("file").addEventListener("change", async (e) => {
  const f = e.target.files[0];
  e.target.value = "";
  if (!f) return;
  if (f.size > 4 << 20) return status("That file is too large for a project.");
  toCore(msg(W.OPEN, new Uint8Array(await f.arrayBuffer())));
});
$("demo").addEventListener("change", (e) => {
  if (e.target.value !== "") toCore(msg(W.DEMO, +e.target.value));
  e.target.selectedIndex = 0;
  canvas.focus();
});

// ---- Web MIDI: every input in; the tracks' notes out to the port picked
let midi = null, midiOutPort = null;
async function midiStart() {
  if (!navigator.requestMIDIAccess || midi) return;
  try {
    midi = await navigator.requestMIDIAccess();
  } catch (e) {
    status("MIDI: the browser did not allow it.");
    return;
  }
  const list = () => {
    for (const i of midi.inputs.values()) i.onmidimessage = midiIn;
    const sel = $("midiout"), was = sel.value;
    sel.length = 1;
    for (const o of midi.outputs.values()) sel.add(new Option(o.name, o.id));
    let want = was;
    try { want = was || localStorage.getItem(SETTING + "midi_out") || ""; } catch (e) { /* */ }
    sel.value = [...sel.options].some((o) => o.value === want) ? want : "";
    midiOutPort = sel.value ? midi.outputs.get(sel.value) : null;
    $("midiin").textContent = `MIDI IN ${midi.inputs.size}`;
  };
  midi.onstatechange = list;
  list();
  try { localStorage.setItem(SETTING + "midi", "1"); } catch (e) { /* */ }
  $("midiout").hidden = false;
}
function midiIn(e) {
  const d = e.data;
  if (fm1Want && RE_FM1_PORT.test(e.target.name || "")) return;   // (an FM-1 on USB: its link's, not a keyboard's)
  if (!node || !d.length || d[0] >= 0xF0) return;   // (channel messages; the clock is the page's own)
  node.port.postMessage({ type: "midi", data: [d[0], d[1] ?? 0, d[2] ?? 0] });
}
function midiOut(r, n) {
  if (!midiOutPort) return;
  for (let i = 0; i < n; i++) {
    const p = r.u32(), st = (p >>> 8) & 0xFF;
    if (st < 0x80 || st >= 0xF0) continue;   // (the tracks' notes and controllers)
    const len = (st & 0xE0) === 0xC0 ? 2 : 3;
    midiOutPort.send(len === 2 ? [st, (p >>> 16) & 127] : [st, (p >>> 16) & 127, (p >>> 24) & 127]);
  }
}

// ---- an FM-1 on USB plays Cosmati (FM-1 USB in TESSERA's menu), as it plays the web simulator (web/sim/index.html) and
// the plugin (platform/plugin/fm1_link.h): its port found by name, asked with PANEL (editor SysEx 75,
// web/EDITOR_PROTOCOL.md) every second; while it answers, its buttons (CC 80..93), keys (notes 0..26), knobs (CC 20..26,
// sign bit) and MASTER (CC 27) on channel 16 go to the core (FM1_IN). Tessera 3.5.1 or later on the FM-1; its menu's
// SIM CONTROL makes it play only this. Needs Web MIDI with SysEx (Chrome, Edge, Firefox; not Safari)
const FM1_PANEL = 75, RE_FM1_PORT = /tessera|melodee|felucca|(^|[^a-z0-9])fm-?1($|[^a-z0-9])/i;
const FM1 = { OFF: 0, LOOKING: 1, DENIED: 2, OLD: 3, LIVE: 4 };
let fm1Want = false, fm1Access = null, fm1Timer = 0, fm1Port = null, fm1Asked = 0;
const fm1 = { buttons: 0, keys: 0, enc: new Int32Array(7), master: -1 };
const fm1Say = (st) => { if (gui) gui.gui_fm1(st); };
const fm1Ports = (m) => [...m.values()].filter((p) => p.state !== "disconnected" && RE_FM1_PORT.test(p.name || ""));
function fm1Send() {
  const b = new Uint8Array(1 + 4 * 10), dv = new DataView(b.buffer);
  b[0] = W.FM1_IN;
  dv.setUint32(1, fm1.buttons >>> 0, true);
  dv.setUint32(5, fm1.keys >>> 0, true);
  for (let r = 0; r < 7; r++) dv.setInt32(9 + 4 * r, fm1.enc[r], true);
  dv.setInt32(37, fm1.master, true);
  fm1.enc.fill(0);
  fm1.master = -1;
  toCore(b);
}
function fm1Release() { if (fm1.buttons || fm1.keys) { fm1.buttons = fm1.keys = 0; fm1Send(); } }
function fm1Message(input, d) {
  if (d[0] === 0xF0) {   // PANEL's answer: F0 7D 46 4C 4B 01 F7
    if (d.length >= 7 && d[1] === 0x7D && d[2] === 0x46 && d[3] === 0x4C && d[4] === FM1_PANEL && d[5] === 1) {
      if (!fm1Port) { fm1Release(); fm1Port = input; }
      if (input !== fm1Port) return;   // (a second copy of the same FM-1, or another one)
      fm1Asked = 0;
      fm1Say(FM1.LIVE);
    }
    return;
  }
  if (input !== fm1Port || d.length < 3 || (d[0] & 15) !== 15) return;
  const type = d[0] & 0xF0, a = d[1], v = d[2];
  if (type === 0xB0 && a >= 80 && a < 94) fm1.buttons = v ? fm1.buttons | 1 << (a - 80) : fm1.buttons & ~(1 << (a - 80));
  else if (type === 0xB0 && a === 27) fm1.master = Math.round((v * 1023 + 63) / 127);
  else if (type === 0xB0 && a >= 20 && a < 27) fm1.enc[a - 20] += v < 64 ? v : 64 - v;
  else if ((type === 0x90 || type === 0x80) && a < 27) fm1.keys = type === 0x90 && v ? fm1.keys | 1 << a : fm1.keys & ~(1 << a);
  else return;
  fm1Send();
}
function fm1Tick() {   // every second: ask each FM-1 port
  if (!fm1Access) return;
  const outs = fm1Ports(fm1Access.outputs);
  if (fm1Port && (fm1Port.state === "disconnected" || ++fm1Asked > 3)) { fm1Port = null; fm1Release(); }
  if (!fm1Port) fm1Say(outs.length && fm1Asked > 3 ? FM1.OLD : FM1.LOOKING);
  if (!fm1Port && outs.length) fm1Asked++;
  for (const o of outs) try { o.send([0xF0, 0x7D, 0x46, 0x4C, FM1_PANEL, 1, 0xF7]); } catch (e) { /* */ }
}
function fm1Bind() {
  for (const input of fm1Ports(fm1Access.inputs))
    if (!input.fm1Bound) { input.fm1Bound = true; input.addEventListener("midimessage", (e) => { if (fm1Access) fm1Message(input, e.data); }); }
}
async function fm1On() {   // (the menu's FM-1 USB keeps the setting: P_SETTING "fm1")
  fm1Want = true;
  if (fm1Access) return;
  fm1Say(FM1.LOOKING);
  if (!navigator.requestMIDIAccess) { fm1Say(FM1.DENIED); return; }
  try {
    const access = await navigator.requestMIDIAccess({ sysex: true });
    if (!fm1Want || fm1Access) return;
    fm1Access = access;
    access.addEventListener("statechange", fm1Bind);
    fm1Bind();
    fm1Asked = 0;
    fm1Tick();
    fm1Timer = setInterval(fm1Tick, 1000);
  } catch (e) {
    fm1Say(FM1.DENIED);   // (no permission, or a browser without SysEx)
  }
}
function fm1Off() {
  fm1Want = false;
  clearInterval(fm1Timer);
  if (fm1Access) for (const o of fm1Ports(fm1Access.outputs)) try { o.send([0xF0, 0x7D, 0x46, 0x4C, FM1_PANEL, 0, 0xF7]); } catch (e) { /* */ }
  fm1Access = null;
  fm1Port = null;
  fm1Release();
  fm1Say(FM1.OFF);
}
window.addEventListener("pagehide", () => { if (fm1Access) fm1Off(); });

$("midiin").addEventListener("click", midiStart);
$("midiout").addEventListener("change", (e) => {
  midiOutPort = e.target.value && midi ? midi.outputs.get(e.target.value) : null;
  try { localStorage.setItem(SETTING + "midi_out", e.target.value); } catch (err) { /* */ }
});

// ---- the canvas: the panel fitted to the window, drawn at the plugin's own sizes (75..200 %: Panel::scale, the screens
// at whole dots) as near the device's pixels as it goes; past 200 % the browser stretches the rest
let pct = 100;
function fit() {
  if (!gui) return;
  const pw = gui.gui_panel_w(), ph = gui.gui_panel_h(), dpr = window.devicePixelRatio || 1;
  const bar = $("bar").offsetHeight, aw = window.innerWidth, ah = window.innerHeight - bar;
  const css = Math.min(aw / pw, ah / ph);
  pct = Math.max(50, Math.min(200, Math.floor(css * dpr * 100)));   // (gui_draw: 50 % at least)
  const k = css * dpr > 2 ? css : pct / 100 / dpr;   // (CSS pixels a panel pixel: one canvas pixel a device pixel
  canvas.style.width = `${Math.floor(pw * pct / 100) / (pct / 100) * k}px`;   // up to 200 %; under 75 % the page
  canvas.style.height = `${Math.floor(ph * pct / 100) / (pct / 100) * k}px`;  // scrolls)
}
window.addEventListener("resize", fit);

// MODE in the bar, as in TESSERA's menu (the mark, top left): FM-1, WIDE or TALL
function showMode() { if (gui) $("mode").value = String(gui.gui_mode(-1)); }
$("mode").addEventListener("change", (e) => {
  if (!gui) return;
  gui.gui_mode(Number(e.target.value));
  guiFlush();
  fit();
  showMode();
  e.target.blur();
  canvas.focus();
});

let lastDraw = 0, lastW = 0, lastH = 0;
function frame(t) {
  requestAnimationFrame(frame);
  if (!gui || t - lastDraw < 30) return;   // (~30 a second, as the plugin's window)
  lastDraw = t;
  const pw = gui.gui_panel_w();
  gui.gui_draw(pct);
  if (gui.gui_panel_w() !== pw) { fit(); showMode(); }   // (MODE changed: FM-1, WIDE, TALL; KEYBED: the output's size)
  const w = gui.gui_out_w(), h = gui.gui_out_h();
  if (w !== lastW || h !== lastH) { canvas.width = lastW = w; canvas.height = lastH = h; fit(); }
  const px = new Uint8ClampedArray(gui.memory.buffer, gui.gui_pixels(), w * h * 4);
  ctx.putImageData(new ImageData(px, w, h), 0, 0);
  guiFlush();
}

// ---- the mouse (pointer events: a pen and a finger as the mouse)
function at(e) {
  const r = canvas.getBoundingClientRect();
  return [Math.round((e.clientX - r.left) * canvas.width / r.width), Math.round((e.clientY - r.top) * canvas.height / r.height)];
}
const mods = (e) => (e.ctrlKey || e.metaKey ? 1 : 0) | (e.shiftKey ? 2 : 0) | (e.altKey ? 4 : 0);
function mouse(what, e, n = 0) {
  if (!gui) return;
  const [x, y] = at(e);
  gui.gui_mouse(what, x, y, n, mods(e));
  guiFlush();
}
// a touch screen has no right button: RIGHT CLICK in the bar makes the next tap one (a menu, a help card, a button
// held for a two-handed combo); one finger is the mouse, a second one is left alone
let rightNext = false, rightHeld = false;   // (rightHeld: the right button (or the tap after RIGHT CLICK) down)
const rightBtn = $("right");
rightBtn.hidden = !matchMedia("(pointer: coarse)").matches;
rightBtn.addEventListener("click", () => { rightNext = !rightNext; rightBtn.classList.toggle("on", rightNext); });
canvas.addEventListener("pointerdown", (e) => {
  canvas.focus();
  e.preventDefault();
  if (!e.isPrimary) return;
  if (rightNext && e.button === 0) {
    rightNext = false;
    rightBtn.classList.remove("on");
    canvas.setPointerCapture(e.pointerId);
    rightHeld = true;
    mouse(5, e);
    return;
  }
  if (e.button === 0) { canvas.setPointerCapture(e.pointerId); mouse(0, e); }
  else if (e.button === 2) { canvas.setPointerCapture(e.pointerId); rightHeld = true; mouse(5, e); }
  else if (e.button === 3 || e.button === 4) mouse(e.button === 4 ? 7 : 6, e, 1);
});
canvas.addEventListener("pointermove", (e) => { if (e.isPrimary) mouse(1, e); });
canvas.addEventListener("pointerup", (e) => {
  if (!e.isPrimary) return;
  if (rightHeld && (e.button === 2 || e.button === 0)) { rightHeld = false; mouse(8, e); return; }   // (a right-drag's end)
  if (e.button === 0 && canvas.hasPointerCapture(e.pointerId)) mouse(2, e);
  else if (e.button === 3 || e.button === 4) mouse(e.button === 4 ? 7 : 6, e, 0);
});
canvas.addEventListener("pointercancel", (e) => { if (e.isPrimary) { rightHeld = false; mouse(2, e); } });
canvas.addEventListener("contextmenu", (e) => e.preventDefault());
let wheelY = 0, wheelX = 0;
canvas.addEventListener("wheel", (e) => {
  e.preventDefault();
  const k = e.deltaMode === 1 ? 33 : e.deltaMode === 2 ? 400 : 1;   // (lines, pages: as pixels)
  wheelY += e.deltaY * k, wheelX += e.deltaX * k;
  const ny = Math.trunc(wheelY / 50), nx = Math.trunc(wheelX / 50);   // (a notch: 50 px of a trackpad's swipe)
  if (ny) { wheelY -= ny * 50; mouse(3, e, -ny); }
  if (nx) { wheelX -= nx * 50; mouse(4, e, nx); }
}, { passive: false });

// ---- the computer keyboard, by where a key is (KeyboardEvent.code -> the PC scan code the plugin's panel takes)
const SCAN = { Escape: 0x01, Minus: 0x0C, Equal: 0x0D, Backspace: 0x0E, Tab: 0x0F, BracketLeft: 0x1A, BracketRight: 0x1B,
  Enter: 0x1C, Semicolon: 0x27, Quote: 0x28, Backquote: 0x29, ShiftLeft: 0x2A, Backslash: 0x2B, Comma: 0x33,
  Period: 0x34, Slash: 0x35, ShiftRight: 0x36, Space: 0x39, F1: 0x3B, F2: 0x3C, F3: 0x3D, F4: 0x3E, F5: 0x3F, F6: 0x40,
  F7: 0x41, F8: 0x42, F9: 0x43, F10: 0x44, F11: 0x57, F12: 0x58, NumpadEnter: 0x1C,
  ArrowUp: 0x148, PageUp: 0x149, ArrowLeft: 0x14B, ArrowRight: 0x14D, ArrowDown: 0x150, PageDown: 0x151 };
"1234567890".split("").forEach((c, i) => { SCAN["Digit" + c] = 0x02 + i; });
"QWERTYUIOP".split("").forEach((c, i) => { SCAN["Key" + c] = 0x10 + i; });
"ASDFGHJKL".split("").forEach((c, i) => { SCAN["Key" + c] = 0x1E + i; });
"ZXCVBNM".split("").forEach((c, i) => { SCAN["Key" + c] = 0x2C + i; });
const TEXT = { Backspace: 8, Enter: 13, Escape: 27, ArrowLeft: 0x110, ArrowRight: 0x111, Delete: 0x112 };
function key(e, down) {
  if (!gui || e.target.tagName === "SELECT") return;
  if (down && (e.ctrlKey || e.metaKey || e.altKey)) {   // the panel's shortcuts (panel.h shortcut)
    const c = e.ctrlKey || e.metaKey, a = e.altKey, s = e.shiftKey, k = e.code;
    const ch = c && !a ? ({ KeyR: s ? "r" : "R", KeyC: "C", KeyM: "M", KeyB: "B", KeyK: "K", KeyO: "O", KeyS: "S", KeyV: s ? "v" : "V" })[k]
      : a && !c ? ({ ArrowUp: "^", ArrowDown: "_" })[k] : undefined;
    if (ch && gui.gui_shortcut(ch.charCodeAt(0))) { e.preventDefault(); guiFlush(); }
    return;   // (the browser's own)
  }
  if (down && gui.gui_typing()) {   // NAME, a value's box or the palette open: the character the layout gives
    const ch = TEXT[e.key] ?? (e.key.length === 1 ? e.key.charCodeAt(0) : 0);
    if (ch && gui.gui_text(ch)) { e.preventDefault(); guiFlush(); return; }
  }
  const code = SCAN[e.code];
  if (code === undefined) return;
  e.preventDefault();
  if (down && e.repeat) return;
  gui.gui_key(code, down ? 1 : 0);
  guiFlush();
}
window.addEventListener("keydown", (e) => key(e, true));
window.addEventListener("keyup", (e) => key(e, false));
window.addEventListener("blur", () => { if (gui) { gui.gui_blur(); guiFlush(); } });

// ---- start: the panel at once; the sound on the first click (a browser starts audio only after one)
async function loadGui() {
  const module = await WebAssembly.compileStreaming(fetch("gui.wasm"));
  const { exports: ex } = await WebAssembly.instantiate(module, imports(module, () => ex.memory));
  if (ex._initialize) ex._initialize();
  gui = ex;
  for (let i = 0; i < localStorage.length; i++) {   // the settings kept
    const k = localStorage.key(i);
    if (!k.startsWith(SETTING)) continue;
    const n = enc.encode(k.slice(SETTING.length)), v = enc.encode(localStorage.getItem(k) || "");
    guiPut(new Uint8Array([...n, ...v]));
    ex.gui_setting(n.length, v.length);
  }
  ex.gui_init();
  guiFlush();
  try { if (localStorage.getItem(SETTING + "fm1") === "1") fm1On(); } catch (e) { /* */ }
  fit();
  showMode();
  requestAnimationFrame(frame);
}

async function startAudio() {
  $("start").hidden = true;
  status("Starting the sound...");
  try {
    ac = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });
    const [wasm] = await Promise.all([fetch("srv.wasm").then((r) => r.arrayBuffer()), ac.audioWorklet.addModule("worklet.js")]);
    node = new AudioWorkletNode(ac, "cosmati", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2] });
    node.connect(ac.destination);
    const boot = [];   // the browser's slots A..D and the last project, put back before the first block
    const slots = await kvGet("slots"), session = await kvGet("session");
    if (slots) {
      const dv = new DataView(slots.buffer, slots.byteOffset, slots.byteLength), parts = [];
      for (let at = 0, k = 0; k < 4 && at + 4 <= slots.length; k++) {
        const n = dv.getUint32(at, true);
        parts.push(slots.subarray(at + 4, at + 4 + n));
        at += 4 + n;
      }
      boot.push(msg(W.SLOTS_LOAD, ...parts).buffer);
    }
    if (session) boot.push(msg(W.SESSION_LOAD, session).buffer);
    node.port.onmessage = (e) => {
      const m = e.data;
      if (m.type === "out") {
        fromCore(m.bytes);
        if (m.load !== undefined) $("cpu").textContent = `CPU ${Math.round(m.load * 100)}%`;
      } else if (m.type === "ready") {
        status(m.rate !== ac.sampleRate ? `The browser plays at ${ac.sampleRate} Hz: the pitch is off.` : "");
        sendWorklet();
      } else if (m.type === "error") status("The core did not start: " + m.message);
    };
    node.port.postMessage({ type: "load", wasm, boot }, [wasm, ...boot]);
    if (ac.state !== "running") await ac.resume();
    try { if (localStorage.getItem(SETTING + "midi") === "1") midiStart(); } catch (e) { /* */ }
  } catch (err) {
    status("No sound: " + (err && err.message ? err.message : err));
  }
  canvas.focus();
}
$("start").addEventListener("click", startAudio);
document.addEventListener("visibilitychange", () => {
  if (ac && !document.hidden && ac.state === "suspended") ac.resume();
});
loadGui().catch((err) => status("Cosmati did not load: " + err.message));
