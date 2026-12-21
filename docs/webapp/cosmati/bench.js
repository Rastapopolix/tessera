// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Theo Dainis
// Online Cosmati's CPU bench (bench.html): srv.wasm on this page's thread, each demo loaded and played for SECONDS of
// audio as fast as it renders, in the AudioWorklet's own blocks of 128 frames; then the window (gui.wasm) drawn. What
// a phone or tablet can play, before trying the real page.
import { imports } from "./wasi.js";

const SECONDS = 6, BLOCK = 128, RATE = 44100;
const $ = (id) => document.getElementById(id);
const pause = () => new Promise((ok) => setTimeout(ok, 0));

async function load(file) {
  const module = await WebAssembly.compile(await (await fetch(file)).arrayBuffer());
  const { exports: ex } = await WebAssembly.instantiate(module, imports(module, () => ex.memory));
  if (ex._initialize) ex._initialize();
  return ex;
}

function row(cells) {
  const tr = document.createElement("tr");
  cells.forEach((c, i) => { const td = document.createElement("td"); td.textContent = c; if (i) td.className = "n"; tr.appendChild(td); });
  $("out").tBodies[0].appendChild(tr);
}

$("go").addEventListener("click", async () => {
  $("go").disabled = true;
  $("out").hidden = false;
  $("out").tBodies[0].textContent = "";
  $("verdict").textContent = "Running...";
  const lines = [`Cosmati online bench, ${navigator.userAgent}`, `${navigator.hardwareConcurrency || "?"} cores`];
  try {
    const ex = await load("srv.wasm");
    ex.srv_boot(1);
    const keys = [], dec = new TextDecoder();
    for (let i = 0; i < ex.srv_demo_count(); i++) {
      const p = ex.srv_demo_key(i), b = new Uint8Array(ex.memory.buffer, p, 64);
      keys.push(dec.decode(b.subarray(0, b.indexOf(0))));
    }
    const budget = BLOCK / RATE * 1000;
    let worstAll = 0, sum = 0, n = 0, peak = 0;
    for (let i = 0; i < keys.length; i++) {
      ex.srv_bench_demo(i);
      for (let k = 0; k < RATE / BLOCK; k++) ex.srv_bench_render(BLOCK);   // (a second first: the piece under way)
      let busy = 0;
      const blocks = Math.round(SECONDS * RATE / BLOCK), t = new Float64Array(blocks);
      for (let k = 0; k < blocks; k++) {
        const t0 = performance.now();
        ex.srv_bench_render(BLOCK);
        t[k] = performance.now() - t0;
        busy += t[k];
        if (k % 256 === 255) await pause();   // (the page stays alive)
      }
      t.sort();
      // the slowest block but the odd one (the slowest in a thousand: a one-off stall of the browser or the system is
      // no measure of the core)
      const worst = t[Math.floor(blocks * 0.999)];
      const share = busy / (SECONDS * 1000);
      sum += share, n++, peak = Math.max(peak, share), worstAll = Math.max(worstAll, worst);
      row([keys[i], `${Math.round(share * 100)} %`, `${worst.toFixed(2)} ms`]);
      lines.push(`${keys[i]}: ${Math.round(share * 100)} %, slowest ${worst.toFixed(2)} ms (max ${t[blocks - 1].toFixed(2)})`);
      $("verdict").textContent = `Running... ${i + 1} of ${keys.length}`;
      await pause();
    }
    // the window: drawn as the page draws it, at 100 %
    const gui = await load("gui.wasm");
    gui.gui_init();
    let draw = 0;
    for (let k = 0; k < 30; k++) {
      const t0 = performance.now();
      gui.gui_draw(100);
      draw += performance.now() - t0;
    }
    draw /= 30;
    lines.push(`average ${Math.round(sum / n * 100)} %, heaviest ${Math.round(peak * 100)} %, slowest block ${worstAll.toFixed(2)} ms of ${budget.toFixed(2)}, window ${draw.toFixed(1)} ms a frame`);
    const v = peak < 0.5 ? "This device plays every demo with room to spare."
      : peak < 0.8 ? "This device plays the demos, but the heaviest are close: other tabs or apps may make it crackle."
      : sum / n < 0.8 ? "This device plays the lighter demos; the heaviest will crackle."
      : "This device is too slow for Cosmati's 8 tracks: it will crackle.";
    $("verdict").textContent = `${v} Average ${Math.round(sum / n * 100)} %, heaviest ${Math.round(peak * 100)} %. Drawing the window: ${draw.toFixed(1)} ms a frame.`;
    $("copy").textContent = lines.join("\n");
    $("copy").hidden = false;
  } catch (err) {
    $("verdict").textContent = "The bench stopped: " + (err && err.message ? err.message : err);
  }
  $("go").disabled = false;
});
