// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Theo Dainis
// Online Cosmati's audio half: srv.wasm (srv_web.cpp: the core with the plugin's options) in an AudioWorklet, after
// web/sim/worklet.js (Felucca's). Each render quantum asks it for 128 frames, which runs its clock forward; between
// quanta the panel's messages (wire.h) go in, and what the core has for the page (its view ~30 times a second, the
// answers, MIDI out, what to keep in the browser) goes out as one message of them all.
import { imports } from "./wasi.js";

const now = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();

class Cosmati extends AudioWorkletProcessor {
  constructor() {
    super();
    this.ex = null;
    this.busy = 0;
    this.frames = 0;
    this.port.onmessage = (e) => this.onMessage(e.data);
  }

  mem() { return this.ex.memory.buffer; }

  put(bytes) {   // one wire.h message into the core
    const ex = this.ex;
    const p = ex.srv_inbox(bytes.length);
    new Uint8Array(this.mem(), p, bytes.length).set(bytes);
    ex.srv_take(bytes.length);
  }

  async onMessage(m) {
    if (m.type === "load") {
      try {
        const module = await WebAssembly.compile(m.wasm);
        const clock = () => currentTime * 1000;
        const { exports: ex } = await WebAssembly.instantiate(module, imports(module, () => ex.memory, clock));
        if (ex._initialize) ex._initialize();
        this.ex = ex;
        ex.srv_boot((Math.random() * 0xFFFFFFFF) >>> 0);
        for (const b of m.boot || []) this.put(new Uint8Array(b));   // (the browser's slots and last project)
        this.flush();
        this.port.postMessage({ type: "ready", rate: ex.srv_rate() });
      } catch (err) {
        this.port.postMessage({ type: "error", message: String((err && err.message) || err) });
      }
      return;
    }
    if (!this.ex) return;
    if (m.type === "msgs") for (const b of m.list) this.put(new Uint8Array(b));
    else if (m.type === "midi") this.ex.srv_midi(m.data[0] | 0, m.data[1] | 0, m.data[2] | 0);
  }

  flush() {   // the core's messages since the last, in one post (each: its length, u32, then its bytes)
    const ex = this.ex, n = ex.srv_outbox_size();
    if (!n) return;
    const bytes = new Uint8Array(this.mem(), ex.srv_outbox(), n).slice();
    ex.srv_outbox_clear();
    this.port.postMessage({ type: "out", bytes, load: this.load }, [bytes.buffer]);
  }

  process(inputs, outputs) {
    const ex = this.ex;
    if (!ex) return true;
    const out = outputs[0], n = out[0].length;
    const t0 = now();
    ex.srv_render(n);
    this.busy += now() - t0;
    this.frames += n;
    if (this.frames >= sampleRate) {   // the share of real time spent running the core, each second
      this.load = this.busy / (this.frames / sampleRate * 1000);
      this.busy = this.frames = 0;
    }
    out[0].set(new Float32Array(this.mem(), ex.srv_out_l(), n));
    if (out[1]) out[1].set(new Float32Array(this.mem(), ex.srv_out_r(), n));
    this.flush();
    return true;
  }
}
registerProcessor("cosmati", Cosmati);
