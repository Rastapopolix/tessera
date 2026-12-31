// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
//
// Node checks of the web pages' JS (no browser, no hardware). Run from the repo root:
//   node web/test_web.mjs
// - editor.html: the protocol section (between PROTO-BEGIN/END) against its mock device (v1 commands,
//   the user preset bank / librarian, library files, live pushes, older-firmware fallback, the v3 tracks
//   and the mixer, the v5 drum grid in steps and user presets), its tab layout and strings in every language, the installer's
//   strings in every language and its language menu, the simulator page's lines and the project page's in every language,
//   and the user-sample pipeline byte for byte against tools/sampleio.py
// - fm1pkg.js: productOf and logicalImage on build/tessera.fwsc (skipped without a build)
// - fm1ota.js: a full install and an unplug during the write against a simulated FM-1

import { execFileSync } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import vm from "node:vm";
import { logicalImage, productOf } from "./fm1pkg.js";
import { STOCK_LOADER, TESSERA_LOADER, Updater, pack7, unpack7 } from "./fm1ota.js";

let failed = 0;
const ok = (cond, what) => { console.log(`${what.padEnd(64)} ${cond ? "ok" : "FAIL"}`); if (!cond) failed++; };
const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const py = (code, ...args) => execFileSync("python3", ["-c", code, ...args], { maxBuffer: 1 << 26 });
const HERE = new URL(".", import.meta.url).pathname;

/* ------------------------------------------------------------ editor protocol --- */
const html = readFileSync(join(HERE, "editor.html"), "utf8");
const proto = html.slice(html.indexOf("/*PROTO-BEGIN*/"), html.indexOf("/*PROTO-END*/"));
/* The protocol section's clock (Date.now: the mock's WATCH window, the Link's keep-alive gap). A mock with a WATCH
   window runs on a stopped clock that only clock.advance moves (attachMock), so a busy machine that holds the test
   process longer than the window cannot end a WATCH the test keeps alive. Timers (replies, Link timeouts) stay real. */
const clock = { t: null, stop() { this.t = Date.now(); }, advance(ms) { this.t += ms; }, run() { this.t = null; } };
class TestDate extends Date { static now() { return clock.t ?? Date.now(); } }
const E = vm.runInNewContext(proto + `
;({ frame, unframe, parse, req, Link, parseWav, resample, normalize, takeSample, autoTrim, zoomView, rootFromName, buildSlot, makeMockDevice, CMD, SMP,
   UP, bank, nativeBank, capturePatch, auditionPatch, startWatch, libraryFile, readLibraryFile, paramKeys, patternFromSteps, stepsFromPattern, upName,
   mixer, parseNotes, parseHits, hitsText, gridFromSteps, LANE_NOTE, LANE_OF, readDevicePreferences, devicePresetRows, engineOrder, ENGINE_ORDER, aliasOf, fmtValue, FM6,
   FM4, fromDigital, nativeImportTargets, scaleRows, SCALE_INFO, parseScala, tuneName, tuneValid, TUNE, tplShort, tplName, tplFromGuide, tplFromFile, tplFromDevice, tplGuessRoles, tplRoleBytes, TPL_ROLES, STATS, statsFields, findDevicePorts, probeFm1, writesDevice, otherEditor, MidiRec, smfBytes, readSmf, smfSources, smfToSteps, MAP, mapRead, mapView, mapTime })`,
{ setTimeout, clearTimeout, setInterval, clearInterval, console, Date: TestDate });

{
  const d = {min: 0, max: E.SCALE_INFO.length - 1, names: E.SCALE_INFO.map(r => r.name)};
  ok(E.scaleRows(d).length === 77, "scale picker: every supported scale available");
  ok(E.scaleRows(d, "Equal divisions").length === 24, "scale picker: family filtering");
  ok(E.scaleRows(d, "All scales", "quarter-comma")[0]?.name === "MT-1/4", "scale picker: readable names searchable");
  ok(E.scaleRows(d, "Regional", "hirajoshi")[0]?.name === "HIRA" && E.scaleRows(d, "Regional").length === 12, "scale picker: the Japanese scales (In, Yo, Hirajoshi, Iwato, Kumoi, Ryukyu, Min'yo) under Regional");
  ok(E.scaleRows(d, "All scales", "53EDO")[0]?.count === 53, "scale picker: short names and note counts searchable");
  ok(E.scaleRows(d, "Favorites", "", ["BP-JI", "24EDO"]).map(r => r.name).join() === "24EDO,BP-JI", "scale picker: favorites retain catalogue IDs");
  ok(E.scaleRows(d, "Favorites").length === 0 && E.scaleRows(d, "All scales", "missing scale").length === 0, "scale picker: empty favorites and search");
  const old = E.scaleRows({min: 0, max: 1, names: ["MAJ", "UNKNOWN"]});
  ok(old[0].title === "Major" && old[1].title === "UNKNOWN" && old[1].id === 1 && old[1].family === "Other", "scale picker: old firmware and unknown scale fallback");
}

{
  /* #609: which requests change the FM-1. Everything the editor sends while connecting must be a read. */
  const W = E.writesDevice, R = E.req;
  const reads = [R.info(), R.get(0, 1), R.dump(), R.desc(0, 1), R.stepGet(0), R.names(0), R.smpInfo(), R.upList(0, 4), R.upGet(0),
    R.watch(3), R.ping(), R.track(), R.track(2), R.trackDump(1), R.trackMix(1), R.trackStep(1, 3), R.trackParam(1, 5), R.project(2, 1),
    R.song(), R.bankSong(), R.pattern(0), R.motion(0), R.native(12, 0, 0, 16), R.native(12, 1, 3), R.native(12, 7, 0), R.tune(0), R.tune(1, 2),
    R.uiState(), R.uiPalettes(), R.favGet(0, 0, 8), R.fm6Get(0, 1), R.fm6List(), R.stats(), [E.CMD.BACKUP_LIST, []], [E.CMD.BACKUP_GET, [2, 0, 0, 0, 0, 0, 0, 1]]];
  const writes = [R.set(0, 1, 5), R.stepSet(0, { n: 0, notes: [], time: 0, flags: 0, vel: 64 }), R.preset(0, 1), R.project(0, 1), R.project(1, 1),
    R.smpBegin(0), R.smpErase(0), R.upPut(0, { engine: 0, name: "X", p: [] }), R.upStore(0, "X"), R.upLoad(0), R.upErase(0),
    R.trackMix(1, 100, false), R.trackStep(1, 3, { n: 0, notes: [], time: 0, flags: 0, vel: 64 }), R.trackParam(1, 5, 9), R.song(1, [{ slot: 0, repeat: 1 }]),
    R.bankSong(3), R.pattern(0, 1, 2), R.motion(0, 2), R.native(12, 2, 0), R.native(12, 3, 0, 1), R.native(12, 4, 0, 1), R.native(12, 5, 0), R.native(12, 6, 0), R.tune(3, 0), R.tune(4, 1),
    R.uiSet(0, 1), R.favSet(0, 1, true), R.fm6Put(0, 1, []), R.fm6Erase(1), [E.CMD.BACKUP_PUT, [2, 2]], [99, []]];
  ok(reads.every(r => !W(r)), "editor (#609): reads are not writes: " + reads.filter(W).map(r => r[0]).join());
  ok(writes.every(r => W(r)), "editor (#609): every write is a write: " + writes.filter(r => !W(r)).map(r => r[0]).join());
}

{
  const id = 112 + 134, value = (3 << 8) | 23;
  const [cmd, a] = E.req.motion(0, 3, {step:63,param:id,value});
  const reply = E.parse[E.CMD.MOTION]([0,0,1,1,64,a[2],a[3],a[4],a[5]]);
  ok(cmd === E.CMD.MOTION && a.every(x => x < 128) && reply.events[0].step === 63 &&
    reply.events[0].param === id && reply.events[0].value === value, "native motion: 8-bit parameter and tagged value survive MIDI framing");
  const legacy = E.parse[E.CMD.MOTION]([0,0,1,1,64,12,36,...E.req.motion(0,3,{step:12,param:36,value:80})[1].slice(4)]);
  ok(legacy.events[0].step === 12 && legacy.events[0].param === 36 && legacy.events[0].value === 80,
    "native motion: existing motion replies remain compatible");
  /* Tessera MIDI 1.0: an FM-1 on tracks 5 to 8 failed to connect ("Invalid motion request"): motion is on tracks 1 to 4 */
  const HM = html.match(/const hasMotion = (\(d\) => [^;]+);/);
  const has = HM && new Function(`return ${HM[1]}`)(), at = (sel) => has && has({ info: { motionMax: 64 }, sel });
  ok([0, 1, 2, 3].every(at) && ![4, 5, 6, 7].some(at) && /async function readMotion\([^)]*\) \{\s*assertSession\(d\);\s*if \(!hasMotion\(d\)\)/.test(html),
    "motion: not asked for on Tessera MIDI's tracks 5 to 8, where the request is refused");
}

/* (the PROPHET and CZ-1 engines, their editor protocol, panels and the mock's: retired 2026-10-22; fm1backup.js still
   reads an older archive's Prophet banks, checked below) */

async function prophetBackupTests(){
  const B=await import("./fm1backup.js"),raw=new Uint8Array(3600),v=new DataView(raw.buffer);v.setUint32(0,0x31553550,true);v.setUint32(4,1<<23,true);v.setUint32(8,1<<23,true);{const prog=new Uint8Array(138);prog[133]=133;prog[134]=50;prog[135]=3;raw.set(prog,12+23*138);}   /* (a program's wire bytes) */
  const file={format:"felucca-backup",version:1,objects:Array.from({length:28},(_,id)=>({id,size:0,crc:0,data:""}))};
  for(const id of [0,1]){const bytes=new Uint8Array(id===0?27752:604);file.objects[id]={id,size:bytes.length,crc:B.bkCrc(bytes),data:Buffer.from(bytes).toString("base64")};}
  const set=(bytes)=>file.objects[27]={id:27,size:bytes.length,crc:B.bkCrc(bytes),data:Buffer.from(bytes).toString("base64")};set(raw);
  ok(eq(B.readBackup(file).objects[27].bytes,raw),"Prophet backup: 28-object archive keeps P128 and its star byte for byte");
  let writes=0,rejected=0;for(const field of [0,4,12+23*138+134]){const b=raw.slice();b[field]^=255;set(b);try{await B.restoreBackup(async()=>{writes++;},file);}catch{rejected++;}}
  ok(rejected===3&&!writes,"Prophet backup: malformed bank, masks and program fail before transport");
  set(raw);const manifest=[1,0,23];for(let id=0;id<23;id++)manifest.push(id,...B.bkU32(id===0?27752:0),...B.bkU32(0));let calls=0;
  try{await B.restoreBackup(async([cmd])=>{calls++;if(cmd!==65)throw Error("write reached");return manifest;},file);}catch{}
  ok(calls===1,"Prophet backup: older firmware refuses native banks before the first write");
}
await prophetBackupTests();


async function nativeTests() {
  const m=E.makeMockDevice({ auto: false }), inp=[...m.access.inputs.values()][0], out=[...m.access.outputs.values()][0];
  const link=new E.Link(d=>out.send(d),{timeout:500});inp.onmidimessage=e=>link.receive(e.data);const rq=(r,o)=>link.request(r,o);
  const info=E.parse[E.CMD.INFO](await rq(E.req.info()));
  const fm=Array.from(E.FM6.INIT_PK);
  ok((await E.nativeBank.list(rq,12)).total===64 && info.native && !info.native[15] && !info.native[19],"native: 64 FM6 presets; no CZ-1 or Prophet pool");
  await E.nativeBank.put(rq,12,63,{engine:12,fm6:fm});
  const a=await E.nativeBank.get(rq,info,12,63);
  ok(eq(a.fm6,fm),"native: the highest slot returns its exact DX7 bytes");
  ok(a.p.every(x=>x===null) && !a.pattern && !a.grid,"native: returned presets contain no Felucca effects or pattern");
  await rq(E.req.set(0,34,77));await rq(E.req.set(0,13,12));const before=JSON.stringify(m.state.tracks[0].step);
  const refused=await E.nativeBank.load(rq,15,127,0);
  ok(refused===1 && E.parse[E.CMD.DUMP](await rq(E.req.dump()),info).engine!==15,"native: a CZ-1 slot is refused (no such pool)");
  await E.nativeBank.load(rq,12,63,0);const sound=E.parse[E.CMD.DUMP](await rq(E.req.dump()),info);
  ok(sound.engine===12 && sound.p[34]===0 && sound.p[13]===12 && JSON.stringify(m.state.tracks[0].step)===before,"native: loading changes the voice and keeps modulation and steps without effects");
  await rq(E.req.set(0,info.pe0,3));await E.nativeBank.load(rq,12,63,0);
  ok(E.parse[E.CMD.DUMP](await rq(E.req.dump()),info).p[info.pe0]===3,"native: scrolling within FM6 keeps track macros");
  const status=E.parse[E.CMD.NATIVE](await rq(E.req.native(12,7,0)));ok(status.user===64,"native: F064 current slot survives 7-bit protocol encoding");
  await E.nativeBank.store(rq,12,62,0,"SECOND FM");const stored=await E.nativeBank.get(rq,info,12,62);
  ok(stored.name==="SECOND FM" && eq(stored.fm6.slice(0,118),fm.slice(0,118)),"native: saving the playing voice and rename preserve the complete sound");
  await rq(E.req.favSet(info.namespace[12],63,true));const names=[];
  const prefs=await E.readDevicePreferences(rq,info,names);const rows=E.devicePresetRows(info,names,prefs);
  ok(rows.some(r=>r.nativeEngine===12 && r.preset===63 && r.favorite),"native: normal preset browser includes FM6 user favorites");
  let writes=0;const counted=(...args)=>{writes++;return rq(...args);};
  for(const [engine,pt] of [[12,{engine:15,fm6:fm}],[12,{engine:12,fm6:fm.slice(0,127)}],[12,{engine:12,fm6:[...fm.slice(0,127),128]}]])try{await E.nativeBank.put(counted,engine,0,pt);}catch{}
  ok(!writes,"native: wrong collection and malformed tones are rejected before writing");
  await rq(E.req.preset(3, 0));ok(E.parse[E.CMD.NATIVE](await rq(E.req.native(12,7,0))).user===0,"native: choosing a factory preset clears native origin");
  await E.nativeBank.erase(rq,12,63);ok(!(await E.nativeBank.get(rq,info,12,63)).used && !(await E.nativeBank.list(rq,12)).slots[63].used,"native: erase removes the slot from the scrollable collection");
  link.close();m.stop();
}
await nativeTests();

/* Tessera MIDI (?mock=tm): INFO's tag 0x58 and its TX settings by scope 2.. (editor.c ed_tx, tests/tm_editor_test.c);
   no FM6 or native pools; the synth mock answers no scope 2 */
/* the site's other editor for the connected unit (otherEditor): Tessera MIDI in the Synth or beta editor, the Synth
   build in Tessera MIDI's; nothing for the right one or an editor off the site */
{
  const tm = { tx: { count: 246 } }, syn = { version: "TESSERA 3.7.7" };
  ok(E.otherEditor("/tessera/webapp/editor/", tm) === "../editor-midi/" && E.otherEditor("/tessera/webapp/editor/index.html", tm) === "../editor-midi/"
     && E.otherEditor("/tessera/webapp/editor-beta/", tm) === "../editor-midi/", "other editor: Tessera MIDI in the Synth or beta editor -> editor-midi/");
  ok(E.otherEditor("/tessera/webapp/editor-midi/", syn) === "../editor/", "other editor: a Synth unit in Tessera MIDI's -> editor/");
  ok(E.otherEditor("/tessera/webapp/editor/", syn) === null && E.otherEditor("/tessera/webapp/editor-midi/", tm) === null
     && E.otherEditor("/C:/src/tessera/web/editor.html", tm) === null && E.otherEditor("/tessera/webapp/synth-editor/", tm) === null
     && E.otherEditor("/tessera/webapp/editor/", null) === null, "other editor: none in the right editor, a local file or the synth-only editor");
  ok(/showOtherEditor\(d\.info\)/.test(html) && /id="other-editor"/.test(html), "other editor: offered after INFO on connect");
}
async function editorTessMidi() {
  const m = E.makeMockDevice({ auto: false, tm: true }), inp = [...m.access.inputs.values()][0], out = [...m.access.outputs.values()][0];
  const link = new E.Link((d) => out.send(d), { timeout: 500 }); inp.onmidimessage = (e) => link.receive(e.data);
  const rq = (r, o) => link.request(r, o);
  const info = E.parse[E.CMD.INFO](await rq(E.req.info()));
  ok(info.tx && info.tx.count === 256 && !info.fm6 && !info.native, "Tessera MIDI: INFO tag 0x58 (256 TX settings), no FM6 or native pools");
  const gate = E.parse[E.CMD.DESC](await rq(E.req.desc(3, 0xF5 - 128)));
  ok(gate.scope === 3 && gate.label === "GATE" && gate.names.join() === "PLAY,TRIG,HELD", "Tessera MIDI: DESC of MODULAR GATE by scope 3");
  const set = E.parse[E.CMD.SET](await rq(E.req.set(3, 0xF5 - 128, 9)));
  ok(set.value === 2 && E.parse[E.CMD.GET](await rq(E.req.get(3, 0xF5 - 128))).value === 2, "Tessera MIDI: SET clamps, GET reads it back");
  await rq(E.req.track(1));
  ok(E.parse[E.CMD.GET](await rq(E.req.get(3, 0xF5 - 128))).value === 0, "Tessera MIDI: TX settings are the selected track's");
  let names = false; try { await rq(E.req.names(0), { timeout: 150, retries: 0, quiet: true }); } catch { names = true; }
  ok(names, "Tessera MIDI: NAMES goes unanswered, as on the device");
  const prefs = await E.readDevicePreferences((r, o) => rq(r, { ...o, timeout: 150, retries: 0 }), info, [], null);
  ok(prefs && !(prefs.state.caps & 8) && !prefs.slots && E.devicePresetRows(info, [], prefs).length === 0,
    "Tessera MIDI: preferences read with no user bank (UP_LIST unanswered: the connect stalled)");
  /* the device templates, command 77 (editor_tpl.c, tests/tm_tpl_test.c) */
  ok(info.tpl && info.tpl.ver === 2 && info.tpl.slots === 8 && info.tpl.params === 40 && info.tpl.pads === 12 && info.tpl.roles === 10,
    "Tessera MIDI: INFO tag 0x44 version 2 (8 templates of 40 parameters, 12 pads, 10 roles: 6 jobs, 4 HOME knobs)");
  const T = E.CMD.TEMPLATE, tp = async (r) => E.parse[T](await rq(r)), js0 = JSON.stringify;
  const pads = Array.from({ length: 12 }, (_, i) => ({ note: 36 + i, ch: i < 8 ? 10 : 0 }));
  const t = { name: "RYTM", pads, params: [{ name: "CUTOFF", type: 0, num: 74 }, { name: "PITCH", type: 2, num: 16300 }, { name: "FINE", type: 1, num: 31 }] };
  let r = await tp(E.req.tplPut(2, t));
  ok(!r.rc && r.slot === 2, "templates: put RYTM in slot 2");
  r = await tp(E.req.tpl(1, 2));
  ok(!r.rc && r.name === "RYTM" && r.pads[11].note === 47 && r.pads[0].ch === 10 && r.params.length === 3 && r.params[1].num === 16300 &&
     r.params[2].type === 1 && r.params[0].name === "CUTOFF", "templates: get it back as sent");
  ok(js0(r.roles) === js0(Array(10).fill(0)), "templates: sent with no roles (an older editor's PUT): none back");
  r = await tp(E.req.tplPut(2, { ...t, roles: [1, 0, 0, 0, 0, 0, 3, 0, 0, 0] }));
  ok(!r.rc && js0((await tp(E.req.tpl(1, 2))).roles) === js0([1, 0, 0, 0, 0, 0, 3, 0, 0, 0]), "templates: CUTOFF's role and HOME 1 sent and got back");
  ok((await tp(E.req.tplPut(2, { ...t, roles: [4, 0, 0, 0, 0, 0, 0, 0, 0, 0] }))).rc === 1, "templates: a role past the controls refused");
  r = await tp(E.req.tplPut(1, { ...t, name: "TOO LONG!" }));
  ok(r.rc === 1, "templates: a 9-character name refused");
  r = await tp(E.req.tplPut(1, { ...t, params: [{ name: "X", type: 0, num: 128 }] }));
  ok(r.rc === 1, "templates: CC 128 refused");
  r = await tp(E.req.tpl(0));
  ok(!r.rc && r.list.length === 8 && r.list[2].used && r.list[2].n === 3 && r.list[2].name === "RYTM" && !r.list[1].used, "templates: the list");
  r = await tp(E.req.tpl(3, 2));
  ok(!r.rc && (await tp(E.req.tpl(1, 2))).rc === 1, "templates: erase empties the slot");
  ok(E.writesDevice(E.req.tplPut(0, t)) && !E.writesDevice(E.req.tpl(0)) && !E.writesDevice(E.req.tpl(1, 0)), "templates: PUT writes, LIST and GET read");
  /* the editor's side (S4): names, the library's controls, files */
  ok(E.tplShort("Filter: Cutoff") === "CUTOFF" && E.tplShort("Resonance") === "RSNNC" &&
     E.tplShort("Amp: Env Attack").length <= 6 && E.tplShort("Analog Rytm", 8) === "ANLGRYTM" && E.tplName("a~b c ", 8) === "AB C",
     "templates: short names (CUTOFF, RSNNC, ANLGRYTM), the device's characters only");
  const js = JSON.stringify;
  ok(js(E.tplFromGuide(["Cutoff", 74, -1, 300])) === js({ full: "Cutoff", name: "CUTOFF", type: 0, num: 74 }) &&
     E.tplFromGuide(["Fine", 7, 39, -1]).type === 1 && E.tplFromGuide(["X", 120, -1, 1000]).type === 2 && E.tplFromGuide(["X", 125, -1, -1]) === null,
     "templates: a library control: CC14 where the fine part is cc + 32, CC, else NRPN; CC 120.. none");
  const lib = JSON.parse(readFileSync(new URL("./midi_guide.json", import.meta.url), "utf8"));
  const rytm = lib.devices.find((d) => d.d === "Analog Rytm MKII"), dr = E.tplFromDevice(rytm);
  ok(lib.license.includes("CC BY-SA 4.0") && dr.name === "ANLGRYTM" && dr.pads.length === 12 && dr.pads[0].ch === 1 && dr.params.length > 40 &&
     dr.params.filter((p) => p.on).length === dr.params.filter((p) => p.role).length,
     "templates: the library (CC BY-SA 4.0): Analog Rytm MKII, its 12 drum sounds into the pads, only the roles' controls ticked");
  /* roles guessed from the names: an amp envelope's before a filter's, the GM number breaking a tie */
  const g = E.tplGuessRoles([["Filter Env Attack", 20], ["Filter Frequency", 74], ["Resonance", 71], ["LFO Reso Depth", 30], ["Amp Attack", 73],
    ["Amp Decay", 75], ["Volume", 7], ["Reverb Send", 91], ["Osc 1 Level", 40]].map(([full, num]) => ({ full, name: "X", type: 0, num })));
  const roleOf = (nm) => E.TPL_ROLES[(g.find((p) => p.full === nm).role | 0) - 1];
  ok(roleOf("Filter Frequency") === "CUTOFF" && roleOf("Resonance") === "RESO" && roleOf("Volume") === "LEVEL" && roleOf("Reverb Send") === "SEND" &&
     roleOf("Amp Attack") === "ATTACK" && roleOf("Amp Decay") === "DECAY" && !roleOf("Filter Env Attack") && !roleOf("Osc 1 Level") && !roleOf("LFO Reso Depth"),
     "templates: roles guessed (CUTOFF RESO LEVEL SEND ATTACK DECAY), a filter envelope's attack and an oscillator's level left out");
  g.forEach((p) => { p.on = p.full !== "Resonance"; });
  g[8].home = 2;
  ok(js0(E.tplRoleBytes(g)) === js0([2, 0, 6, 7, 4, 5, 0, 8, 0, 0]), "templates: the roles as places among the ticked controls (an unticked control's dropped), then HOME's");
  const sid = E.tplFromDevice(lib.devices.find((d) => /Shruthi/i.test(d.d)) || rytm);
  ok(sid.params.some((p) => p.role === 1), "templates: a library synth gets its cutoff's role");
  const ep40 = E.tplFromDevice(lib.devices.find((d) => d.d === "EP-40 Riddim"));
  ok(ep40.pads.length === 12 && ep40.pads.every((p) => p.ch === 0 && p.note >= 36 && p.note <= 47) && new Set(ep40.pads.map((p) => p.note)).size === 12 &&
     js(ep40.pads.slice(0, 8).map((p) => p.note)) === js([36, 38, 39, 42, 46, 45, 37, 40]),
     "templates: the EP-40 Riddim (added by Tessera): its 12 pads all in group A, the lanes on GM's pads, the bell off group B");
  ok(js(ep40.params.filter((p) => p.on).map((p) => p.num)) === js([1, 12, 13]),
     "templates: a device with no role guessed (the EP-40): its knob controls ticked for HOME (vibrato, FX X, FX Y; no bank select or sustain pedal)");
  const csv = E.tplFromFile("x.csv", "manufacturer,device,section,parameter_name,cc_msb,cc_lsb,nrpn_msb,nrpn_lsb\nAcme,Box 1,F,\"Filter: Cutoff, hi\",74,,,\nAcme,Box 1,F,Res,,,1,2\n");
  ok(csv.name === "BOX 1" && csv.params.length === 2 && csv.params[0].num === 74 && csv.params[1].type === 2 && csv.params[1].num === 130,
     "templates: a midi.guide CSV file (quoted commas, an NRPN)");
  const trig = E.tplFromFile("t.csv", "manufacturer,device,section,sound_name,sound_description,midi_channel,note_number_min_value,note_number_max_value,note_number_default_value\nA,B,G,Kick,,10,36,36,36\nA,B,G,Snare,,10,38,38,\n");
  ok(trig.pads.length === 2 && trig.pads[1].note === 38 && trig.pads[0].ch === 10 && trig.pads[0].label === "Kick", "templates: a .triggers.csv into the pads");
  const oxi = E.tplFromFile("my.oxiindef", JSON.stringify({ name: "Moog Sub", params: [{ name: "Cutoff", shortName: "CUT", type: "CC7", cc: 19 },
    { name: "Fine", type: "CC14", cc: 3 }, { name: "Glide", type: "NRPN", msb: 1, lsb: 5 }] }));
  const oxr = E.tplFromFile("r.json", JSON.stringify({ name: "R", params: [{ name: "Cutoff", cc: 19 }, { name: "Bright", cc: 20, role: "cutoff" },
    { name: "Q", cc: 21, role: "Resonance" }] }));
  ok(oxr.params[1].role === 1 && oxr.params[2].role === 2 && !oxr.params[0].role, "templates: a JSON file's own roles taken, none guessed over them");
  ok(oxi.name === "MOOG SUB" && oxi.params.length === 3 && oxi.params[0].name === "CUT" && oxi.params[1].type === 1 && oxi.params[2].type === 2 && oxi.params[2].num === 133 && oxi.params.every((p) => p.on),
     "templates: an instrument definition (JSON, read loosely): CC7, CC14, NRPN by msb/lsb");
  let bad = false; try { E.tplFromFile("x.json", "{}"); } catch { bad = true; }
  ok(bad, "templates: a file with no controls refused");
  /* the piece map, command 81 (editor_map.c, tests/tm_edmap_test.c): the mock's piece (a 4-bar phrase at 120) */
  ok(info.map && info.map.cols === 100, "Tessera MIDI: INFO tag 0x4C version 1 (the piece map, 100 columns)");
  const mp = E.parse[E.CMD.MAP](await rq(E.req.map(0, 1)));
  ok(!mp.rc && mp.n === 23 && mp.now === -1 && mp.nextP === -1 && mp.cols.length === 23 && mp.bars === 4 && mp.planned && mp.moves &&
     mp.phraseMs === 8000 && mp.anchors === 0xC0 && mp.roles[6] === 5 && mp.cols[4].let === 1 && mp.cols[4].start && !mp.cols[3].start,
     "piece map: a page of single phrases: 23 (3 minutes), stopped, B from phrase 5, the ANCHORs T7 T8");
  const pg = E.parse[E.CMD.MAP](await rq(E.req.map(9, 4)));
  ok(!pg.rc && pg.first === 9 && pg.per === 4 && pg.cols.length === 4 && pg.cols[0].let === 0 && pg.cols[0].start && pg.cols[1].let === 2 &&
     pg.cols[0].out === (mp.cols[9].out & mp.cols[10].out & mp.cols[11].out & mp.cols[12].out),
     "piece map: from phrase 10, 4 a column: C's start inside the first, the tracks out through all four");
  ok(E.parse[E.CMD.MAP](await rq(E.req.map(0, 1).slice(0, 1).concat([[0, 0]]))).rc === 1, "piece map: a 2-byte request: rc 1");
  ok(!E.writesDevice(E.req.map(0, 1)), "piece map: a read (allowed while the editor only reads)");
  let asked = 0;
  const whole = await E.mapRead((r, o) => { asked++; return rq(r, o); }), few = await E.mapRead((r, o) => rq(r, o), 10);
  ok(whole.cols.length === 23 && whole.per === 1 && asked === 1 && few.per === 3 && few.cols.length === 8 && few.n === 23,
     "piece map: read whole in one page; at most 10 columns: 3 phrases a column, 8 columns in pages");
  const view = E.mapView(whole);
  ok(view.sections.map((x) => "ABC"[x.let] + (x.to - x.from)).join(" ") === "A4 B4 A4 C4 A4 B3" && view.total === 184000 &&
     view.marks.length === 3 && view.marks[0].col === 7.5, "piece map: the sections A4 B4 A4 C4 A4 B3, 3:04 with a mark each minute");
  const t1 = view.tracks[0], t6 = view.tracks[5], t7 = view.tracks[6], isOut = (tr, p) => !!(whole.cols[p].out >> tr & 1);
  ok(t6.role === 4 && [0, 1, 2, 21, 22].every((p) => isOut(5, p)) && t7.anchor && !t7.moves &&
     whole.cols.every((c, p) => c.let !== 1 || isOut(0, p)),
     "piece map: T6 (MELODY) out for the intro and the last two phrases; T7 the ANCHOR throughout; T1 out in every B (the grid)");
  ok(E.mapTime(192000) === "3:12" && E.mapTime(3723000) === "1:02:03", "piece map: times as m:ss, h:mm:ss");
  /* composing on the map: command 82, any track's TX settings (INFO tag 0x57) */
  ok(info.map.edit, "Tessera MIDI: INFO tag 0x57 version 1 (any track's settings, command 82)");
  const role3 = E.parse[E.CMD.TXT](await rq(E.req.txt(2, 0x7F)));
  ok(!role3.rc && role3.track === 2 && role3.value === 3, "82: T3's ROLE read (HARMONY), whichever track is selected");
  ok(E.writesDevice(E.req.txt(2, 0x7F, 5)) && !E.writesDevice(E.req.txt(2, 0x7F)) && !E.writesDevice(E.req.txtAll([0x72])),
     "82: a set writes; a read and a read of all tracks do not");
  const setA = E.parse[E.CMD.TXT](await rq(E.req.txt(2, 0xCC, 2)));      /* T3 OUT in every A (the grid) */
  const all = E.parse[E.CMD.TXT](await rq(E.req.txtAll([0xCC, 0x72])));
  const m3 = E.parse[E.CMD.MAP](await rq(E.req.map(0, 1)));
  ok(!setA.rc && setA.value === 2 && all.values[0][2] === 2 && all.values[0][0] === 0 && all.values[1].every((x) => x === 2) &&
     m3.cols.every((c) => c.let !== 0 || (c.out >> 2 & 1)), "82: T3's A cell set OUT, read back with all tracks; the map has T3 out in every A");
  const setF = E.parse[E.CMD.TXT](await rq(E.req.txt(5, 0x72, 4)));      /* FORM AABA: the project's, from any track */
  const all2 = E.parse[E.CMD.TXT](await rq(E.req.txtAll([0x72])));
  ok(!setF.rc && all2.values[0].every((x) => x === 4), "82: FORM set from T6 is the project's: AABA on every track");
  ok(E.parse[E.CMD.TXT](await rq(E.req.txt(9, 0x72))).rc === 1 && E.parse[E.CMD.TXT](await rq(E.req.txtAll(Array(33).fill(0x72)))).rc === 1,
     "82: track 10 or 33 settings at once: rc 1");
  await rq(E.req.txt(2, 0xCC, 0)); await rq(E.req.txt(0, 0x72, 2));
  {
    const m2 = E.makeMockDevice({ tm: true }), i2 = [...m2.access.inputs.values()][0], o2 = [...m2.access.outputs.values()][0];
    const l2 = new E.Link((d) => o2.send(d), { timeout: 500 }); i2.onmidimessage = (e) => l2.receive(e.data);
    const pl = E.parse[E.CMD.MAP](await l2.request(E.req.map(0, 1)));
    const v2 = E.mapView(pl);
    ok(pl.now === 0 && pl.nextP === 1 && v2.next && v2.next.in.join() === "3" && !v2.next.out.length,
       "piece map: the demo mock plays: phrase 1 now, next phrase 2 brings T4 in");
    m2.close?.();
  }
  link.close(); m.stop();
  const s = E.makeMockDevice({ auto: false }), si = [...s.access.inputs.values()][0], so = [...s.access.outputs.values()][0];
  const l2 = new E.Link((d) => so.send(d), { timeout: 200 }); si.onmidimessage = (e) => l2.receive(e.data);
  const i2 = E.parse[E.CMD.INFO](await l2.request(E.req.info()));
  let none = false; try { await l2.request(E.req.get(3, 0)); } catch { none = true; }
  ok(!i2.tx && none, "Tessera MIDI: the Synth (mock) has no tag and no scope 2..");
  let noTpl = false; try { await l2.request(E.req.tpl(0), { timeout: 150, retries: 0, quiet: true }); } catch { noTpl = true; }
  ok(!i2.tpl && noTpl, "templates: the Synth (mock) has no tag 0x44 and no command 77");
  l2.close(); s.stop();
}
await editorTessMidi();

async function editorMock() {
  /* no simulated knobs: their 3 s timer would move parameters (33 and 35 among them) while a slow run reads them */
  const m = E.makeMockDevice({ auto: false });
  const inp = [...m.access.inputs.values()][0], out = [...m.access.outputs.values()][0];
  const link = new E.Link((d) => out.send(d), { timeout: 300 });
  inp.onmidimessage = (e) => link.receive(e.data);
  const rq = async (r, o) => link.request(r, o);
  const info = E.parse[E.CMD.INFO](await rq(E.req.info()));
  ok(info.nengines === 22 && info.engines[15] === "-" && info.engines[19] === "ORACLE" && info.engines[14] === "-" && info.engines[1] === "-" && info.engines[12] === "FM6" && info.engines[13] === "-"
 && info.engines[2] === "-" && info.engines[5] === "-" && info.engines[6] === "TRIO" && info.engines[7] === "-" && info.engines[8] === "-" && info.engines[9] === "PHYS" && info.engines[10] === "DRUM" && info.engines[11] === "-" && info.pcount === 119 && info.pe0 === 111 && info.engines[4] === "-",
    "editor: INFO");
  let descs = 0;
  for (let i = 0; i < info.pcount; i++) if (E.parse[E.CMD.DESC](await rq(E.req.desc(0, i))).label) descs++;
  ok(descs === info.pcount-8, "editor: DESC for every parameter");
  {
    for(const id of [33,34,35,36,45,46,47,48]){
      const d=E.parse[E.CMD.DESC](await rq(E.req.desc(0,id)));
      const r=E.parse[E.CMD.SET](await rq(E.req.set(0,id,127)));
      ok(!d.label && r.value===0,"editor: removed effect parameter is inert "+id);
    }
  }
  {
    /* the modulation matrix (core.h P_M1SRC..P_M4AMT = 49..60, just before P_E0 61): SRC / DST / AMT x 4, the
       DST names (21: more than 16) over DESC, every slot OFF after a factory preset (ui.c apply_preset_to) */
    const md = [];
    for (let i = 49; i < 61; i++) md.push(E.parse[E.CMD.DESC](await rq(E.req.desc(0, i))));
    ok(md.map((d) => d.label).join() === "SRC1,DST1,AMT1,SRC2,DST2,AMT2,SRC3,DST3,AMT3,SRC4,DST4,AMT4"
      && md[0].names.join() === "OFF,LFO,ENV,VEL,KEY,RAND,MODW,AT,EXPR,S&H,SLEW" && md[1].names.length === 21
      && md[1].names[11] === "VIB" && md[1].names[19] === "E8" && md[1].names[20] === "DEPTH" && md[2].min === -64 && md[2].max === 63 && md.every((d) => d.def === 0),
      "editor: matrix parameters 49..60 over DESC (21 DST names)");
    await rq(E.req.set(0, 52, 1));
    await rq(E.req.set(0, 53, 12));
    await rq(E.req.set(0, 54, -30));
    const on = E.parse[E.CMD.DUMP](await rq(E.req.dump()), info);
    await rq(E.req.preset(6, 2));
    const off = E.parse[E.CMD.DUMP](await rq(E.req.dump()), info);
    ok(on.p[52] === 1 && on.p[53] === 12 && on.p[54] === -30 && off.p.slice(49, 61).every((v) => v === 0),
      "editor: a factory preset turns every matrix slot off");
  }
  {
    /* the chord keys (core.h P_CHRD, P_VOIC = 81, 82, just before P_E0 83): the track's, a factory preset keeps them */
    const c0 = E.parse[E.CMD.DESC](await rq(E.req.desc(0, 81)));
    const c1 = E.parse[E.CMD.DESC](await rq(E.req.desc(0, 82)));
    ok(c0.label === "CHRD" && c0.names.join() === "OFF,DIA3,DIA7,MAJ,MIN,DOM7,MAJ7,MIN7,SUS4,POW,SUS2,7SUS4,ADD9,MAJ6,2NDS,4THS,5THS" && c0.def === 0 &&
       c1.label === "VOIC" && c1.names.join() === "CLOSE,OPEN,INV1,INV2,+OCT" && c1.def === 0,
      "editor: the chord keys 81, 82 over DESC");
    await rq(E.req.set(0, 81, 2));
    await rq(E.req.set(0, 82, 4));
    await rq(E.req.preset(6, 3));
    const kept = E.parse[E.CMD.DUMP](await rq(E.req.dump()), info);
    ok(kept.p[81] === 2 && kept.p[82] === 4 && kept.preset === 3, "editor: a factory preset keeps CHRD and VOIC (the track's)");
    await rq(E.req.set(0, 81, 0));
    await rq(E.req.set(0, 82, 0));
  }
  ok(E.CMD.SONG === 33 && E.CMD.UI_STATE === 34 && E.CMD.FAV_SET === 38, "editor: preferences preserve the existing SONG command");
  const baseInfo = [116,101,115,116,0, 0, 69, 27, 64, 61, 4];
  const untagged = E.parse[E.CMD.INFO]([...baseInfo, 15]);
  ok(!untagged.chainRows && !untagged.uiCaps, "editor: an untagged PR capability cannot masquerade as SONG or preferences");
  const oldSong = E.parse[E.CMD.INFO]([...baseInfo, 16]);
  ok(oldSong.chainRows === 16 && !oldSong.uiCaps, "editor: existing SONG firmware remains compatible without preference probes");
  const tagged = E.parse[E.CMD.INFO]([...baseInfo, 16, 0x55, 1, 11]);
  ok(tagged.chainRows === 16 && tagged.uiCaps === 11, "editor: tagged preference extension advertises its supported controls");
  const pending = E.parse[E.CMD.FAV_SET]([4, 0, 0, 64, 1]);
  ok(pending.rc === 4 && pending.on && pending.engine === 0, "editor: queued favorite response is applied while waiting for STOP");
  const names = [];
  for (let e = 0; e < info.nengines; e++) names.push(E.parse[E.CMD.NAMES](await rq(E.req.names(e))).names);
  const cut = E.parse[E.CMD.NAMES]([15, 4, 65, 0, 66, 0, 67]);   /* 0.11: CZ-1's names overran the 600-byte reply */
  ok(cut.names.join() === "A,B,PRESET 3,PRESET 4" && !cut.titles.length, "editor: a NAMES reply cut short keeps its whole names");
  let prefs = await E.readDevicePreferences(rq, info, names);
  ok(info.uiCaps === 57 && prefs.palettes.length === 8 && prefs.palettes[0] === "MONO" && prefs.palettes.includes("HI-CON"),
     "editor: preference capabilities (palette, favorites) and palette names");
  for(const [id,key,value] of [[4,"click",2],[5,"clickLevel",0],[6,"countin",2],[7,"preview",1],[8,"chordAdd",1]]) {
    const changed=E.parse[E.CMD.UI_SET](await rq(E.req.uiSet(id,value)));
    ok(changed.rc===0 && changed[key]===value,`recording preference ${key} round trip`);
    const invalid=E.parse[E.CMD.UI_SET](await rq(E.req.uiSet(id,id<=6?3:2)));
    ok(invalid.rc===1 && invalid[key]===value,`recording preference ${key} rejects invalid values`);
  }
  ok(!(E.parse[E.CMD.UI_STATE]([25,0,127,127,0,0,0,0,0,0,0,0,0]).caps&16),"recording preferences require a complete state suffix");
  const pal = E.parse[E.CMD.UI_SET](await rq(E.req.uiSet(0, 2)));
  ok(pal.rc === 0 && pal.palette === 2, "editor: display preference 0 (palette) round trip");
  ok(E.parse[E.CMD.UI_SET](await rq(E.req.uiSet(0, 8))).rc === 1, "editor: out-of-range palette refused");
  ok(E.parse[E.CMD.UI_SET](await rq(E.req.uiSet(1, 1))).rc === 2, "editor: the retired font weight answers not supported");
  ok(E.parse[E.CMD.FAV_SET](await rq(E.req.favSet(info.namespace.general, 31, true))).rc === 1, "editor: empty user slot cannot be favorited");
  await rq(E.req.favSet(6, 0, true));
  await rq(E.req.uiSet(3, 1));
  prefs = await E.readDevicePreferences(rq, info, names, prefs);
  ok(E.devicePresetRows(info, names, prefs).length === 1 && prefs.favorites[6][0], "editor: favorites filter follows device state");
  m.state.favorites[6][0] = false; m.state.favorites[19][0] = true;
  prefs = await E.readDevicePreferences(rq, info, names, prefs);
  ok(!prefs.favorites[6][0] && prefs.favorites[19][0], "editor: panel-side favorite changes refresh");
  await rq(E.req.upStore(31, "FAVORITE"));
  await rq(E.req.favSet(info.namespace.general, 31, true));
  prefs = await E.readDevicePreferences(rq, info, names, prefs);
  ok(E.devicePresetRows(info, names, prefs).some((r) => r.user && r.preset === 31), "editor: saved user slot appears as favorite");
  await rq(E.req.upStore(31, "RENAMED"));
  prefs = await E.readDevicePreferences(rq, info, names, prefs);
  ok(prefs.favorites[info.namespace.general][31] && prefs.slots.slots[31].name === "RENAMED", "editor: overwrite retains star and refreshes name");
  await rq(E.req.upErase(31));
  prefs = await E.readDevicePreferences(rq, info, names, prefs);
  ok(!prefs.favorites[info.namespace.general][31] && !E.devicePresetRows(info, names, prefs).some((r) => r.user), "editor: erased slot disappears and loses star");
  {   /* the lists in the device's order (engines.c ENGINE_ORDER): FM6 first (second until the PROPHET was retired,
       2026-10-22), ORACLE after it (2026-10-29), DRUM last, "-" never; the numbers stay */
    const shown = E.engineOrder(info.engines).map((i) => info.engines[i]);
    ok(shown.join() === "FM6,ORACLE,TRIO,PHYS,DRUM" &&
       E.engineOrder(info.engines)[0] === 12 && E.engineOrder(info.engines).at(-1) === 10,
       "editor: engines listed FM6 first, DRUM last (indices kept)");
    ok(E.engineOrder(["ANALOG", "X", "-", "DRUM", "FM6"]).join() === "0,4,3,1", "editor: an unknown engine follows the known ones");
    m.state.favorites[10][0] = m.state.favorites[12][0] = true;
    await rq(E.req.uiSet(3, 0));
    prefs = await E.readDevicePreferences(rq, info, names, prefs);
    const rows = E.devicePresetRows(info, names, prefs).filter((r) => !r.user), eng = [...new Set(rows.map((r) => r.engine))];
    ok(eng[0] === 12 && eng[eng.length - 1] === 10, "editor: device presets in the device's engine order");
  }
  const none = await E.readDevicePreferences(() => { throw new Error("unexpected request"); }, { uiCaps: 0 }, []);
  ok(none === null, "editor: old firmware receives no unsupported preference requests");
  await rq(E.req.uiSet(3, 0));
  const scale = E.parse[E.CMD.DESC](await rq(E.req.desc(0, 26)));
  const scaleNames = JSON.parse(readFileSync(new URL("../assets/scales/catalog.json", import.meta.url), "utf8")).map(s => s.name);
  ok(scale.label === "SCL" && scale.max === scaleNames.length - 1 && eq(scale.names, scaleNames), "editor: full microtonal scale catalogue exposed");
  const scaleSet = E.parse[E.CMD.SET](await rq(E.req.set(0, scale.id, scaleNames.length - 1)));
  ok(scaleSet.value === scaleNames.length - 1, "editor: new scale selection is not clamped to the old range");
  await rq(E.req.set(0, scale.id, scaleNames.indexOf("53EDO")));
  const degree = E.parse[E.CMD.DESC](await rq(E.req.desc(0, 83)));
  const degreeSet = E.parse[E.CMD.SET](await rq(E.req.set(0, 83, 53)));
  ok(degree.max === 53 && degreeSet.value === 53, "editor: MPC degree range follows the selected microtonal scale");
  await rq(E.req.set(0, scale.id, 1));
  const smallDegree = E.parse[E.CMD.DESC](await rq(E.req.desc(0, 83)));
  const smallValue = E.parse[E.CMD.GET](await rq(E.req.get(0, 83)));
  ok(smallDegree.max === 7 && smallValue.value === 7, "editor: changing to a smaller scale clamps MPC degree");
  const dump = E.parse[E.CMD.DUMP](await rq(E.req.dump()), info);
  ok(dump.p.length === info.pcount && dump.g.length === info.gcount, "editor: DUMP");
  const set = E.parse[E.CMD.SET](await rq(E.req.set(0, 3, 500)));
  ok(set.value === 127, "editor: SET clamps to the range");
  {
    /* ROUT keeps id 14; the device workload setting is appended at 41. */
    const rd = E.parse[E.CMD.DESC](await rq(E.req.desc(1, 14)));
    const r1 = E.parse[E.CMD.SET](await rq(E.req.set(1, 14, 5)));
    const r0 = E.parse[E.CMD.SET](await rq(E.req.set(1, 14, 0)));
    ok(rd.label === "ROUT" && rd.def === 0 && eq(rd.names, ["CH1-4", "SEL", "CH5-8", "CH9-12", "CH13-16"]) && r1.value === 4 && r0.value === 0 && info.gcount === 42,
      "editor: MIDI IN routing (ROUT four-channel ranges / SEL, global id 14)");
  }
  {
    const d=E.parse[E.CMD.DESC](await rq(E.req.desc(1,41)));
    await rq(E.req.set(1,41,24));await rq(E.req.project(1,0));
    await rq(E.req.set(1,41,32));await rq(E.req.project(0,0));
    const r=E.parse[E.CMD.GET](await rq(E.req.get(1,41)));
    ok(d.label==="BUDGET" && d.min===8 && d.max===32 && r.value===32,"editor: device workload budget survives project loads");
    await rq(E.req.set(1,41,16));
  }
  {
    {   /* global 4: PPQN since it left the reserved ids (24 48 4 8 12; the device's, kept through project loads) */
      const d=E.parse[E.CMD.DESC](await rq(E.req.desc(1,4)));
      const r=E.parse[E.CMD.SET](await rq(E.req.set(1,4,1)));
      ok(d.label==="PPQN" && d.min===0 && d.max===4 && d.names[1]==="48" && r.value===1,"editor: global 4 is PPQN, 0..4 (24 48 4 8 12)");
      await rq(E.req.set(1,4,0));
    }
    for(const id of [5,6,7,8,9,10,11,24,25,26]){
      const d=E.parse[E.CMD.DESC](await rq(E.req.desc(1,id)));
      const r=E.parse[E.CMD.SET](await rq(E.req.set(1,id,127)));
      ok(!d.label && r.value===0,"editor: removed global effect parameter is inert "+id);
    }
  }
  const st = E.parse[E.CMD.STEP_SET](await rq(E.req.stepSet(5, { n: 2, notes: [60, 64], time: 0, flags: 1, vel: 100 })));
  ok(st.n === 2 && st.notes[1] === 64 && st.vel === 100, "editor: STEP_SET");
  const pj = E.parse[E.CMD.PROJECT](await rq(E.req.project(1, 2), { timeout: 4000, retries: 0 }));
  ok(pj.used === 1, "editor: PROJECT save");
  {
    const desc = E.parse[E.CMD.DESC](await rq(E.req.desc(1, 21)));
    const set = E.parse[E.CMD.SET](await rq(E.req.set(1, 21, 432)));
    await rq(E.req.project(0, 2));
    const got = E.parse[E.CMD.GET](await rq(E.req.get(1, 21)));
    ok(desc.label === "A4" && desc.unit === "Hz" && desc.min === 400 && desc.max === 480 &&
       set.value === 432 && got.value === 432, "editor: A4=432 Hz is independent of project loads");
  }
  /* sample upload as smpUpload() does it */
  const s = Int16Array.from({ length: 3000 }, (_, i) => Math.round(8000 * Math.sin(i / 7)));
  const { hdr, data } = E.buildSlot("test", [{ s, root: 60 }]);
  let rc = E.parse[E.CMD.SMP_BEGIN](await rq(E.req.smpBegin(1), { timeout: 1000, retries: 0 })).rc;
  for (let off = 0; off < data.length && !rc; off += 256) {
    rc = E.parse[E.CMD.SMP_WRITE](await rq(E.req.smpWrite(1, E.SMP.DATA_OFF + off, data.subarray(off, off + 256)), { timeout: 1000 })).rc;
  }
  rc = rc || E.parse[E.CMD.SMP_END](await rq(E.req.smpEnd(1, hdr), { timeout: 2000, retries: 0 })).rc;
  const si = E.parse[E.CMD.SMP_INFO](await rq(E.req.smpInfo()));
  ok(rc === 0 && si.slots[1].zones === 1 && si.slots[1].name === "TEST", "editor: sample upload (CRC checked by the mock)");
  /* a device that never answers */
  const dead = new E.Link(() => {}, { timeout: 30 });
  const err = await dead.request(E.req.info(), { retries: 1 }).then(() => null, (e) => e.message);
  ok(/^timeout/.test(err || ""), "editor: no reply -> timeout after the retries");
  link.close();
  m.stop();
}

async function editorSamplePresets() {
 const {rq,done}=attachMock();const info=E.parse[E.CMD.INFO](await rq(E.req.info()));
 ok([4,7,8,13,14].every(i=>info.engines[i]==="-" && !E.engineOrder(info.engines).includes(i)),"editor: SAMPLE, GRAIN and SLICE removed; other engine IDs kept");done();
}

/* the mock's tables == the firmware's (build/host/desc.json from tests/descdump.c, written by run_tests.sh):
   parameter descriptors, engines (titles, EDIT, presets), power-on sounds */
function mockTables() {
  {
    const m0 = E.makeMockDevice({ auto: false }), ph = m0.tables.ENG[9], dr = m0.tables.ENG[10];
    m0.stop();
    ok([2,5,7,11].every((i) => m0.tables.ENG[i].name === "-" && !m0.tables.ENG[i].presets.length),
       "editor: PHASE, VOICE, WHEEL and NOISE retired with their original IDs reserved");
    ok(dr.name === "DRUM" && dr.edit.map((d) => d.label).join() === "KIT,TUNE,TONE,DECY,SNAP,ACC,KICK,DRV" &&
       dr.edit[0].names.join() === "808,909" && dr.edit[0].min === 4 && dr.edit[0].max === 5 && dr.presets.length === 2 && dr.presets[0].name === "808 KIT" && dr.presets[1].name === "909 KIT",
       "editor: DRUM engine 10 (KIT TUNE TONE DECY SNAP ACC KICK DRV, KIT 808), 808 and 909 kits");
    ok(m0.tables.ENG[3].name === "-" && !m0.tables.ENG[3].presets.length, "editor: SID removed, its ID 3 reserved");
  }
  const dj = join(HERE, "../build/host/desc.json");
  if (!existsSync(dj)) { console.log("editor: mock tables == firmware (no build/host/desc.json)        skip"); return; }
  const fw = JSON.parse(readFileSync(dj, "utf8"));
  const m = E.makeMockDevice({ auto: false }), T = m.tables;
  m.stop();
  const norm = (d) => ({ label: d.label, fmt: d.fmt, min: d.min, max: d.max, def: d.def, names: d.names || null, unit: d.unit || "" });
  const diffs = [];
  const cmp = (what, a, b) => { if (JSON.stringify(a) !== JSON.stringify(b)) diffs.push(`${what}: mock ${JSON.stringify(a)} != firmware ${JSON.stringify(b)}`); };
  for (const k of ["P_COUNT", "G_COUNT", "NSTEP", "P_E0", "G_ENGSEL", "P_RESERVED45", "NTRK"]) cmp(k, T[k], fw[k]);
  cmp("TP length", T.TP.length, fw.TP.length);
  fw.TP.forEach((d, i) => cmp(`TP[${i}]`, T.TP[i] && norm(T.TP[i]), d));
  cmp("GP length", T.GP.length, fw.GP.length);
  fw.GP.forEach((d, i) => cmp(`GP[${i}]`, T.GP[i] && norm(T.GP[i]), d));
  cmp("engines", T.ENG.map((e) => e.name), fw.ENG.map((e) => e.name));
  cmp("engine order (ENGINE_ORDER)", E.engineOrder(fw.ENG.map(e=>e.name)).map(i=>fw.ENG[i].name), fw.ORDER);
  fw.ENG.forEach((fe, i) => {
    const me = T.ENG[i];
    if (!me) return;
    cmp(`${fe.name} titles`, me.titles, fe.titles);
    fe.edit.forEach((d, k) => cmp(`${fe.name} edit[${k}]`, norm(me.edit[k]), d));
    cmp(`${fe.name} presets`, me.presets.map((p) => p.name), fe.presets.map((p) => p.name));
    fe.presets.forEach((p, k) => {
      const mp = me.presets[k];
      if (mp) cmp(`${fe.name} ${p.name}`, { e: mp.e, env: mp.env, mono: mp.mono }, { e: p.e, env: p.env, mono: p.mono });
    });
  });
  const m2 = E.makeMockDevice({ auto: false });   /* the mock's power-on sounds: its parts 1..4 */
  cmp("power-on sounds", m2.state.tracks.map((t) => [t.engine, t.preset]), fw.TRK_DEF);
  m2.stop();
  cmp("firmware: G_ENGSEL names == engine names", fw.GP[fw.G_ENGSEL].names, fw.ENG.map((e) => e.name));
  cmp("FM6 patches (init, factory, bank size)", T.FM6, fw.FM6);
  cmp("DRUM grid: the lanes' GM notes", [...E.LANE_NOTE], fw.LANE_NOTE);
  cmp("DRUM grid: the lane of GM 35..81", E.LANE_OF, fw.LANE_OF);
  diffs.slice(0, 20).forEach((d) => console.log("  " + d));
  ok(!diffs.length, `editor: mock tables == firmware (${diffs.length} differences)`);
  /* #31: percent values as the firmware formats them (param_format), SWG 0..100 shows its value */
  const pd = (fw.PCT || []).filter(([sc, i, v, , txt]) => E.fmtValue((sc ? T.GP : T.TP)[i], v)[0] !== txt);   /* [scope, index, value, max, text] */
  pd.slice(0, 5).forEach((x) => console.log("  PCT " + JSON.stringify(x)));
  ok(fw.PCT && fw.PCT.length && !pd.length, `editor: percent values == firmware (${fw.PCT ? fw.PCT.length : 0} values)`);
  const swg = [T.TP, T.GP].flatMap((tb) => tb.filter((d) => d.label === "SWG"));
  ok(swg.length === 3 && swg.every((d) => E.fmtValue(d, 100)[0] === "100" && E.fmtValue(d, 50)[0] === "50") &&
     E.fmtValue({ fmt: swg[0].fmt, min: 0, max: 127 }, 127)[0] === "100" && E.fmtValue({ fmt: swg[0].fmt, min: 0, max: 127 }, 64)[0] === "50",
     "editor: SWG 100 shows 100 % (not 79), 0..127 percents unchanged");
}

/* ------------------------------------------------------------------ DIGITAL retired --- */
/* DIGITAL (engine 1, four-operator FM) was replaced by FM6; the firmware's converter (src/fm4_convert.c) is gone since 2.0,
   the editor keeps converting library files. The editor's conversion == the last firmware's (tests/fm4_reference.json:
   its presets and 48 sounds, from build/host/desc.json "FM4" of 1.1), engine 1 is "-" with no presets, G_ENGSEL 1 and
   PRESET 1 k load the converted sound (FM6, its own patch), library files of DIGITAL sounds (91, 89 and 69 parameters,
   single-patch files too) import as FM6 with the converted patch, a converted sound put to the device keeps its
   DIGITAL values in an engine 1 slot (UP_LOAD converts it), the device's DIGITAL slot reads back as FM6 */
async function editorFm4() {
  const dj = join(HERE, "../tests/fm4_reference.json");
  if (existsSync(dj)) {
    const fw = JSON.parse(readFileSync(dj, "utf8"));
    let bad = 0;
    for (const c of fw.cases) {
      const r = E.FM4.convert(c.p, c.p.length - 8);
      if (r.preset !== c.preset || !eq(r.p, c.out) || !eq(Array.from(r.voice), c.voice)) {
        if (bad++ < 3) console.log("  FM4: E", js(c.p.slice(92)), "voice", js(Array.from(r.voice).map((x, i) => (x !== c.voice[i] ? `${i}:${x}/${c.voice[i]}` : "")).filter(Boolean)));
      }
    }
    ok(fw.cases.length === 48 && !bad, `DIGITAL -> FM6: the editor's conversion == the firmware's (${fw.cases.length} sounds, ${bad} differ)`);
    ok(eq(E.FM4.TO_FM6, fw.to_fm6) && fw.presets.length === E.FM4.PRESETS.length && fw.presets.every((p, k) => {
      const q = E.FM4.PRESETS[k];
      return q.name === p.name && eq(q.e, p.e) && eq(q.env, p.env) && q.fenv === p.fenv && q.mono === p.mono;
    }), "DIGITAL -> FM6: its presets and the FM6 presets covering them == the firmware's");
  } else {
    console.log("DIGITAL -> FM6: == the firmware's (no tests/fm4_reference.json)    skip");
  }
  const { m, rq, done } = attachMock({});
  const C = E.CMD;
  const info = E.parse[C.INFO](await rq(E.req.info()));
  const n1 = E.parse[C.NAMES](await rq(E.req.names(1)));
  ok(info.engines[1] === "-" && !n1.names.length && n1.titles.join() === "-,-", "DIGITAL retired: engine 1 reserved (\"-\", no presets)");
  const pdesc = [];
  for (let i = 0; i < info.pcount; i++) pdesc.push(E.parse[C.DESC](await rq(E.req.desc(0, i))));
  const keys = E.paramKeys(pdesc, info.pe0, info.pcount);
  const fm6Of = async () => E.parse[C.FM6_GET](await rq(E.req.fm6Get(0, 0))).packed;
  /* the device no longer converts (2.0): engine 1 asked for is engine 1, retired, silent */
  await rq(E.req.set(1, 20, 1));
  let d = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(d.engine === 1 && d.preset === 0, "DIGITAL retired: SET G_ENGSEL 1 -> engine 1 as asked (silent), no conversion");
  await rq(E.req.preset(1, 5));
  d = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(d.engine === 1 && d.preset === 0, "DIGITAL retired: PRESET 1 5 -> engine 1, no presets, no conversion");
  /* library files of DIGITAL sounds: today's 92 parameters, 89 (P_E0 81), 69 (P_E0 61, no OP ENV) */
  const base = Array.from({ length: 92 }, (_, i) => (i < 84 ? pdesc[i].def : 0));
  const pad = E.FM4.presetValues(base.slice(), 5, 84);
  pad[61] = 20; pad[64] = 100;                      /* op 1 ATK, LVL: an OP ENV edit */
  const keys89 = [...keys.slice(0, 81), ...keys.slice(info.pe0)], keys69 = [...keys.slice(0, 61), ...keys.slice(info.pe0)];
  const p89 = [...pad.slice(0, 81), ...pad.slice(84)], p69 = [...pad.slice(0, 61), ...pad.slice(84)];
  const engines = info.engines.map((n, i) => (i === 1 ? "DIGITAL" : n));   /* (the files' firmware had DIGITAL) */
  const file = (pc, labels, p) => ({ format: "felucca-library", version: 1, kind: "library", pCount: pc, pE0: pc - 8, paramLabels: labels,
    engines, patches: [{ name: "OLD PAD", engine: 1, engineName: "DIGITAL", params: p, pattern: null, tags: [] }] });
  const ctx = { keys, engines: info.engines, pe0: info.pe0 };
  const r91 = E.readLibraryFile(file(92, [...keys.slice(0,84),...keys.slice(info.pe0)], pad), ctx).patches[0];
  const r89 = E.readLibraryFile(file(89, keys89, p89), ctx).patches[0];
  const r69 = E.readLibraryFile(file(69, keys69, p69), ctx).patches[0];
  const one = E.readLibraryFile({ format: "felucca-patch", version: 1, engine: 1, engineName: "DIGITAL", p: p89 }, ctx).patches[0];
  const conv = (p) => E.FM4.convert(p, 84);
  const flat = pad.slice(); for (let i = 61; i <= 80; i++) flat[i] = i % 5 === 3 || i % 5 === 0 ? 127 : 0;   /* (61: ATK) */
  const isFm6 = (r, p) => r && r.engine === 12 && r.engineName === "FM6" && eq(r.fm6, E.FM6.pack(conv(p).voice)) &&
    eq([...r.p.slice(0,84),...r.p.slice(info.pe0)].map(v=>v??0), conv(p).p.map(v=>v??0));
  ok(isFm6(r91, pad), "library file: a DIGITAL patch (92 parameters) imports as FM6 with the converted patch");
  ok(isFm6(r89, pad.map((v, i) => (i >= 81 && i <= 83 ? null : v))) && isFm6(one, pad.map((v, i) => (i >= 81 && i <= 83 ? null : v))),
    "library file: .. of 89 parameters (labelled, and a single-patch file): the OP ENV edit carried");
  ok(isFm6(r69, flat.map((v, i) => (i >= 61 && i <= 83 ? null : v))), "library file: .. of 69 parameters (no OP ENV then: the defaults)");
  const back = E.readLibraryFile(JSON.parse(js(E.libraryFile("library", [r91], ctx))), ctx).patches[0];
  ok(eq(back.fm6, r91.fm6) && eq(back.fm4, r91.fm4) && back.engineName === "FM6", "library file: the converted patch and its DIGITAL values round trip");
  /* a library stored on DIGITAL firmware, then a device without it: libAdopt converts its DIGITAL sounds (the layout
     changed or not), the others keep their engine */
  {
    const adopt = html.slice(html.indexOf("async function libAdopt(d)"), html.indexOf("const engineOk"));
    const L = vm.runInNewContext(proto + `
      let lib = [], libMeta = {}; const written = [];
      const store = { setMeta: async () => {} }, renderLib = () => {};
      async function libWrite(a) { written.push(...a); }
      ${adopt}
      ;({ libAdopt, set: (l, m) => { lib = l; libMeta = m; written.length = 0; }, lib: () => lib, written: () => written })`,
    { setTimeout, clearTimeout, setInterval, clearInterval, console });
    const dv = { keys, info: { engines: info.engines, pe0: info.pe0 } };
    const entry = () => [{ id: "a", name: "OLD PAD", engine: 1, engineName: "DIGITAL", p: pad.slice(), pattern: null, tags: ["x"],
      created: "2026-01-01T00:00:00.000Z", modified: "2026-01-01T00:00:00.000Z" },
      { id: "b", name: "BASS", engine: 0, engineName: info.engines[0], p: base.slice(), pattern: null, tags: [] }];
    L.set(entry(), { keys:[...keys.slice(0,84),...keys.slice(info.pe0)], engines });
    await L.libAdopt(dv);
    const [a1, b1] = L.lib();
    ok(isFm6(a1, pad) && a1.id === "a" && eq([...a1.fm4.slice(0,84),...a1.fm4.slice(info.pe0)], pad) && a1.tags.join() === "x" && b1.engine === 0 &&
      L.written().includes(a1), "library: libAdopt on a device without DIGITAL converts its DIGITAL sounds to FM6");
    L.set(entry().map(p=>({...p,p:[...p.p.slice(0,84),...Array(info.pe0 - 84).fill(null),...p.p.slice(84)]})), { keys, engines: info.engines });       /* (adopted before: the layout is the device's already) */
    await L.libAdopt(dv);
    ok(isFm6(L.lib()[0], pad) && L.written().length === 1, "library: .. also when the layout is unchanged (only those written)");
  }
  /* put to the device: its DIGITAL values as engine 1 (kept; the device loads it as engine 1, silent) */
  let rc = await E.bank.put(rq, 9, { ...r91, engine: 1, p: r91.fm4 });
  const u = await E.bank.get(rq, info, 9);
  await rq(E.req.upLoad(9));
  d = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(rc === 0 && u.engine === 1 && eq([...u.p.slice(0,84),...u.p.slice(info.pe0)], pad) && d.engine === 1,
    "device slot of a DIGITAL sound (engine 1, its values kept): UP_LOAD loads engine 1 (retired, silent)");
  done();
}

/* ------------------------------------- editor protocol v2: librarian + live --- */
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const js = (x) => JSON.stringify(x);
/* a mock + Link pair; counts frames sent per cmd and timeouts reported */
/* opt.watchMs: the WATCH window on the stopped clock (clock.advance moves it, done() lets it run again) */
function attachMock(opt = {}, linkOpt = {}) {
  if (opt.watchMs) clock.stop();
  const m = E.makeMockDevice({ auto: false, ...opt });
  const inp = [...m.access.inputs.values()][0], out = [...m.access.outputs.values()][0];
  const sent = {}, ev = { timeouts: 0, unknown: [], pushes: [] };
  const link = new E.Link((d) => { sent[d[4]] = (sent[d[4]] || 0) + 1; out.send(d); }, {
    timeout: 300, onTimeout: () => ev.timeouts++, onUnknown: (f) => ev.unknown.push(f),
    onPush: (f) => ev.pushes.push({ ...f, pending: link.cur ? link.cur.cmd : 0 }), ...linkOpt });
  inp.onmidimessage = (e) => link.receive(e.data);
  const rq = (r, o) => link.request(r, o);
  return { m, link, rq, sent, ev, done: () => { link.close(); m.stop(); if (opt.watchMs) clock.run(); } };
}
const emptyStep = { n: 0, notes: [0, 0, 0, 0], time: 2, flags: 0, vel: 0 };

async function trackEffects() {
  const {rq,done}=attachMock({});
  try {
    const info=E.parse[E.CMD.INFO](await rq(E.req.info()));
    await rq(E.req.preset(12,0));
    const fx=[1,80,30,71,6,95,55,65,8,105,88,99];
    for(let i=0;i<fx.length;i++)await rq(E.req.set(0,96+i,fx[i]));
    const cap=(await E.capturePatch(rq,info,"DRY PATCH")).patch;
    ok(eq(cap.p.slice(96,108),[0,0,60,64,0,0,60,64,0,0,60,64]),"FX: librarian capture excludes the track's chain");
    await E.bank.store(rq,30,"DRY PATCH");
    const stored=await E.bank.get(rq,info,30);
    ok(eq(stored.p.slice(96,108),cap.p.slice(96,108)),"FX: device preset store uses dry insert defaults");
    await rq(E.req.preset(3,1));await E.bank.load(rq,30);await E.auditionPatch(rq,info,cap);
    const dump=E.parse[E.CMD.DUMP](await rq(E.req.dump()),info);
    ok(eq(dump.p.slice(96,108),fx),"FX: factory, user and librarian sound loads preserve all three track slots");
    const common={step:0,param:112,value:63},native={step:0,param:112,value:(3<<8)|80};
    await rq(E.req.motion(0,3,common));let m=E.parse[E.CMD.MOTION](await rq(E.req.motion(0,3,native)));
    ok(m.count===2,"motion: native and common events sharing ID 112 coexist");
    m=E.parse[E.CMD.MOTION](await rq(E.req.motion(0,4,{...common,typed:true})));
    ok(m.count===1&&m.events[0].value===native.value,"motion: typed common deletion preserves the native event");
    await rq(E.req.motion(0,3,common));m=E.parse[E.CMD.MOTION](await rq(E.req.motion(0,4,{...native,typed:true})));
    ok(m.count===1&&m.events[0].value===common.value,"motion: typed native deletion preserves the common event");
  } finally {done();}
}

async function editorLibrarian() {
  const { m, rq, done } = attachMock({});
  const C = E.CMD;
  const info = E.parse[C.INFO](await rq(E.req.info()));
  const pdesc = [];
  for (let i = 0; i < info.pcount; i++) pdesc.push(E.parse[C.DESC](await rq(E.req.desc(0, i))));
  const keys = E.paramKeys(pdesc, info.pe0, info.pcount);
  ok(keys[6] === "PIT" && keys[13] === "PIT#2" && keys[info.pe0] === "E0" && new Set(keys).size === keys.length, "librarian: parameter keys unique (label#n, E0..E7)");

  const b = await E.bank.list(rq);
  ok(b.total === 64 && b.slots.length === 64 && b.slots[1].used && b.slots[1].name === "GLASS BELL" && !b.slots[3].used
    && b.slots[63].slot === 63, "librarian: UP_LIST, 64 slots in 4 frames");

  await rq(E.req.preset(6, 0));                  /* TRIO FAT BASS on the ACID steps (SID SAW BASS until SID was removed) */
  const cap = (await E.capturePatch(rq, info, "acid test")).patch;
  ok(cap.engine === 6 && cap.p.length === info.pcount && cap.pattern && cap.pattern[0][0] === 45 && cap.pattern[0][1] === 1,
    "librarian: capture = DUMP + first 16 steps");
  let rc = await E.bank.put(rq, 10, cap);
  const g = await E.bank.get(rq, info, 10);
  ok(rc === 0 && g.used && g.name === "acid test" && g.engine === 6 && eq(g.p, cap.p) && js(g.pattern) === js(cap.pattern),
    "librarian: UP_PUT -> UP_GET round trip");
  const bad = E.parse[C.UP_PUT](await rq(E.req.upPut(64, cap), { timeout: 2500, retries: 0 }));
  ok(bad.rc === 1, "librarian: UP_PUT to a slot past the bank -> rc 1");
  ok(E.upName("") === "PATCH" && E.upName("abcdefghijklmnop") === "abcdefghijkl" && E.upName("Bäss") === "Bss", "librarian: device names (ASCII, 1..12)");

  await rq(E.req.set(0, 1, 33));
  rc = await E.bank.store(rq, 11, "STORED");
  const g2 = await E.bank.get(rq, info, 11);
  const d1 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(rc === 0 && g2.name === "STORED" && g2.engine === d1.engine && eq(g2.p, d1.p) && g2.p[1] === 33, "librarian: UP_STORE keeps the current sound");

  /* another engine, an empty sequencer, then UP_LOAD brings the sound back, not the stored pattern */
  await rq(E.req.preset(2, 0));
  for (let i = 0; i < info.nstep; i++) await rq(E.req.stepSet(i, emptyStep));
  await rq(E.req.set(0, 17, 3));                 /* the track's own: ARP MODE */
  rc = await E.bank.load(rq, 10);
  const d2 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  const st = [];
  for (let i = 0; i < 16; i++) st.push(E.parse[C.STEP_GET](await rq(E.req.stepGet(i))));
  ok(rc === 0 && d2.engine === 6 && eq(d2.p.filter((_, i) => i !== 17), cap.p.filter((_, i) => i !== 17)) && d2.p[17] === 3
    && st.every((x) => !x.n) && cap.pattern, "librarian: UP_LOAD applies the sound only (steps and the track's ARP stay)");
  await rq(E.req.set(0, 17, 0));
  for (let i = 0; i < 16; i++) await rq(E.req.stepSet(i, E.stepsFromPattern(cap.pattern)[i]));   /* (for the captures below) */

  rc = await E.bank.erase(rq, 11);
  const b2 = await E.bank.list(rq);
  const rcEmpty = await E.bank.load(rq, 11);
  ok(rc === 0 && !b2.slots[11].used && b2.slots[10].used && rcEmpty === 1, "librarian: UP_ERASE, UP_LOAD of an empty slot -> rc 1");

  /* audition: a patch that holds a pattern; the sound only, the sequence (with notes) stays */
  const bass = await E.bank.get(rq, info, 2);   /* TRIO FAT BASS, with the ACID steps */
  await rq(E.req.stepSet(20, { n: 1, notes: [50, 0, 0, 0], time: 0, flags: 0, vel: 90 }));
  await rq(E.req.set(0, 29, 24));               /* the track's own: LEN 24, ARP MODE 2 */
  await rq(E.req.set(0, 17, 2));
  await rq(E.req.set(0, 81, 1));                /* CHRD DIA3: the track's too */
  const seqBefore = [];
  for (let i = 0; i < 24; i++) seqBefore.push(E.parse[C.STEP_GET](await rq(E.req.stepGet(i))));
  const flashBefore = js(m.state.bank);
  await E.auditionPatch(rq, info, bass, { gEng: 20 });
  const d3 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  const st3 = [];
  for (let i = 0; i < 24; i++) st3.push(E.parse[C.STEP_GET](await rq(E.req.stepGet(i))));
  const own = new Set([0, 39, 40, ...Array.from({ length: 16 }, (_, i) => 17 + i), 45, 46, 47, 48, 81, 82]);
  ok(d3.engine === bass.engine && eq(d3.p.filter((_, i) => !own.has(i)), bass.p.filter((_, i) => !own.has(i)))
    && d3.p[29] === 24 && d3.p[81] === 1 && d3.p[17] === 2 && js(st3) === js(seqBefore) && st3[20].notes[0] === 50 && js(m.state.bank) === flashBefore,
    "librarian: audition = G_ENGSEL + SETs of the sound; steps, LEN and ARP stay; no flash write");
  /* the next audition: the same rule */
  const bell = await E.bank.get(rq, info, 1);
  await E.auditionPatch(rq, info, bell, { gEng: 20 });
  const s20 = E.parse[C.STEP_GET](await rq(E.req.stepGet(20)));
  const d4 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(d4.engine === bell.engine && bell.engine === 12 && s20.notes[0] === 50 && d4.p[29] === 24 && eq(d4.p.filter((_, i) => !own.has(i)), bell.p.filter((_, i) => !own.has(i))),
    "librarian: a second audition keeps the sequence too");
  await rq(E.req.set(0, 29, 16));
  await rq(E.req.set(0, 17, 0));
  await rq(E.req.set(0, 81, 0));

  /* ties as the firmware keeps them: no note; a rest has no flags */
  const tied = [[60, 1], [61, 4], [0, 4], [0, 3], [64, 2]];
  const norm = E.patternFromSteps(E.stepsFromPattern(tied));
  rc = await E.bank.put(rq, 12, { ...cap, name: "TIES", pattern: tied });
  const g3 = await E.bank.get(rq, info, 12);
  ok(rc === 0 && js(norm.slice(0, 5)) === js([[60, 1], [0, 4], [0, 4], [0, 0], [64, 2]]) && js(g3.pattern) === js(norm),
    "librarian: pattern ties / rests normalised like the firmware");
  rc = await E.bank.store(rq, 13, "");
  ok(rc === 0 && (await E.bank.get(rq, info, 13)).name === `${info.engines[d4.engine]} 14`, "librarian: UP_STORE with no name -> automatic name");

  /* library files */
  const ctx = { keys, engines: info.engines, firmware: info.version, pe0: info.pe0 };
  const pts = [cap, { ...bass, engineName: info.engines[bass.engine], tags: ["bass", "device"] }];
  const file = JSON.parse(JSON.stringify(E.libraryFile("library", pts, ctx)));
  ok(file.format === "felucca-library" && file.version === 1 && file.pCount === 119 && file.paramLabels.length === 119 && file.paramLabels[81] === "CHRD" && file.paramLabels[82] === "VOIC" && file.paramLabels[83] === "DEG" && file.paramLabels.slice(92, 96).join() === "SYNC,TRIG,POL,SPRD" && file.engines.length === 22,
    "library file: versioned, with P_COUNT, labels and engines");
  const back = E.readLibraryFile(file, ctx);
  const oldKeys = keys.slice(); oldKeys[8] = "FX";
  const oldTiming = E.readLibraryFile({ ...file, paramLabels: oldKeys }, ctx).patches[0].p;
  ok(keys[8] === "TQNT" && keys[27] === "QNT" && oldTiming[8] === null && oldTiming[27] === cap.p[27],
    "library file: timing QNT has a separate key and preserves legacy scale QNT");
  {
    const legacyKeys=[...keys.slice(0,96),...keys.slice(111)];
    const legacyValues=[...cap.p.slice(0,96),...cap.p.slice(111)];
    for (const [i,name] of [[8,"FX"],[33,"MIX"],[34,"RATE"],[35,"CHAR"]]) {legacyKeys[i]=name;legacyValues[i]=127;}
    const mapped=E.readLibraryFile({...file,pCount:104,pE0:96,paramLabels:legacyKeys,
      patches:[{...file.patches[0],params:legacyValues}]},ctx).patches[0].p;
    ok(keys.slice(96,100).join()==="FX.TYPE,FX.MIX,FX.RATE,FX.CHAR" && mapped.slice(96,100).every(v=>v===null),
      "library file: retired effect labels never activate new FX controls");
  }
  ok(back.patches.length === 2 && !back.skipped && eq(back.patches[0].p, cap.p) && eq(back.patches[1].p, bass.p)
    && js(back.patches[1].pattern) === js(bass.pattern) && back.patches[1].tags.join() === "bass,device" && back.patches[1].engineName === "TRIO",
    "library file: write -> read round trip");
  /* a future firmware: one more parameter at id 5, engines in another order and one of them gone */
  const keys2 = [...keys.slice(0, 5), "NEW", ...keys.slice(5)];
  const eng2 = ["ANALOG", "SAMPLE", "TRIO"];
  const fut = E.readLibraryFile(file, { keys: keys2, engines: eng2 });
  const p0 = fut.patches[0].p;
  ok(fut.patches.length === 2 && p0.length === 120 && p0[5] === null && p0[6] === cap.p[5] && p0[119] === cap.p[118]
    && fut.patches[0].engine === 2 && fut.patches[1].engine === 2, "library file: other ids / engine order mapped by label and name");
  const lost = E.readLibraryFile({ ...file, patches: [{ ...file.patches[0], engineName: "WAVETABLE" }] }, ctx);
  ok(lost.patches.length === 0 && lost.skipped === 1, "library file: a patch for an unknown engine is skipped");
  const bankFile = E.libraryFile("bank", [{ ...g, engineName: "TRIO", slot: 10 }], ctx);
  ok(bankFile.kind === "bank" && bankFile.patches[0].slot === 10 && E.readLibraryFile(bankFile, ctx).patches[0].slot === 10, "library file: bank export keeps slot numbers");
  {   /* files from the 69-parameter firmware (P_E0 61): the engine's 8 land on E0..E7 (96..103), FM op ENV, the
         chord keys, the MPC degree, the lane levels, LFO 2 and SPRD stay unset */
    const p69 = [...cap.p.slice(0, 61), ...cap.p.slice(111, 119)];
    const sp = E.readLibraryFile({ format: "felucca-patch", version: 1, engine: cap.engine, engineName: info.engines[cap.engine], p: p69 }, ctx).patches[0].p;
    const keys69 = [...keys.slice(0, 61), ...keys.slice(111)];
    const lp = E.readLibraryFile({ ...file, pCount: 69, paramLabels: keys69, patches: [{ ...file.patches[0], params: p69 }] }, ctx).patches[0].p;
    const nk = E.readLibraryFile({ ...file, paramLabels: undefined, patches: [{ ...file.patches[0], params: p69 }] }, ctx).patches[0].p;
    const good = (q) => q.length === 119 && eq(q.slice(0, 61), cap.p.slice(0, 61)) && eq(q.slice(111), cap.p.slice(111)) && q.slice(61, 111).every((v) => v === null);
    ok(good(sp) && good(lp) && good(nk), "library file: 69-parameter files (patch, labelled, unlabelled) map the engine's 8 to 96..103");
  }
  {   /* files from the 89-parameter firmware (P_E0 81, before the chord keys): the engine's 8 land on 96..103, the FM
         op ENV in place, CHRD VOIC DEG and everything after them unset (left as the track has them) */
    const p89 = [...cap.p.slice(0, 81), ...cap.p.slice(111, 119)];
    const keys89 = [...keys.slice(0, 81), ...keys.slice(111)];
    const sp = E.readLibraryFile({ format: "felucca-patch", version: 1, engine: cap.engine, engineName: info.engines[cap.engine], p: p89 }, ctx).patches[0].p;
    const lp = E.readLibraryFile({ ...file, pCount: 89, pE0: 81, paramLabels: keys89, patches: [{ ...file.patches[0], params: p89 }] }, ctx).patches[0].p;
    const nk = E.readLibraryFile({ ...file, paramLabels: undefined, patches: [{ ...file.patches[0], params: p89 }] }, ctx).patches[0].p;
    const good = (q) => q.length === 119 && eq(q.slice(0, 81), cap.p.slice(0, 81)) && q.slice(81, 111).every((v) => v === null) && eq(q.slice(111), cap.p.slice(111));
    ok(keys89[81] === "E0" && good(sp) && good(lp) && good(nk),
      "library file: 89-parameter files (patch, labelled, unlabelled) map the engine's 8 to 96..103, the chord keys unset");
  }
  {   /* files from Felucca 1.0 (91 parameters, P_E0 83, before the MPC degree): E0..E7 on 96..103, DEG and everything after it unset */
    const p91 = [...cap.p.slice(0, 83), ...cap.p.slice(111, 119)];
    const keys91 = [...keys.slice(0, 83), ...keys.slice(111)];
    const lp = E.readLibraryFile({ ...file, pCount: 91, pE0: 83, paramLabels: keys91, patches: [{ ...file.patches[0], params: p91 }] }, ctx).patches[0].p;
    const nk = E.readLibraryFile({ ...file, paramLabels: undefined, patches: [{ ...file.patches[0], params: p91 }] }, ctx).patches[0].p;
    const good = (q) => q.length === 119 && eq(q.slice(0, 83), cap.p.slice(0, 83)) && q.slice(83, 111).every((v) => v === null) && eq(q.slice(111), cap.p.slice(111));
    ok(keys91[83] === "E0" && good(lp) && good(nk), "library file: Felucca 1.0 files (91 parameters) map the engine's 8 to 96..103, DEG unset");
  }
  const old = E.readLibraryFile({ format: "felucca-patch", version: 1, engine: 6, preset: 0, engineName: "TRIO", presetName: "FAT BASS", p: d2.p, steps: E.stepsFromPattern(cap.pattern) }, ctx);
  ok(old.patches.length === 1 && eq(old.patches[0].p, d2.p) && js(old.patches[0].pattern) === js(cap.pattern), "library file: reads the old \"Save to file\" format");
  let threw = false;
  try { E.readLibraryFile({ format: "something" }, ctx); } catch (e) { threw = true; }
  ok(threw, "library file: unknown format -> error");
  done();
}

/* v5: the DRUM grid. Steps carry lane hits and accents (3 bytes after vel); a user preset of a DRUM track holds a
   16-step grid (UP_GET / UP_PUT kind 1); the steps page writes them as lane names */
async function editorGrid() {
  const { m, rq, done } = attachMock({});
  const C = E.CMD;
  const info = E.parse[C.INFO](await rq(E.req.info()));
  const h = E.parseHits("kick >snare HATCL cym");
  ok(h && h.hit === (1 | 2 | 8 | 128) && h.acc === 2 && E.hitsText(h.hit, h.acc) === "KICK >SNARE HATCL BELL" &&
     E.parseHits("KICK FOO") === null && E.parseHits(" ").hit === 0, "grid: hits as text (lanes, > accent, CYM / CONGA aliases)");
  let s = E.parse[C.STEP_SET](await rq(E.req.stepSet(3, { n: 1, notes: [41, 0, 0, 0], time: 0, flags: 0, vel: 100, hit: 0x81, acc: 0x80 })));
  ok(s.hit === 0x81 && s.acc === 0x80 && s.notes[0] === 41, "grid: STEP_SET / STEP_GET carry the hits (lane 8 too)");
  s = E.parse[C.STEP_SET](await rq(E.req.stepSet(3, { n: 1, notes: [42, 0, 0, 0], time: 0, flags: 0, vel: 100 })));
  ok(s.hit === 0x81 && s.notes[0] === 42, "grid: a STEP_SET without hits (an older editor) keeps them");
  const w = E.parse[C.TRACK_STEP](await rq(E.req.trackStep(2, 4, { n: 0, notes: [0, 0, 0, 0], time: 0, flags: 0, vel: 0, hit: 0x12, acc: 0x02 })));
  ok(w.hit === 0x12 && w.acc === 0x02 && E.parse[C.TRACK_STEP]([2, 4, 0, 0, 0, 0, 0, 0, 0, 0]).hit === 0,
    "grid: TRACK_STEP carries the hits (an older firmware's reply: none)");
  await rq(E.req.preset(10, 0));                   /* the selected track a DRUM kit, its 16 steps a grid */
  for (let i = 0; i < 16; i++) {
    await rq(E.req.stepSet(i, { n: i === 2 ? 1 : 0, notes: [i === 2 ? 49 : 0, 0, 0, 0], time: i % 4 === 0 || i === 2 ? 0 : 2, flags: 0,
      vel: 0, hit: i % 4 === 0 ? 1 | (i === 0 ? 128 : 0) : 0, acc: i === 0 ? 128 : 0 }));
  }
  const cap = await E.capturePatch(rq, info, "MY BEAT");
  ok(cap.patch.grid && !cap.patch.pattern && cap.patch.grid[0][0] === 0x81 && cap.patch.grid[0][1] === 0x80 &&
     cap.patch.grid[2][0] === 0x80 && cap.patch.grid[1][0] === 0 && cap.patch.grid[4][0] === 1,
     "grid: capture of a DRUM track = its grid (a crash 49 on BELL)");
  const rc = await E.bank.put(rq, 14, cap.patch);
  const g = await E.bank.get(rq, info, 14);
  ok(rc === 0 && g.grid && !g.pattern && JSON.stringify(g.grid) === JSON.stringify(cap.patch.grid), "grid: UP_PUT kind 1 -> UP_GET round trip");
  const put = E.req.upPut(14, cap.patch), saved = JSON.stringify(m.state.bank[14]);
  const base = put[1].length - 17;
  for (const bytes of [put[1].slice(0, -1), [...put[1], 0], [...put[1].slice(0, base), 2, ...Array(16).fill(0)]]) {
    const rejected = E.parse[C.UP_PUT](await rq([C.UP_PUT, bytes]));
    ok(rejected.rc === 1 && JSON.stringify(m.state.bank[14]) === saved,
       "grid: malformed preset extension rejected without changing saved data");
  }
  const ctx = { keys: null, engines: info.engines };
  const back = E.readLibraryFile(JSON.parse(JSON.stringify(E.libraryFile("bank", [{ ...g, slot: 14 }], ctx))), ctx);
  ok(JSON.stringify(back.patches[0].grid) === JSON.stringify(g.grid) && !back.patches[0].pattern, "grid: a library file keeps the grid");
  await rq(E.req.upStore(15, "STORED"));
  const g2 = await E.bank.get(rq, info, 15);
  ok(g2.grid && g2.grid[0][0] === 0x81 && g2.grid[0][1] === 0x80, "grid: UP_STORE of a DRUM track stores its grid");
  const p3 = await E.bank.get(rq, info, 2);
  ok(p3.pattern && p3.grid === null, "grid: a note pattern stays a pattern (kind 0)");
  done();
}

async function editorLive() {
  const C = E.CMD;
  const { m, link, rq, sent, ev, done } = attachMock({ watchMs: 250 });
  const info = E.parse[C.INFO](await rq(E.req.info()));
  ok(await E.startWatch(rq), "live: WATCH on");

  /* a push between a request and its reply */
  const pend = rq(E.req.dump());
  const kn = m.sim.knob(9, 4);
  const dump = E.parse[C.DUMP](await pend, info);
  const ch = ev.pushes.find((f) => f.cmd === C.CHANGED);
  const cv = ch && E.parse[C.CHANGED](ch.a);
  ok(dump.p.length === 119 && ch && ch.pending === C.DUMP && cv.scope === 0 && cv.id === 9 && cv.value === kn.value && !ev.unknown.length,
    "live: CHANGED while DUMP waits -> push handler, reply still matched");
  const rl = m.sim.reload();
  m.sim.step(3);
  const pend2 = rq(E.req.stepGet(7));
  const s7 = E.parse[C.STEP_GET](await pend2);
  await sleep(10);
  const r = ev.pushes.find((f) => f.cmd === C.RELOAD), sc = ev.pushes.find((f) => f.cmd === C.STEP_CHANGED);
  ok(s7.index === 7 && r && E.parse[C.RELOAD](r.a).preset === rl.preset && sc && E.parse[C.STEP_CHANGED](sc.a).index === 3,
    "live: RELOAD and STEP_CHANGED routed");
  const nr = ev.pushes.filter((f) => f.cmd === C.RELOAD).length;
  await rq(E.req.preset(1, 2));
  await rq(E.req.stepSet(9, { n: 1, notes: [62, 0, 0, 0], time: 0, flags: 0, vel: 90 }));
  await sleep(10);
  ok(ev.pushes.filter((f) => f.cmd === C.RELOAD).length === nr + 1 && !ev.pushes.some((f) => f.cmd === C.STEP_CHANGED && f.a[0] === 9),
    "live: RELOAD after an editor PRESET too, nothing after its STEP_SET");

  /* PING keeps the watch on; without requests it ends (the window: 250 ms on the test's clock) */
  for (let i = 0; i < 4; i++) { clock.advance(120); await rq(E.req.ping()); }
  let n0 = ev.pushes.length;
  m.sim.knob();
  await sleep(10);
  ok(ev.pushes.length === n0 + 1, "live: PING keeps WATCH on");
  clock.advance(320);
  n0 = ev.pushes.length;
  m.sim.knob();
  await sleep(10);
  ok(ev.pushes.length === n0, "live: WATCH ends by itself without requests");

  /* a slider drag: 40 values at once -> one SET in flight + one coalesced, the last value wins */
  const before = sent[C.SET] || 0;
  const all = [];
  for (let v = 0; v < 40; v++) all.push(rq(E.req.set(0, 9, v * 3), { key: "0:9" }));
  await Promise.all(all);
  ok((sent[C.SET] || 0) - before === 2 && m.state.p[9] === 117 && link.idle, "live: drag SETs coalesce (2 frames for 40 values, latest kept)");
  ok(ev.timeouts === 0, "live: no timeouts");
  done();

  /* older firmware: no reply to WATCH -> false without a "no reply" message; no bank */
  const o = attachMock({ legacy: true });
  E.parse[C.INFO](await o.rq(E.req.info()));
  const w = await o.rq(E.req.watch(1), { timeout: 60, retries: 0, quiet: true }).then(() => true, () => false);
  const sw = await E.startWatch(o.rq);
  const bl = await E.bank.list((rr, oo) => o.rq(rr, { ...oo, timeout: 60, quiet: true })).then(() => "listed", (e) => e.message);
  ok(!w && !sw && /^timeout/.test(bl) && o.ev.timeouts === 0, "live: older firmware -> WATCH unanswered (fall back to polling), no bank");
  o.done();
}

async function preferenceReplies() {
  const C = E.CMD, unknown = [];
  const link = new E.Link(() => {}, { onUnknown: f => unknown.push(f) });
  for (const [request, stale, reply] of [
    [E.req.uiSet(0, 4), [0, 1, 1], [0, 0, 4]],
    [E.req.uiSet(0, 4), [0, 0, 3], [0, 0, 4]],
    [E.req.favGet(0, 2, 1), [0, 0, 3, 64, 1, 1], [0, 0, 2, 64, 1, 1]],
    [E.req.favSet(0, 2, true), [4, 0, 2, 64, 0], [4, 0, 2, 64, 1]],
  ]) {
    const pending = link.request(request);
    link.receive(E.frame(request[0], stale));
    ok(link.cur !== null, 'preferences: a reply for another setting or favorite cannot finish the request');
    link.receive(E.frame(request[0], reply));
    ok(eq(await pending, reply), 'preferences: the matching reply completes the request');
  }
  ok(unknown.length === 4 && link.idle, 'preferences: stale replies are routed away without leaving requests busy');
  link.close();
}

/* ------------------------------------------------------ editor protocol v3: tracks --- */
async function editorTracks() {
  const C = E.CMD;
  const { m, rq, ev, done } = attachMock({ watchMs: 1000 });
  const info = E.parse[C.INFO](await rq(E.req.info()));
  const tr = E.parse[C.TRACK](await rq(E.req.track()));
  ok(info.ntrk === 4 && tr.sel === 0 && tr.ntrk === 4 && tr.tracks[0].engine === 12 && tr.tracks[1].engine === 12
    && tr.tracks[3].engine === 10 && tr.tracks[3].preset === 0, "tracks: INFO NTRK, TRACK lists 4 parts (track 4: DRUM KIT)");
  /* the v1 commands follow the selected track */
  const d0 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  const t1 = E.parse[C.TRACK](await rq(E.req.track(1)));
  const d1 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  await rq(E.req.set(0, 1, 77));
  const td0 = E.parse[C.TRACK_DUMP](await rq(E.req.trackDump(0)), info);
  const td1 = E.parse[C.TRACK_DUMP](await rq(E.req.trackDump(1)), info);
  ok(t1.sel === 1 && d1.engine === 12 && d0.engine === 12 && td1.p[1] === 77 && td0.p[1] === d0.p[1] && td0.p[1] !== 77,
    "tracks: TRACK selects; DUMP / SET act on it, TRACK_DUMP reads any track");
  /* steps of a track that is not selected */
  const w = E.parse[C.TRACK_STEP](await rq(E.req.trackStep(2, 5, { n: 2, notes: [60, 67, 0, 0], time: 0, flags: 1, vel: 99 })));
  const g2 = E.parse[C.TRACK_STEP](await rq(E.req.trackStep(2, 5)));
  const s1 = E.parse[C.STEP_GET](await rq(E.req.stepGet(5)));
  ok(w.track === 2 && g2.n === 2 && g2.notes[1] === 67 && g2.vel === 99 && s1.n === 0, "tracks: TRACK_STEP set / get on another track");
  /* level / mute, track 4 as any other */
  const mx = E.parse[C.TRACK_MIX](await rq(E.req.trackMix(0, 90, 1)));
  const mxd = E.parse[C.TRACK_MIX](await rq(E.req.trackMix(3, 64, 0)));
  const mx2 = E.parse[C.TRACK_MIX](await rq(E.req.trackMix(0)));
  const tr2 = E.parse[C.TRACK](await rq(E.req.track()));
  ok(mx.level === 90 && mx.mute === 1 && mx2.level === 90 && mxd.level === 64 && m.state.tracks[3].p[0] === 64 && tr2.tracks[3].level === 64
    && tr2.tracks[0].level === 90 && tr2.tracks[0].mute === 1, "tracks: TRACK_MIX level / mute (track 4: its own LEVEL)");
  /* track 4 has a sound: stored and loaded as any other */
  await rq(E.req.track(3));
  const dd = E.parse[C.DUMP](await rq(E.req.dump()), info);
  const us = E.parse[C.UP_STORE](await rq(E.req.upStore(20, "X"), { timeout: 2500, retries: 0 }));
  const ul = E.parse[C.UP_LOAD](await rq(E.req.upLoad(1), { timeout: 2500, retries: 0 }));
  const dl = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(dd.engine === 10 && us.rc === 0 && ul.rc === 0 && dl.engine === 12, "tracks: track 4 selected -> DUMP engine DRUM, UP_STORE / UP_LOAD rc 0");
  /* pushes carry the selected track */
  await rq(E.req.track(0));
  ok(await E.startWatch(rq), "tracks: WATCH on");
  m.sim.track(2);
  m.sim.step(4);
  await sleep(10);
  const rl = ev.pushes.find((f) => f.cmd === C.RELOAD), sc = ev.pushes.find((f) => f.cmd === C.STEP_CHANGED);
  ok(rl && E.parse[C.RELOAD](rl.a).track === 2 && sc && E.parse[C.STEP_CHANGED](sc.a).track === 2 && E.parse[C.STEP_CHANGED](sc.a).index === 4,
    "tracks: RELOAD / STEP_CHANGED carry the selected track");
  /* projects keep all four tracks */
  await rq(E.req.project(1, 3), { timeout: 4000, retries: 0 });
  await rq(E.req.trackStep(2, 5, { n: 0, notes: [0, 0, 0, 0], time: 2, flags: 0, vel: 0 }));
  await rq(E.req.track(0));
  await rq(E.req.project(0, 3), { timeout: 4000, retries: 0 });
  const back = E.parse[C.TRACK_STEP](await rq(E.req.trackStep(2, 5)));
  const sel = E.parse[C.TRACK](await rq(E.req.track())).sel;
  ok(back.n === 2 && back.notes[0] === 60 && sel === 2, "tracks: PROJECT save / load keeps every track and the selection");
  /* older firmware: no NTRK in INFO, no RELOAD track byte */
  const o = attachMock({ legacy: true });
  const oi = E.parse[C.INFO](await o.rq(E.req.info()));
  ok(oi.ntrk === 0 && E.parse[C.RELOAD]([0, 4]).track === 0 && E.parse[C.STEP_CHANGED]([7]).track === 0, "tracks: older firmware parses (no tracks)");
  o.done();
  done();
}

/* ------------------------------------------------ editor v3: the mixer (Tracks tab) --- */
async function editorMixer() {
  const C = E.CMD;
  const { m, rq, ev, done } = attachMock({ watchMs: 1000 });
  const info = E.parse[C.INFO](await rq(E.req.info()));
  const PAN = 39, MUTE = 40;
  const m0 = await E.mixer.read(rq, info, { pan: PAN });
  ok(m0.ntrk === 4 && m0.tracks.length === 4 && m0.tracks[1].pan === -24 && m0.tracks[2].pan === 20 && m0.tracks[3].engine === 10
    && m0.tracks.every((x) => Number.isInteger(x.level) && (x.mute === 0 || x.mute === 1)), "mixer: read = TRACK + pan of every track (TRACK_DUMP)");
  /* level / mute of tracks that are not selected (clamped) */
  const a = await E.mixer.setMix(rq, 2, 70, 1);
  const b = await E.mixer.setMix(rq, 3, 200, 0);
  const m1 = await E.mixer.read(rq, info, { pan: PAN });
  const td2 = E.parse[C.TRACK_DUMP](await rq(E.req.trackDump(2)), info);
  ok(a.level === 70 && a.mute === 1 && b.level === 127 && m.state.tracks[3].p[0] === 127 && m1.tracks[3].level === 127
    && m1.tracks[2].level === 70 && m1.tracks[2].mute === 1
    && td2.p[0] === 70 && td2.p[MUTE] === 1 && m1.sel === 0, "mixer: TRACK_MIX level / mute round trip (clamped)");
  /* pan of another track: selected for the SET, the selection put back, no RELOAD pushed */
  ok(await E.startWatch(rq), "mixer: WATCH on");
  const pushes = ev.pushes.length;
  /* (the v3 path: firmware 0.8 has no TRACK_PARAM) */
  const p2 = await E.mixer.setPan(rq, 2, 0, PAN, -40);
  const p0 = await E.mixer.setPan(rq, 0, 0, PAN, 99);
  await sleep(10);
  const m2 = await E.mixer.read(rq, info, { pan: PAN });
  const d0 = E.parse[C.DUMP](await rq(E.req.dump()), info);
  ok(p2 === -40 && p0 === 63 && m2.sel === 0 && m2.tracks[2].pan === -40 && m2.tracks[0].pan === 63 && d0.p[PAN] === 63 && m2.tracks[1].pan === -24
    && ev.pushes.length === pushes, "mixer: pan of any track via SET (other track selected for a moment, then back; no push)");
  /* the device's TRACKS page: level of the selected track pushes CHANGED; REC arm shows in TRACK */
  m.sim.level(33);
  m.sim.arm(1);
  await sleep(10);
  const ch = ev.pushes.filter((f) => f.cmd === C.CHANGED).map((f) => E.parse[C.CHANGED](f.a)).pop();
  const m3 = await E.mixer.read(rq, info, { pan: PAN });
  ok(ch && ch.scope === 0 && ch.id === 0 && ch.value === 33 && m3.tracks[0].level === 33 && m3.tracks[1].armed === 1 && m3.tracks[0].armed === 0,
    "mixer: device-side level (CHANGED push) and REC arm read back");
  await rq(E.req.track(3));
  m.sim.level(90);
  await sleep(10);
  const chd = E.parse[C.CHANGED](ev.pushes.filter((f) => f.cmd === C.CHANGED).pop().a);
  ok(chd.scope === 0 && chd.id === 0 && chd.value === 90, "mixer: track 4's level on the device pushes its LEVEL (P_LEVEL)");
  /* track 4's demo beat: the DRUM kit's lane hits and accents */
  const st = [];
  for (let i = 0; i < 16; i++) st.push(E.parse[C.TRACK_STEP](await rq(E.req.trackStep(3, i))));
  ok(st.every((s) => s.n === 0) && st[0].hit === 1 && st[0].acc === 1 && st[1].hit === 8
    && st[4].hit === 2 && st[4].acc === 2 && st[14].hit === 16,
    "mixer: the mock's track 4 holds the BEAT grid (KICK CHH ... SNARE ... OHH)");
  ok(JSON.stringify(E.parseNotes("C4 E4 G4")) === "[60,64,67]" && JSON.stringify(E.parseNotes("36 38")) === "[36,38]" && E.parseNotes("KICK") === null,
    "mixer: notes parse as numbers or note names (no GM drum names)");
  done();
}

/* ------------------------------------- editor v4: TRACK_PARAM and TRACK_CHANGED --- */
async function editorTrackParam() {
  const C = E.CMD, PAN = 39, MUTE = 40;
  const { m, rq, sent, ev, done } = attachMock({ watchMs: 1000 });
  const info = E.parse[C.INFO](await rq(E.req.info()));
  const w1 = E.parse[C.WATCH](await rq(E.req.watch(1)));
  m.sim.param(2, PAN, 11);
  await sleep(10);
  ok(w1.on === 1 && !ev.pushes.some((f) => f.cmd === C.TRACK_CHANGED), "v4: WATCH 1 answers 1 as before (no TRACK_CHANGED pushes)");
  ok(await E.startWatch(rq) === 3, "v4: WATCH 3 -> 3 (TRACK_PARAM / TRACK_CHANGED known)");
  const tracks0 = sent[C.TRACK] || 0, pushes = ev.pushes.length;
  const g = E.parse[C.TRACK_PARAM](await rq(E.req.trackParam(1, PAN)));
  const p2 = await E.mixer.setPan(rq, 2, 0, PAN, -40, true);
  const p1 = await E.mixer.setPan(rq, 1, 0, PAN, 99, true);
  const alg = E.parse[C.TRACK_PARAM](await rq(E.req.trackParam(1, info.pe0, 50)));   /* track 2 is FM6 KOTO WARM: ALG 1..32 */
  const lv = E.parse[C.TRACK_PARAM](await rq(E.req.trackParam(3, 0, -5)));
  const sel = E.parse[C.TRACK](await rq(E.req.track()));
  const td2 = E.parse[C.TRACK_DUMP](await rq(E.req.trackDump(2)), info);
  await sleep(10);
  ok(g.track === 1 && g.id === PAN && g.value === -24 && p2 === -40 && p1 === 63 && alg.value === 32 && lv.value === 0 && td2.p[PAN] === -40
    && sel.sel === 0 && (sent[C.TRACK] || 0) === tracks0 + 1 && ev.pushes.length === pushes,
    "v4: TRACK_PARAM get / set on other tracks (clamped as SET, selection kept, no push)");
  const bad = await rq(E.req.trackParam(4, PAN), { timeout: 60, retries: 0, quiet: true }).then(() => "reply", () => "none");
  ok(bad === "none", "v4: TRACK_PARAM of track 5: no reply");
  /* device-side changes: CHANGED for the selected track, TRACK_CHANGED for the others */
  m.sim.param(2, PAN, 30);
  m.sim.param(3, MUTE, 1);
  m.sim.param(0, PAN, -7);
  await sleep(10);
  const tc = ev.pushes.filter((f) => f.cmd === C.TRACK_CHANGED).map((f) => E.parse[C.TRACK_CHANGED](f.a));
  const ch = ev.pushes.filter((f) => f.cmd === C.CHANGED).map((f) => E.parse[C.CHANGED](f.a)).pop();
  ok(tc.length === 2 && tc[0].track === 2 && tc[0].id === PAN && tc[0].value === 30 && tc[1].track === 3 && tc[1].id === MUTE && tc[1].value === 1
    && ch && ch.scope === 0 && ch.id === PAN && ch.value === -7 && !ev.unknown.length, "v4: TRACK_CHANGED pushes for the other tracks, CHANGED for the selected one");
  done();
  /* firmware 0.8 (v3): WATCH 3 answers 1, TRACK_PARAM unanswered: the editor keeps the select / restore path */
  const o = attachMock({ v3: true, watchMs: 1000 });
  E.parse[C.INFO](await o.rq(E.req.info()));
  const on = await E.startWatch(o.rq);
  const tp = await o.rq(E.req.trackParam(1, PAN), { timeout: 60, retries: 0, quiet: true }).then(() => "reply", () => "none");
  const pv = await E.mixer.setPan(o.rq, 2, 0, PAN, 5, false);
  ok(on === 1 && tp === "none" && pv === 5 && o.ev.timeouts === 0 && !o.ev.unknown.length, "v4: v3 firmware -> WATCH 1, no TRACK_PARAM (pan by select / restore)");
  o.done();
}

/* ------------------------------------------------------ FM6 patches --- */
/* the 6-operator patch formats (FM6 in editor.html == eng_fm6.c / fm6_test.c), the SysEx files, the protocol
   (cmds 68..71) against the mock, PTCH, the macros at the pe0 INFO gives */
async function editorFm6() {
  const F6 = E.FM6;
  ok(F6.FACTORY_PK.every((pk) => eq(F6.pack(F6.unpack(pk)), pk)) && eq(F6.pack(F6.unpack(F6.INIT_PK)), F6.INIT_PK),
    "FM6: pack(unpack(x)) == x for the factory patches and the init voice");
  let inrange = true, seed = 7;
  for (let k = 0; k < 500; k++) {
    const pk = Array.from({ length: 128 }, () => (seed = (seed * 1103515245 + 12345) >>> 0) >>> 16 & 255);
    const v = F6.unpack(pk);
    for (let i = 0; i < F6.SIZE; i++) inrange &&= i >= F6.NAME ? v[i] >= 32 && v[i] <= 126 : v[i] <= F6.max(i);
  }
  ok(inrange, "FM6: any 128 bytes unpack into range");
  const voices = F6.FACTORY_PK.map((pk) => F6.unpack(pk));
  const bank = F6.bankSysex(voices), one = F6.singleSysex(voices[3]);
  ok(bank.length === 4104 && bank[0] === 0xF0 && bank[3] === 9 && bank[4103] === 0xF7 && one.length === 163 && one[5] === 0x1B,
    "FM6: a 32-voice bank SysEx is 4104 bytes, a single voice 163");
  let r = F6.parseSysex(bank);
  ok(r.voices.length === 32 && !r.badSum && r.voices.slice(0, 24).every((x, k) => eq(F6.pack(x.v), F6.FACTORY_PK[k])) &&
     r.voices[24].name === "INIT VOICE" && r.voices[1].name === "GLASS BELL" && r.voices[9].name === "BRASS SECT",
     "FM6: bank SysEx round trip (names, checksum)");
  r = F6.parseSysex(Uint8Array.from([...one, ...one]));
  ok(r.voices.length === 2 && eq(F6.pack(r.voices[1].v), F6.FACTORY_PK[3]), "FM6: two single-voice messages in one file");
  const bad = Uint8Array.from(one); bad[161] ^= 1;
  ok(F6.parseSysex(bad).badSum === 1, "FM6: a wrong checksum is reported (the voice still read)");
  ok(F6.parseSysex(bank.subarray(6, 4102)).voices.length === 32 && F6.parseSysex(one.subarray(6, 161)).voices.length === 1,
    "FM6: raw 4096 / 155-byte files read too");
  const wrapped=Uint8Array.from([240,67,15,125,4,8,...voices[3],...Array(69).fill(0),247]);
  r=F6.parseSysex(wrapped);
  ok(r.voices.length===1&&!r.badSum&&eq(r.voices[0].v,voices[3])&&
     eq(F6.singleSysex(r.voices[0].v),one),
     "FM6: 231-byte wrapper recovers every VCED byte and exports standard DX7");
  ok(F6.parseSysex([...wrapped,...one]).voices.length===2,
     "FM6: extended and standard voices import from the same file");
  const invalidWrapped=[wrapped.slice(0,-1),Uint8Array.from([...wrapped.slice(0,-1),0,247])];
  for(const [at,value] of [[1,68],[2,16],[3,124],[4,3],[5,9],[6,100],[151,31],[162,128]]) {
    const b=wrapped.slice();b[at]=value;invalidWrapped.push(b);
  }
  ok(invalidWrapped.every(b=>F6.parseSysex(b).voices.length===0),
     "FM6: wrapper recovery requires exact framing, header and valid VCED ranges");
  const unterminated=one.slice();unterminated[162]=0;
  ok(!F6.parseSysex(unterminated).voices.length,
     "FM6: standard voice without F7 is rejected even at the expected length");
  ok(F6.carriers(0).join() === "1,3" && F6.carriers(31).length === 6 && F6.feedbackOp(0) === 6 && F6.feedbackOp(1) === 2,
    "FM6: carriers and the feedback operator of an algorithm");

  const m = E.makeMockDevice({ auto: false });
  const link = new E.Link((d) => [...m.access.outputs.values()][0].send(d), { timeout: 200 });
  [...m.access.inputs.values()][0].onmidimessage = (e) => link.receive(e.data);
  const rq = (x) => link.request(x), C = E.CMD;
  const info = E.parse[C.INFO](await rq(E.req.info()));
  ok(info.fm6 && info.fm6.factory === 24 && info.fm6.bank === 0, "FM6: INFO tag (24 factory, no patch bank)");
  const list = E.parse[C.FM6_LIST](await rq(E.req.fm6List()));
  ok(list.slots.length === 24 && list.slots[0].name === "TINE EP" && list.slots[9].name === "BRASS SECT", "FM6: factory voice list");
  let p = E.parse[C.FM6_PUT](await rq(E.req.fm6Put(1,4,F6.INIT_PK)));
  ok(p.rc === 3, "FM6: retired bank writes report no bank");
  const mine = F6.setName(F6.factory(2), "my bass");
  await rq(E.req.set(1, 20, info.engines.indexOf("FM6")));
  await rq(E.req.fm6Put(0,0,F6.pack(mine)));
  let cap = (await E.capturePatch(rq, info, "MY BASS")).patch;
  ok(eq(cap.fm6,Array.from(F6.pack(mine))),"FM6: library capture includes whole voice");
  let wrote=false, blocked=false;
  try { await E.bank.put(()=>{wrote=true;},0,cap,{fm6:{bank:32}}); } catch { blocked=true; }
  ok(blocked && !wrote,"FM6: older firmware rejected before writing a voice-bearing preset");
  await E.bank.store(rq,63,"MY BASS");
  const saved = await E.bank.get(rq,info,63);
  ok(eq(saved.fm6,Array.from(F6.pack(mine))),"FM6: U64 stores and reads its whole voice");
  await E.bank.put(rq,62,saved);
  await rq(E.req.set(0,info.pe0+7,0));
  await E.bank.load(rq,62);
  let g=E.parse[C.FM6_GET](await rq(E.req.fm6Get(0,0)));
  ok(eq(g.packed,F6.pack(mine)),"FM6: library upload and reload retain voice");
  await rq(E.req.set(0,info.pe0+7,0));
  await rq(E.req.set(0,info.pe0+7,24));
  g=E.parse[C.FM6_GET](await rq(E.req.fm6Get(0,0)));
  const d = E.parse[C.DUMP](await rq(E.req.dump()), info);
  // E7 is AEG since #267 (the carriers' envelope times, applied as it plays): it keeps its value, the voice stays
  ok(eq(g.packed,F6.pack(mine)) && d.p[info.pe0+7]===24,"FM6: E7 (AEG) keeps its value and selects no factory voice");
  await rq(E.req.set(0,info.pe0+7,0));
  await rq(E.req.preset(12,4));
  g=E.parse[C.FM6_GET](await rq(E.req.fm6Get(0,0)));
  ok(eq(g.packed,F6.FACTORY_PK[4]),"FM6: factory preset loads its own patch directly");
  const e=E.parse[C.FM6_ERASE](await rq(E.req.fm6Erase(4)));
  ok(e.rc===3,"FM6: retired bank erase reports no bank");
  p = E.parse[C.FM6_PUT](await rq([C.FM6_PUT, [0, 9, 1, 2, 3]]));
  ok(p.rc === 1, "FM6: a short record or a fifth track: rc 1");
  link.close(); m.stop();
  const old = E.makeMockDevice({ auto: false, noFm6: true });
  const l2 = new E.Link((d) => [...old.access.outputs.values()][0].send(d));
  [...old.access.inputs.values()][0].onmidimessage = (ev) => l2.receive(ev.data);
  ok(E.parse[C.INFO](await l2.request(E.req.info())).fm6 === null, "FM6: firmware without it: no tag, no FM6 tab");
  l2.close(); old.stop();
}

/* ------------------------------------------------- RECORD MIDI (MidiRec, smfBytes) --- */
{
  /* a .mid read back: format, ticks a quarter, tempo (BPM), and each track's name, notes [tick, ch, note, vel, len], end */
  const readSmf = (b) => {
    const u32 = (i) => (b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]) >>> 0, tag = (i) => String.fromCharCode(...b.slice(i, i + 4));
    if (tag(0) !== "MThd") return null;
    const out = { format: b[9], ppq: b[12] << 8 | b[13], bpm: 0, tracks: [] };
    let i = 14;
    for (let k = 0; k < (b[10] << 8 | b[11]); k++) {
      if (tag(i) !== "MTrk") return null;
      const end = i + 8 + u32(i + 4), tr = { name: "", notes: [], end: 0 }, held = new Map();
      let p = i + 8, at = 0;
      const vlq = () => { let n = 0, c; do { c = b[p++]; n = n << 7 | c & 127; } while (c & 128); return n; };
      while (p < end) {
        at += vlq();
        const s = b[p++];
        if (s === 0xFF) {
          const ty = b[p++], len = vlq(), d = b.slice(p, p + len); p += len;
          if (ty === 0x03) tr.name = new TextDecoder().decode(d);
          if (ty === 0x51) out.bpm = Math.round(6e9 / (d[0] << 16 | d[1] << 8 | d[2])) / 100;
          if (ty === 0x2F) tr.end = at;
        } else {
          const n = b[p++], v = b[p++], key = (s & 15) << 7 | n;
          if ((s & 0xF0) === 0x90 && v) { const x = [at, s & 15, n, v, null]; tr.notes.push(x); held.set(key, x); }
          else if (held.has(key)) { const x = held.get(key); x[4] = at - x[0]; held.delete(key); }
        }
      }
      tr.held = held.size;
      out.tracks.push(tr);
      i = end;
    }
    return out;
  };
  const on = (ch, n, v = 100) => [0x90 | ch, n, v], off = (ch, n) => [0x80 | ch, n, 0];
  /* with the FM-1's clock (120 BPM: a tick every 500/24 ms) and a START */
  let r = new E.MidiRec(90, 0), ms = 1000;
  const tickMs = 500 / 24, tick = () => { r.feed([0xF8], ms); ms += tickMs; };
  r.feed(on(0, 50), 900); r.feed(off(0, 51), 950);                  /* before START: dropped */
  r.feed([0xFA], ms);
  for (let k = 0; k < 24 * 8; k++) {                                /* 2 bars: T1 a quarter note each beat, T3 every half */
    if (k % 24 === 0) r.feed(on(0, 60 + k / 24), ms + 1);
    if (k % 24 === 12) r.feed(off(0, 60 + (k - 12) / 24), ms + 1);
    if (k % 48 === 0) r.feed(on(2, 40, 80), ms + 1);
    if (k % 48 === 47) r.feed(off(2, 40), ms + 1);
    tick();
  }
  r.feed(on(1, 72), ms - 2);                                        /* still held at STOP */
  ok(r.feed([0xFC], ms) === true && r.notes() === 13, "MIDI rec: START..STOP keeps the notes after START only");
  let f = readSmf(r.smf("UNDERTOW"));
  const t1 = f && f.tracks.find((x) => x.name === "T1"), t3 = f && f.tracks.find((x) => x.name === "T3");
  ok(f && f.format === 1 && f.ppq === 480 && f.tracks.length === 4 && f.tracks[0].name === "UNDERTOW" && Math.abs(f.bpm - 120) < 0.5,
    `MIDI rec: SMF format 1, 480 ppq, a track per channel, tempo from the clock (${f && f.bpm})`);
  ok(t1 && t1.notes.length === 8 && t1.notes.every((x, k) => Math.abs(x[0] - k * 480) <= 20 && x[2] === 60 + k && Math.abs(x[4] - 240) <= 20),
    "MIDI rec: T1's notes on the beat, eighth notes long");
  ok(t3 && t3.notes.length === 4 && t3.notes[1][0] >= 940 && t3.notes[1][0] <= 980 && t3.notes[0][3] === 80, "MIDI rec: T3 on its own track, its velocity kept");
  ok(f.tracks.every((x) => !x.held) && f.tracks.every((x) => x.end === f.tracks[0].end) && f.tracks[0].end >= 3800, "MIDI rec: a note held at STOP ends there; every track ends together");
  /* N bars: it ends itself on the bar */
  r = new E.MidiRec(120, 1); ms = 0;
  r.feed([0xFA], ms);
  let ended = false;
  for (let k = 0; k < 24 * 6 && !ended; k++) { ended = r.feed([0xF8], ms); if (!ended && k % 24 === 0) { r.feed(on(0, 60), ms + 1); r.feed(off(0, 60), ms + 5); } ms += tickMs; }
  f = readSmf(r.smf());
  ok(ended && r.endBeat === 4 && f.tracks[1].notes.length === 4 && f.tracks[0].end === 1920, "MIDI rec: 1 bar stops itself after 4 quarters");
  /* no clock: the computer's time at the project's BPM, the first note on the top */
  r = new E.MidiRec(100, 0);
  r.feed(off(0, 64), 10);                                           /* an off from before: left out */
  r.feed(on(0, 64), 2000); r.feed(off(0, 64), 2300); r.feed(on(0, 65), 2600); r.feed(on(0, 65), 2900);   /* played again while held */
  r.end(r.beatAt(3200));
  f = readSmf(r.smf());
  const n = f.tracks[1].notes;
  ok(Math.abs(f.bpm - 100) < 0.01 && n.length === 3 && n[0][0] === 0 && n[1][0] === 480 && n[1][4] === 240 && n[2][0] === 720 && n[2][4] === 240 && !f.tracks[1].held,
    "MIDI rec: no clock: BPM time from the first note; a note played again ends the last");
  ok(new E.MidiRec(120).smf().length === 0, "MIDI rec: nothing recorded, no file");
}

/* ------------------------------------------- .mid import (readSmf, smfSources, smfToSteps) --- */
{
  /* a .mid by hand: tracks of [delta, ...bytes], running status kept as written; ppq / division as given */
  const vlq = (n) => { const b = [n & 127]; while ((n >>= 7) > 0) b.unshift(n & 127 | 128); return b; };
  const mk = (format, div, tracks) => {
    const out = [..."MThd"].map((c) => c.charCodeAt(0)).concat([0, 0, 0, 6, 0, format, 0, tracks.length, div >> 8, div & 255]);
    for (const evs of tracks) {
      const body = evs.flatMap(([d, ...x]) => [...vlq(d), ...x]).concat([0, 0xFF, 0x2F, 0]);
      out.push(...[..."MTrk"].map((c) => c.charCodeAt(0)), body.length >>> 24, body.length >> 16 & 255, body.length >> 8 & 255, body.length & 255, ...body);
    }
    return Uint8Array.from(out);
  };
  const name = (s) => [0, 0xFF, 0x03, s.length, ...[...s].map((c) => c.charCodeAt(0))];
  const tempo = (bpm) => { const us = Math.round(60e6 / bpm); return [0, 0xFF, 0x51, 3, us >> 16 & 255, us >> 8 & 255, us & 255]; };
  const Q = 96, S = Q / 4;                             /* 96 a quarter: a 1/16 step is 24 ticks */
  const plain = (s) => ({ n: s.n, notes: s.notes.slice(0, s.n), time: s.time, vel: s.vel });

  /* 1. a single line, format 0, running status, note-on velocity 0 as the off: C D E G as 1/16 notes, the last held
        3 steps (NOTE + 2 TIEs), then a rest to the bar */
  let f = E.readSmf(mk(0, Q, [[tempo(90), name("BASS"), [0, 0x90, 48, 100], [S, 48, 0], [0, 50, 90], [S, 50, 0], [0, 52, 80], [S, 52, 0],
    [0, 55, 127], [3 * S, 55, 0]]]));
  let src = E.smfSources(f);
  ok(f.format === 0 && f.ppq === 96 && src.length === 1 && src[0].ch === 0 && src[0].notes === 4 && src[0].name === "BASS" && !src[0].drum,
    "MIDI import: format 0, running status, note-on 0 as off: one source, 4 notes");
  let r = E.smfToSteps(f, src[0], { stepBeats: 0.25 });
  ok(r.bpm === 90 && r.lens.length === 1 && r.lens[0] === 16 && r.steps.length === 64
    && JSON.stringify(r.steps.slice(0, 7).map(plain)) === JSON.stringify([
      { n: 1, notes: [48], time: 0, vel: 100 }, { n: 1, notes: [50], time: 0, vel: 90 }, { n: 1, notes: [52], time: 0, vel: 80 },
      { n: 1, notes: [55], time: 0, vel: 127 }, { n: 0, notes: [], time: 1, vel: 0 }, { n: 0, notes: [], time: 1, vel: 0 },
      { n: 0, notes: [], time: 2, vel: 0 }])
    && r.steps.slice(6).every((s) => s.time === 2 && !s.n) && r.written === 4 && !r.lost.chord && !r.lost.offGrid,
    "MIDI import: single line: pitch, velocity, a 3-step note as NOTE + 2 TIEs, rests, LEN one bar, the tempo");
  /* the same at 1/8 steps: two 1/16 notes share a step (a chord), LEN 8 */
  r = E.smfToSteps(f, src[0], { stepBeats: 0.5 });
  ok(r.lens[0] === 8 && r.steps[0].n === 1 && plain(r.steps[1]).notes.join() === "50,52" && r.steps[2].notes[0] === 55 && r.lost.offGrid === 2,
    "MIDI import: at 1/8 the off-grid 1/16 notes are moved (into chords) and counted");

  /* 2. chords: a 6-note chord (lowest 4 kept, 2 lost), a 3-note chord whose notes differ in length (the longest),
        a doubled pitch (one note), then CC, pitch bend and a program change (counted as lost) */
  f = E.readSmf(mk(1, Q, [[tempo(120)], [name("PAD"),
    ...[60, 64, 67, 71, 74, 77].map((n) => [0, 0x91, n, 100]), [2 * S, 0x81, 60, 0], ...[64, 67, 71, 74, 77].map((n) => [0, 0x81, n, 0]),
    [2 * S, 0x91, 62, 70], [0, 0x91, 65, 110], [0, 0x91, 69, 90], [0, 0x91, 69, 50], [S, 0x81, 62, 0], [0, 0x81, 69, 0], [0, 0x81, 69, 0],
    [3 * S, 0x81, 65, 0], [0, 0xB1, 74, 64], [0, 0xB1, 1, 3], [0, 0xE1, 0, 64], [0, 0xC1, 5]]]));
  src = E.smfSources(f);
  r = E.smfToSteps(f, src[0], { stepBeats: 0.25 });
  ok(src.length === 1 && src[0].track === 1 && src[0].ch === 1 && plain(r.steps[0]).notes.join() === "60,64,67,71" && r.steps[1].time === 1
    && r.steps[2].time === 2 && plain(r.steps[4]).notes.join() === "62,65,69" && r.steps[4].vel === 110
    && [5, 6, 7].every((i) => r.steps[i].time === 1) && r.steps[8].time === 2
    && r.lost.chord === 3 && r.lost.cc === 2 && r.lost.bend === 1 && r.lost.prog === 1 && r.written === 7,
    "MIDI import: chords: lowest 4 kept, the longest length and loudest velocity, doubles merged; CC / bend / program counted lost");
  /* the same with a track limit of 2 notes */
  ok(E.smfToSteps(f, src[0], { maxNotes: 2 }).steps[0].n === 2, "MIDI import: the chord limit is the track's");

  /* 3. several tracks and channels (format 1): a bass on ch 1, drums on ch 10 in their own track, a lead track with
        two channels; drums to lanes with accents from velocity >= 100 */
  f = E.readSmf(mk(1, Q, [[tempo(100)], [name("BASS"), [0, 0x90, 36, 100], [4 * S, 0x80, 36, 0]],
    [name("DRUMS"), [0, 0x99, 36, 120], [0, 0x99, 42, 80], [S, 0x89, 36, 0], [0, 0x89, 42, 0], [S, 0x99, 38, 100], [0, 0x99, 42, 70],
     [S, 0x89, 38, 0], [0, 0x89, 42, 0]],
    [name("LEAD"), [0, 0x92, 72, 100], [S, 0x82, 72, 0], [0, 0x93, 76, 100], [S, 0x83, 76, 0]]]));
  src = E.smfSources(f);
  ok(src.length === 4 && src.map((s) => `${s.track}:${s.ch}`).join() === "1:0,2:9,3:2,3:3" && src[1].drum && src[1].notes === 4,
    "MIDI import: format 1: a source per track and channel; channel 10 marked drums");
  r = E.smfToSteps(f, src[1], { drums: true });
  const K = 1, SN = 2, HH = 8;                         /* lanes KICK, SNARE, HATCL */
  ok(r.steps[0].time === 0 && r.steps[0].hit === (K | HH) && r.steps[0].acc === K && r.steps[0].vel === 80 && !r.steps[0].n
    && r.steps[1].time === 2 && r.steps[2].hit === (SN | HH) && r.steps[2].acc === SN && r.written === 4,
    "MIDI import: drums to the grid's lanes, accents from velocity, no notes");
  r = E.smfToSteps(f, src[2]);
  ok(r.steps[0].notes[0] === 72 && r.steps[1].time === 2 && E.smfToSteps(f, src[3]).steps[1].notes[0] === 76,
    "MIDI import: one channel of a two-channel track");

  /* 4. odd lengths: a note in bar 3 (the empty bars before it left out), 3/4 time (LEN a 3/4 bar), a 72-step line
        (two banks: 64 + a bar; a tie cut at the bank's end), a file longer than its room (lost past the end) */
  const line = (n, len, gap = 0) => Array.from({ length: n }, (_, i) => [[i ? gap : 0, 0x90, 60 + i % 12, 100], [len, 0x80, 60 + i % 12, 0]]).flat();
  f = E.readSmf(mk(0, Q, [[[0, 0xFF, 0x58, 4, 3, 2, 24, 8], [2 * 3 * Q, 0x90, 60, 100], [S, 0x80, 60, 0]]]));
  r = E.smfToSteps(f, E.smfSources(f)[0]);
  ok(r.steps[0].notes[0] === 60 && r.lens[0] === 12, "MIDI import: empty bars before the first note left out; 3/4: LEN 12");
  f = E.readSmf(mk(0, Q, [[...line(63, S), [0, 0x90, 50, 100], [3 * S, 0x80, 50, 0], ...line(8, S)]]));
  r = E.smfToSteps(f, E.smfSources(f)[0], { banks: 8 });
  ok(r.lens.join() === "64,16" && r.steps.length === 128 && r.steps[63].notes[0] === 50 && r.steps[64].time === 2 && r.steps[65].time === 2
    && r.steps[66].notes[0] === 60 && r.steps[73].n === 1 && r.steps[74].time === 2 && !r.lost.past,
    "MIDI import: 72 steps: two banks (64 + a bar), the tie cut at the bank's end");
  r = E.smfToSteps(f, E.smfSources(f)[0], { banks: 1 });
  ok(r.lens.join() === "64" && r.lost.past === 8, "MIDI import: one pattern's room: the notes past it counted lost");
  /* a 5-tuplet against 1/16 steps: moved to the nearest step and counted */
  f = E.readSmf(mk(0, 120, [[...Array.from({ length: 5 }, (_, i) => [[i ? 0 : 0, 0x90, 60, 100], [24, 0x80, 60, 0]]).flat()]]));
  r = E.smfToSteps(f, E.smfSources(f)[0]);
  ok(r.lost.offGrid === 4 && r.onsets === 4 && r.lost.chord === 1, "MIDI import: quintuplets moved to the grid, counted off grid; two on one step merged");

  /* 5. RECORD MIDI's own files come back: smfBytes -> readSmf, the same notes */
  const ev = [{ beat: 0, s: 0x90, d1: 60, d2: 100 }, { beat: 0.5, s: 0x80, d1: 60, d2: 0 }, { beat: 1, s: 0x91, d1: 40, d2: 90 }, { beat: 1.25, s: 0x81, d1: 40, d2: 0 }];
  f = E.readSmf(E.smfBytes(ev, 133, "Tessera", 4));
  src = E.smfSources(f);
  ok(src.length === 2 && src[0].name === "T1" && src[1].name === "T2" && Math.abs(f.tempos[0][1] - 133) < 0.01
    && f.tracks[1].notes[0].len === 240 && f.tracks[2].notes[0].tick === 480, "MIDI import: RECORD MIDI's .mid read back note for note");
  r = E.smfToSteps(f, src[0]);
  ok(r.steps[0].notes[0] === 60 && r.steps[1].time === 1 && r.steps[2].time === 2 && r.bpm === 133, "MIDI import: and quantised back to steps");

  /* 6. what is refused: not a MIDI file, SMPTE time */
  let err = "";
  try { E.readSmf(Uint8Array.from([1, 2, 3])); } catch (e) { err = e.message; }
  let err2 = "";
  try { E.readSmf(mk(1, 0xE728, [[]])); } catch (e) { err2 = e.message; }
  ok(/Not a MIDI file/.test(err) && /SMPTE/.test(err2), "MIDI import: not a MIDI file, SMPTE time: refused with a message");
}

/* ------------------------------------------------- editor tabs and strings --- */
async function editorSong() {
  const m = E.makeMockDevice({ auto: false });
  const link = new E.Link((d) => [...m.access.outputs.values()][0].send(d), { timeout: 100 });
  [...m.access.inputs.values()][0].onmidimessage = (e) => link.receive(e.data);
  const rq = (r) => link.request(r);
  const C = E.CMD;
  const info = E.parse[C.INFO](await rq(E.req.info()));
  ok(info.chainRows === 16, "SONG: INFO capability appended");
  const ask = async (op = 0, rows = []) => E.parse[C.SONG](await rq(E.req.song(op, rows)));
  const rows = [{ slot: 0, repeat: 4 }, { slot: 1, repeat: 2 }, { slot: 0, repeat: 1 }];
  let r = await ask(1, rows);
  ok(r.rc === 0 && JSON.stringify(r.rows) === JSON.stringify(rows), "SONG: rows and repeats round trip");
  r = await ask(2);
  ok(r.rc === 4 && !r.playing, "SONG: missing source rejected before PLAY");
  await rq(E.req.project(1, 1));
  r = await ask(2);
  ok(!r.rc && r.playing && r.row === 0 && r.remaining === 4, "SONG: PLAY starts from row 1");
  r = await ask(1, [{ slot: 0, repeat: 1 }]);
  ok(r.rc === 2 && r.count === 3, "SONG: editing during PLAY refused, rows kept");
  await ask(3);
  r = E.parse[C.SONG](await rq([C.SONG, [1, 1, 0, 0]]));
  ok(r.rc === 1 && r.count === 3, "SONG: zero repeats rejected without changing rows");
  r = E.parse[C.SONG](await rq([C.SONG, [1, 2, 0, 1]]));
  ok(r.rc === 1 && r.count === 3, "SONG: short row list rejected");
  await rq(E.req.project(1, 2));
  await ask(1, []);
  await rq(E.req.project(0, 2));
  r = await ask();
  ok(JSON.stringify(r.rows) === JSON.stringify(rows) && !r.playing, "SONG: project save/load recalls the chain");
  await ask(1, []);
  r = await ask(2);
  ok(r.rc === 1 && !r.playing, "SONG: empty chain does not PLAY");
  link.close(); m.stop();
  const old = E.makeMockDevice({ auto: false, v5: true });
  const l = new E.Link((d) => [...old.access.outputs.values()][0].send(d));
  [...old.access.inputs.values()][0].onmidimessage = (e) => l.receive(e.data);
  ok(E.parse[C.INFO](await l.request(E.req.info())).chainRows === 0, "SONG: older firmware has no capability");
  l.close(); old.stop();
}

/* Run the page's actual session helpers and connect-load path with delayed replies. */
/* ------------------------------------------------- user tunings (Scala, command 80) --- */
/* parseScala == tools/gen_scales.py on every catalogue .scl, the folds and refusals, and command 80 against the mock
   (its put / get / list / select / clear, and the tunings saved with a project) */
/* settings > health: command 72's request, every schema's layout (as tools/usb_audio_stats.py), and the mock's reply */
async function editorHealth() {
  const C = E.CMD;
  ok(C.STATS === 72 && eq(E.req.stats()[1], [126]) && eq(E.req.stats(E.STATS.ALL | 1)[1], [127]) && eq(E.req.stats(0)[1], []),
     "health: command 72, all groups asked, bit 0 resets the maxima");
  const py_len = JSON.parse(py(`import sys, json; sys.path.insert(0, "tools"); import types; sys.modules["mido"] = types.ModuleType("mido"); import usb_audio_stats as u
f = u.FIELDS; g = [u.VOICE_FIELDS, u.CORE_FIELDS, u.MEMORY_FIELDS, u.PART_FIELDS, u.COMPLETE_FIELDS, u.STACK_FIELDS]
print(json.dumps([list(f) + [x for grp in g[:n - 2] for x in grp] for n in range(2, 9)]))`).toString());
  ok(py_len.every((names, i) => eq(E.statsFields(i + 2), names)) && E.statsFields(1) === null && E.statsFields(9) === null,
     "health: schemas 2..8 name the fields as tools/usb_audio_stats.py does");
  const n = E.statsFields(3).length, enc = (v) => [0, 1, 2, 3, 4].map((j) => Math.floor(v / 2 ** (7 * j)) & 0x7F);
  const vals = Array.from({ length: n }, (_, i) => (i === 19 ? 128 : i === 18 ? 0xFFFFFFFF : i * 1000));
  const r = E.parse[C.STATS]([3, ...vals.flatMap(enc)]);
  ok(r && r.schema === 3 && r.values.cpu_q8 === 128 && r.values.audio_max_us === 0xFFFFFFFF && r.values.voices_given_up === 25000,
     "health: 5 x 7-bit values decoded, 32 bits whole");
  ok(E.parse[C.STATS]([3, ...vals.flatMap(enc), 0]) === null && E.parse[C.STATS]([9]) === null, "health: a reply of the wrong length or schema refused");
  const m = E.makeMockDevice({ auto: false });
  const link = new E.Link((d) => [...m.access.outputs.values()][0].send(d), { timeout: 100 });
  [...m.access.inputs.values()][0].onmidimessage = (e) => link.receive(e.data);
  const a = E.parse[C.STATS](await link.request(E.req.stats(E.STATS.ALL | 1)));
  const b = E.parse[C.STATS](await link.request(E.req.stats()));
  ok(a && a.schema === 8 && a.values.audio_full_max_us > 0 && b.values.audio_full_max_us === 0 && b.values.cpu_q8 > 0,
     "health: the mock answers schema 8, and a reset clears its worst times");
  link.close?.();
}

async function editorTunings() {
  const rows = JSON.parse(py(`import sys, json; sys.path.insert(0, "tools"); import gen_scales
print(json.dumps([[r["file"], r["pitch"], r["name"]] for r in gen_scales.catalogue() if "file" in r]))`).toString());
  const root = join(HERE, "..");
  let same = rows.length > 0;
  for (const [file, pitch] of rows) {
    const t = E.parseScala(readFileSync(join(root, "assets/scales", file), "utf8"), file);
    same &&= eq([0, ...t.pitch], pitch) && t.count === pitch.length - 1 && !t.folded && E.tuneValid(t);
  }
  ok(same, `Scala: the ${rows.length} catalogue .scl files read as tools/gen_scales.py reads them`);
  const edo = (n) => `! ${n}-EDO\n${n}-tone equal\n ${n}\n!\n` + Array.from({ length: n }, (_, i) => `${(1200 * (i + 1) / n).toFixed(5)} step`).join("\n");
  const e12 = E.parseScala(edo(12), "12edo.scl"), chr = E.SCALE_INFO.find((r) => r.name === "CHR");
  ok(eq(e12.pitch, Array.from({ length: 12 }, (_, i) => (i + 1) * 10000)) && e12.count === chr.count && e12.name === "12EDO" &&
     e12.title === "12-tone equal", "Scala: a 12-EDO file is CHR's twelve semitones, its name from the file");
  const e53 = E.parseScala(edo(53));
  ok(e53.count === 53 && e53.pitch[0] === 2264 && e53.pitch[52] === 120000 && e53.name === "53-TONE",
     "Scala: 53-EDO as the catalogue's 53EDO (its name from the description without a file)");
  const ji = E.parseScala("Just\n3\n5/4\n3/2   the fifth\n2\n");
  ok(eq(ji.pitch, [38631, 70196, 120000]), "Scala: ratios n/d and n, text after a pitch ignored");
  const fold = E.parseScala("Folds\n5\n-100.0\n1300.\n700.0\n700.0\n1200.0");
  ok(eq(fold.pitch, [10000, 70000, 110000, 120000]) && fold.count === 4 && fold.folded === 3,
     "Scala: degrees folded into the period, sorted, a repeat dropped");
  const bp = E.parseScala("BP\n2\n1.\n3/1");
  ok(bp.pitch.at(-1) === 190196 && bp.count === 2, "Scala: a non-octave period (the tritave)");
  const refuses = ["", "Only a title", "T\nx\n100.", "T\n3\n100.\n200.", "T\n2\n100.\n0/1", "T\n2\n100.\nabc", "T\n1\n-1200.0",
    "T\n1\n17/1", "T\n65\n" + Array.from({ length: 65 }, (_, i) => `${(i + 1) * 18}.0`).join("\n")];
  ok(refuses.every((s) => { try { E.parseScala(s); return false; } catch (e) { return !!e?.message; } }),   /* (the page's Error: another realm) */
     "Scala: no count, too few pitches, a zero or bad ratio, a period down or over 4 octaves, 65 degrees: refused");
  ok(E.parseScala("T\n64\n" + Array.from({ length: 64 }, (_, i) => ((i + 1) * 18.75).toFixed(2)).join("\n")).count === 64,
     "Scala: 64 degrees taken");
  ok(E.tuneName("C:\\scl\\my long name.SCL") === "MY LONG" && E.tuneName("é.scl") === "USER", "Scala: a slot name of 7 printable characters");

  const m = E.makeMockDevice({ auto: false });
  const link = new E.Link((d) => [...m.access.outputs.values()][0].send(d), { timeout: 100 });
  [...m.access.inputs.values()][0].onmidimessage = (e) => link.receive(e.data);
  const rq = (r) => link.request(r), C = E.CMD, tune = (op, ...a) => rq(E.req.tune(op, ...a)).then((r) => E.parse[C.TUNE](r));
  const info = E.parse[C.INFO](await rq(E.req.info()));
  ok(info.tune?.slots === 4 && info.tune.degrees === 64, "TUNE: INFO advertises four slots of 64 degrees");
  let r = E.parse[C.TUNE](await rq(E.req.tunePut(2, ji)));
  ok(!r.rc && r.slot === 2, "TUNE: put a tuning in USR3");
  r = await tune(1, 2);
  ok(!r.rc && r.name === "JUST" && r.title === "Just" && eq(r.pitch, ji.pitch), "TUNE: get it back, its degrees as sent");
  r = await tune(0);
  ok(!r.rc && r.list.length === 4 && r.list[2].count === 3 && !r.list[0].count && r.sel === 0, "TUNE: the list, slot by slot");
  r = await tune(4, 3);
  ok(!r.rc && r.sel === 3, "TUNE: select it (TUNING USR3)");
  r = E.parse[C.TUNE](await rq(E.req.tunePut(0, { ...ji, pitch: [70196, 38631, 120000] })));
  ok(r.rc === 1 && !(await tune(0)).list[0].count, "TUNE: unsorted degrees refused");
  await rq(E.req.project(1, 3));
  await tune(3, 2);
  r = await tune(0);
  ok(!r.list[2].count && r.sel === 0, "TUNE: clear the slot TUNING plays: TUNING OFF");
  await rq(E.req.project(0, 3));
  r = await tune(0);
  ok(r.list[2].count === 3 && r.sel === 3, "TUNE: a project loaded brings its tunings back");
  r = await tune(4, 5);
  ok(r.rc === 1, "TUNE: a selection past the slots refused");
}

/* a port named "FM-1" (macOS keeps the first name it saw) is taken only when it answers the INFO handshake */
async function portDiscovery() {
  const rename = (m, name) => { for (const p of [...m.access.inputs.values(), ...m.access.outputs.values()]) p.name = name; return m; };
  const silent = (name) => {
    const i = { id: "s-in", name, type: "input", state: "connected", onmidimessage: null };
    const o = { id: "s-out", name, type: "output", state: "connected", send() {} };
    return { inputs: new Map([[i.id, i]]), outputs: new Map([[o.id, o]]) };
  };
  let m = rename(E.makeMockDevice({ auto: false }), "FM-1");
  let r = await E.findDevicePorts(m.access);
  ok(r.input === m.access.inputs.get("mock-in") && !r.notTessera, "ports: an \"FM-1\" port that answers as Tessera connects");
  m.stop();
  m = rename(E.makeMockDevice({ auto: false }), "fm1 MIDI");
  r = await E.findDevicePorts(m.access);
  ok(!!r.input, "ports: \"fm1\" matches case-insensitively");
  m.stop();
  const t0 = Date.now();
  r = await E.findDevicePorts(silent("FM-1"));
  ok(r.notTessera === true && !r.input && Date.now() - t0 < 2000, "ports: an \"FM-1\" port that does not answer is not Tessera (short timeout)");
  r = await E.findDevicePorts(silent("USB Midi Keyboard"));
  ok(!r.input && !r.notTessera, "ports: other names are never probed");
  let probed = 0;
  m = rename(E.makeMockDevice({ auto: false }), "Tessera FM-1");
  r = await E.findDevicePorts(m.access, async () => { probed++; return true; });
  ok(!!r.input && probed === 0, "ports: \"Tessera FM-1\" connects as before, without a probe");
  m.stop();
  /* both: the Tessera-named pair wins over an FM-1 one */
  m = rename(E.makeMockDevice({ auto: false }), "Tessera FM-1");
  const fm = silent("FM-1");
  const both = { inputs: new Map([...fm.inputs, ...m.access.inputs]), outputs: new Map([...fm.outputs, ...m.access.outputs]) };
  r = await E.findDevicePorts(both);
  ok(r.input === m.access.inputs.get("mock-in"), "ports: a Tessera name is preferred over an FM-1 name");
  m.stop();
  /* a silent FM-1 first, then an answering one */
  m = rename(E.makeMockDevice({ auto: false }), "FM-1");
  const both2 = { inputs: new Map([...fm.inputs, ...m.access.inputs]), outputs: new Map([...fm.outputs, ...m.access.outputs]) };
  r = await E.findDevicePorts(both2);
  ok(r.input === m.access.inputs.get("mock-in"), "ports: a confirmed FM-1 is picked over a silent one");
  m.stop();
}

async function editorSessions() {
  const state = html.slice(html.indexOf("let busy = 0;"), html.indexOf("let dragging", html.indexOf("let busy = 0;")));
  const requests = html.slice(html.indexOf("function assertSession(d)"), html.indexOf("/* the whole connect sequence */"));
  const loading = html.slice(html.indexOf("async function load(d)"), html.indexOf("async function getDescOrNull"));
  const library = html.slice(html.indexOf("async function libOp(fn)"), html.indexOf("const checkRc", html.indexOf("async function libOp(fn)")));
  let shown = 0, adopted, adoptStarted;
  const nodes = new Map();
  const noop = () => {};
  const S = vm.runInNewContext(`let dev = null, lastDump = 0, libBusy = false; ${state} ${requests} ${loading} ${library}
    ;({ beginBusy, resetBusy, sessionRequest, load, libOp,
       setDevice: d => { dev = d; }, count: () => busy })`, {
    Date, Error,
    $: id => { if (!nodes.has(id)) nodes.set(id, {}); return nodes.get(id); },
    CMD: { INFO: 1, PROJECT: 2, SMP_INFO: 3, DUMP: 4 },
    parse: { 1: r => r, 2: () => ({ used: false }), 3: () => ({}), 4: r => r },
    req: { info: () => "info", project: () => "project", smpInfo: () => "sample", dump: () => "dump" },
    paramKeys: noop, libAdopt: () => { adoptStarted?.(); return adopted || Promise.resolve(); },
    buildUI: () => { shown++; }, renderPanels: noop, loadSteps: noop, readTunings: noop, readTemplates: noop, readTxDesc: noop, readTx: noop, showOtherEditor: noop,
    startWatch: async () => false, renderLive: noop, renderLib: noop,
    renderBank: noop, updateBrowser: noop, renderSysinfo: noop, sayK: noop, report: noop, syncPreferences: noop,
    writesDevice: r => r === "write", t: k => k, maybeReload: noop, blockedReload: false, renderEdit: noop, setTimeout,
  });
  const oldRelease = S.beginBusy();
  S.resetBusy();
  const newRelease = S.beginBusy();
  oldRelease();
  ok(S.count() === 1, "editor: old completion cannot release new connection's busy count");
  newRelease(); newRelease(); oldRelease();
  ok(S.count() === 0, "editor: operation release is idempotent and never goes negative");

  let resolve;
  const d = { link: { request: () => new Promise(r => { resolve = r; }) } };
  S.setDevice(d);
  const stale = S.sessionRequest(d, "dump").then(() => null, e => e);
  S.setDevice({}); resolve({});
  ok((await stale)?.message === "closed", "editor: late reply from an unplugged device is rejected");
  let sent = 0;
  d.link.request = async () => { sent++; };
  const wrong = await S.sessionRequest(d, "write").then(() => null, e => e);
  ok(wrong?.message === "closed" && sent === 0, "editor: captured request cannot write through a replacement connection");
  /* #609: a connection is read-only until "Edit the FM-1" is on */
  const ro = { link: { request: async () => { sent++; return "ok"; } } };
  S.setDevice(ro); sent = 0;
  const blocked = await S.sessionRequest(ro, "write").then(() => null, e => e);
  ok(blocked?.message === "editBlocked" && sent === 0, "editor (#609): a write is not sent while editing is off");
  ok(await S.sessionRequest(ro, "dump") === "ok" && sent === 1, "editor (#609): reads go out while editing is off");
  ro.editOn = true;
  ok(await S.sessionRequest(ro, "write") === "ok" && sent === 2, "editor (#609): a write goes out once editing is on");

  const old = { link: { request: () => new Promise(r => { resolve = r; }) } };
  S.setDevice(old);
  const loadingOld = S.load(old).then(() => null, e => e);
  S.resetBusy(); S.setDevice({});
  const currentRelease = S.beginBusy();
  resolve({});
  ok((await loadingOld)?.message === "closed" && !shown && S.count() === 1,
     "editor: interrupted initial load cannot paint or unlock a new session");
  currentRelease();

  adopted = new Promise(r => { resolve = r; });
  const reachedAdoption = new Promise(r => { adoptStarted = r; });
  const next = { pdesc: [], gdesc: [], names: [], slotUsed: [], link: { request: async kind =>
    kind === "info" ? { pcount: 0, gcount: 0, nengines: 0 } : {} } };
  S.setDevice(next);
  const loadingNext = S.load(next).then(() => null, e => e);
  await reachedAdoption;
  S.resetBusy(); S.setDevice({}); resolve();
  ok((await loadingNext)?.message === "closed" && !shown && S.count() === 0,
     "editor: unplug during library adoption aborts the old load");
  adopted = null;
  S.setDevice(next);
  await S.load(next);
  ok(shown === 1 && S.count() === 0, "editor: a current connection still completes its initial load");

  const savedDevice = { link: { request: async () => { sent++; } } };
  sent = 0;
  S.setDevice(savedDevice);
  const storageWait = new Promise(r => { resolve = r; });
  const copying = S.libOp(async (device, request) => { await storageWait; await request("save"); });
  S.resetBusy(); S.setDevice({}); resolve();
  await copying;
  ok(!sent && S.count() === 0, "editor: library storage delay cannot send a save to a new device");
}

function editorTabs() {
  const tabs = [...html.matchAll(/<button role="tab" data-tab="(\w+)"/g)].map((x) => x[1]);
  const panels = [...html.matchAll(/<section class="panel" id="p-(\w+)" data-tab="(\w+)"/g)].map((x) => [x[1], x[2]]);
  const TABS = JSON.parse((/const TABS = (\[[^\]]*\]);/.exec(html) || [])[1] || "[]");
  ok(tabs.length === 8 && js(tabs) === js(TABS) && js(panels.map((x) => x[1])) === js(TABS) && panels.every(([a, b]) => a === b),
    `editor: ${tabs.length} tabs, one panel each (${tabs.join(" ")})`);
  ok(/localStorage\.setItem\(TAB_KEY/.test(html) && /try \{ localStorage/.test(html) && /history\.replaceState\([^)]*"#" \+ name\)/.test(html)
    && /addEventListener\("hashchange"/.test(html), "editor: last tab in localStorage (try/catch) and in the URL hash");
  /* every string key in both languages */
  const tb = html.slice(html.indexOf("const TEXT = {"), html.indexOf("\n};", html.indexOf("const TEXT = {")) + 2);
  const TEXT = vm.runInNewContext(tb.replace("const TEXT =", "(") + ")");
  const en = new Set(Object.keys(TEXT.en)), langs = Object.keys(TEXT);
  const used = new Set([...html.matchAll(/data-t="(\w+)"|\bt\("(\w+)"\)|sayK\("(\w+)"|hint = "(\w+)"/g)].map((x) => x[1] || x[2] || x[3] || x[4]));
  for (const k of ["needDevice", "smpNone", "bankConnect", "bankNone", "selectedTrack", "selectTrack", "notesHelp", "live", "polling"]) used.add(k);
  const miss = [...used].filter((k) => !en.has(k));
  const odd = langs.flatMap((l) => [...en].filter((k) => typeof TEXT[l][k] !== "string").map((k) => l + "." + k)
    .concat(Object.keys(TEXT[l]).filter((k) => !en.has(k)).map((k) => l + "." + k + " (not in en)")));
  const holes = langs.flatMap((l) => [...en].filter((k) => typeof TEXT[l][k] === "string"
    && js((TEXT.en[k].match(/\{\w+\}/g) || []).sort()) !== js((TEXT[l][k].match(/\{\w+\}/g) || []).sort())).map((k) => l + "." + k));
  ok(!miss.length && !odd.length && !holes.length, `editor: ${en.size} strings in ${langs.join(" ")} (${used.size} used${miss.length ? ", not in en " + miss : ""}${odd.length ? ", missing " + odd.slice(0, 8) : ""}${holes.length ? ", {placeholders} differ " + holes : ""})`);
  const emenu = [...html.matchAll(/<option value="(\w+)" lang=/g)].map((x) => x[1]);
  const ELANGS = JSON.parse((/const LANGS = (\[[^\]]*\])/.exec(html) || [])[1] || "[]");
  ok(js([...emenu].sort()) === js([...langs].sort()) && js([...ELANGS].sort()) === js([...langs].sort())
    && /localStorage\.setItem\(LANG_KEY/.test(html) && /LANG_KEY = "tessera-lang"/.test(html), `editor: language menu = LANGS = TEXT, kept in tessera-lang`);
  /* the installer: every language has every English string, every string the page uses is there, and the header's
     language menu offers exactly the languages it has */
  {
    const ih = readFileSync(join(HERE, "index_pkg.html"), "utf8");
    const itb = ih.slice(ih.indexOf("const TEXT = {"), ih.indexOf("\n};", ih.indexOf("const TEXT = {")) + 2);
    const IT = vm.runInNewContext(itb.replace("const TEXT =", "(") + ")");
    const en = Object.keys(IT.en), langs = Object.keys(IT);
    const used = new Set([...ih.matchAll(/data-t="([\w-]+)"|\bt\("([\w-]+)"\)|sayK\("([\w-]+)"/g)].map((x) => x[1] || x[2] || x[3]));
    const gaps = langs.flatMap((l) => en.filter((k) => typeof IT[l][k] !== "string" || !IT[l][k].trim()).map((k) => l + "." + k)
      .concat(Object.keys(IT[l]).filter((k) => !(k in IT.en)).map((k) => l + "." + k + " (not in en)")));
    const unknown = [...used].filter((k) => !(k in IT.en));
    const menu = [...ih.matchAll(/<option value="(\w+)"/g)].map((x) => x[1]);
    const LANGS = JSON.parse((/const LANGS = (\[[^\]]*\])/.exec(ih) || [])[1] || "[]");
    ok(!gaps.length && !unknown.length, `installer: ${en.length} strings in ${langs.join(" ")}${gaps.length ? ", missing " + gaps.slice(0, 8) : ""}${unknown.length ? ", not in en " + unknown : ""}`);
    ok(js([...menu].sort()) === js([...langs].sort()) && js([...LANGS].sort()) === js([...langs].sort()),
      `installer: language menu = LANGS = TEXT (${menu.join(" ")})`);
    ok(/localStorage\.setItem\(LANG_KEY/.test(ih) && /LANG_KEY = "tessera-lang"/.test(ih), "installer: picked language kept in tessera-lang");
  }
  /* the simulator page: every other language has every line the page and its script write in English */
  {
    const sh = readFileSync(join(HERE, "sim", "index.html"), "utf8");
    const ST = vm.runInNewContext(sh.slice(sh.indexOf("window.SIM_TEXT = {") + 18, sh.indexOf("\n};", sh.indexOf("window.SIM_TEXT = {")) + 2)
      .replace(/^/, "(") + ")");
    const eb = sh.indexOf("const EN_TEXT = {");
    const ENT = vm.runInNewContext("(" + sh.slice(eb + 15, sh.indexOf("\n};", eb) + 2) + ")");
    const keys = new Set([...Object.keys(ENT), ...[...sh.matchAll(/data-[th]="(\w+)"/g)].map((x) => x[1])]);
    const used = [...sh.matchAll(/\btr\("(\w+)"/g)].map((x) => x[1]).filter((k) => !keys.has(k));
    const gaps = Object.keys(ST).flatMap((l) => [...keys].filter((k) => typeof ST[l][k] !== "string").map((k) => l + "." + k)
      .concat(Object.keys(ST[l]).filter((k) => !keys.has(k)).map((k) => l + "." + k + " (unknown)")));
    const holes = Object.keys(ST).flatMap((l) => Object.keys(ENT).filter((k) => typeof ST[l][k] === "string"
      && js((ENT[k].match(/\{\w+\}/g) || []).sort()) !== js((ST[l][k].match(/\{\w+\}/g) || []).sort())).map((k) => l + "." + k));
    const smenu = [...sh.matchAll(/<option value="(\w+)" lang=/g)].map((x) => x[1]);
    ok(!gaps.length && !used.length && !holes.length && js([...smenu].sort()) === js(["en", ...Object.keys(ST)].sort()),
      `simulator: ${keys.size} lines in en ${Object.keys(ST).join(" ")}${gaps.length ? ", missing " + gaps.slice(0, 8) : ""}${used.length ? ", no English for " + used : ""}${holes.length ? ", {placeholders} differ " + holes : ""}`);
  }
  /* the project page: every other language has every piece of the page, with the same links and release marks */
  {
    const hh = readFileSync(join(HERE, "home", "index.html"), "utf8");
    const hb = hh.indexOf("window.HOME_TEXT = {");
    const HT = vm.runInNewContext("(" + hh.slice(hb + 19, hh.indexOf("\n};", hb) + 2) + ")");
    const EN = {};
    for (const m of hh.matchAll(/<(\w+) data-h="(\w+)"[^>]*>/g)) {         /* the element's markup, to its own closing tag */
      const rest = hh.slice(m.index + m[0].length), tag = new RegExp(`<(/?)${m[1]}\\b[^>]*>`, "g");
      for (let d = 1, t; (t = tag.exec(rest));) if (!(d += t[1] ? -1 : 1)) { EN[m[2]] = rest.slice(0, t.index); break; }
    }
    EN.themeLight = "Day"; EN.themeDark = "Night"; EN.loopsPause = "Pause the screens"; EN.loopsPlay = "Play the screens";
    const marks = (v) => js([...v.matchAll(/href="([^"]*)"|@\w+@/g)].map((x) => x[1] ?? x[0]).sort());
    const gaps = [], links = [];
    for (const [l, T] of Object.entries(HT)) {
      for (const k of Object.keys(EN)) if (typeof T[k] !== "string") gaps.push(l + "." + k); else if (marks(T[k]) !== marks(EN[k])) links.push(l + "." + k);
      for (const k of Object.keys(T)) if (!(k in EN)) gaps.push(l + "." + k + " (unknown)");
    }
    const hmenu = [...hh.matchAll(/<option value="(\w+)" lang=/g)].map((x) => x[1]);
    const HL = JSON.parse((/var LANGS = (\[[^\]]*\])/.exec(hh) || [])[1] || "[]");
    ok(!gaps.length && !links.length && js([...hmenu].sort()) === js(["en", ...Object.keys(HT)].sort()) && js(HL) === js(hmenu)
      && /LANG_KEY = "tessera-lang"/.test(hh),
      `project page: ${Object.keys(EN).length} pieces in en ${Object.keys(HT).join(" ")}${gaps.length ? ", missing " + gaps.slice(0, 8) : ""}${links.length ? ", links or marks differ " + links.slice(0, 8) : ""}`);
  }
  /* the row of projects (family/family.js): every language has English's words, every project its logo here and words */
  {
    const m = { exports: {} };
    vm.runInNewContext(readFileSync(join(HERE, "family", "family.js"), "utf8"), { module: m, document: {} });
    const { FAMILY: F, WORDS: W } = m.exports, all = F.flatMap((g) => g[1]), need = Object.keys(W.en).sort(), bad = [];
    for (const [l, T] of Object.entries(W)) if (js(Object.keys(T).sort()) !== js(need) || Object.values(T).some((v) => !v)) bad.push(l);
    for (const g of F) if (!W.en[g[0]]) bad.push(g[0]);
    for (const f of all) if (!W.en[f[0]] || !W.en[f[5]] || !existsSync(join(HERE, "family", f[3])) || !existsSync(join(HERE, "family", f[3].replace(".", "-day."))) || !/^#[0-9a-f]{6}$/.test(f[6])) bad.push(f[0]);
    ok(!bad.length && all.length >= 8 && Object.keys(W).length === 8, `family row: ${all.length} projects in ${Object.keys(W).join(" ")}${bad.length ? ", wrong " + bad : ""}`);
  }
  /* the page script parses (the browser's view of it) */
  const script = html.slice(html.indexOf("<script>") + 8, html.lastIndexOf("</script>"));
  let err = null;
  try { new vm.Script(script); } catch (e) { err = e.message; }
  ok(!err, "editor: page script compiles" + (err ? ` (${err})` : ""));
  /* the interface's own scope has the helpers it calls (clamp was only inside the mock's and a converter's: the Map tab's
     energy points, arrow keys, SKIP and DEPTH threw, 2026-12-15) */
  const uiPart = script.slice(script.indexOf("/*PROTO-END*/"));
  const bare = ["clamp", "sleep", "el", "sv"].filter((f) => new RegExp(`[^.\\w]${f}\\(`).test(uiPart) && !new RegExp(`^const ${f} = `, "m").test(uiPart));
  ok(!bare.length, "editor: the interface defines the helpers it calls" + (bare.length ? `, not ${bare}` : ""));
  ok(!/#[0-9a-f]{3,6}\b/i.test(html.slice(html.indexOf("[hidden]") - 6000, html.indexOf("[hidden]")).replace(/:root[^}]*\}/g, "")),
    "editor: no colours beyond the black / white tokens in the new styles");
}

/* ------------------------------------------------- editor icons (Fukiai) --- */
function editorIcons() {
  const blk = html.slice(html.indexOf("const GLYPH = {"), html.indexOf("};", html.indexOf("const GLYPH = {")));
  const names = new Set([...blk.matchAll(/(\w+): 0x[0-9A-F]{4}/g)].map((m) => m[1]));
  const used = new Set([...html.matchAll(/data-ic="(\w+)"|ic: "(\w+)"|: "((?:waveform|function|symbol|control|port|ui|note)_\w+)"/g)].map((m) => m[1] || m[2] || m[3]));
  const missing = [...used].filter((n) => !names.has(n));
  ok(names.size > 0 && !missing.length, `editor: every icon name is in GLYPH (${used.size} used${missing.length ? ", missing " + missing : ""})`);
  const ttf = existsSync(join(HERE, "fukiai.ttf")) && readFileSync(join(HERE, "fukiai.ttf"));
  ok(ttf && ttf.readUInt32BE(0) === 0x00010000 && existsSync(join(HERE, "FUKIAI-LICENSE.txt")) && html.includes('href="FUKIAI-LICENSE.txt"'),
    "editor: fukiai.ttf and FUKIAI-LICENSE.txt next to editor.html");
  ok(/html:not\(\.fk\) \.ic \{ display: none; \}/.test(html) && html.includes('classList.add("fk")'), "editor: icons hidden until the font has loaded");
}

/* ------------------------------------------- user samples: JS == sampleio.py --- */
function wav(sr, ch, bits, float, frames, f) {
  const bps = bits / 8, data = Buffer.alloc(frames * ch * bps);
  for (let i = 0; i < frames; i++) for (let c = 0; c < ch; c++) {
    const v = f(i, c), o = (i * ch + c) * bps;
    if (float) data.writeFloatLE(v, o);
    else if (bits === 8) data[o] = Math.max(0, Math.min(255, Math.round(v * 127 + 128)));
    else if (bits === 16) data.writeInt16LE(Math.round(v * 32000), o);
    else if (bits === 24) data.writeIntLE(Math.round(v * 8000000), o, 3);
  }
  const fmt = Buffer.alloc(16);
  fmt.writeUInt16LE(float ? 3 : 1, 0); fmt.writeUInt16LE(ch, 2); fmt.writeUInt32LE(sr, 4);
  fmt.writeUInt32LE(sr * ch * bps, 8); fmt.writeUInt16LE(ch * bps, 12); fmt.writeUInt16LE(bits, 14);
  const chunk = (id, b) => Buffer.concat([Buffer.from(id), Buffer.from(Uint32Array.of(b.length).buffer), b]);
  const body = Buffer.concat([Buffer.from("WAVE"), chunk("fmt ", fmt), chunk("data", data)]);
  return Buffer.concat([Buffer.from("RIFF"), Buffer.from(Uint32Array.of(body.length).buffer), body]);
}

function samplesMatch() {
  const dir = mkdtempSync(join(tmpdir(), "melodee-web-"));
  const files = [
    ["tone_A4.wav", wav(44100, 1, 16, false, 9000, (i) => Math.sin(i * 0.0627) * Math.exp(-i / 4000))],
    ["pad C3.wav", wav(48000, 2, 24, false, 7000, (i, c) => Math.sin(i * (c ? 0.031 : 0.0313)) * 0.7)],
    ["Bb2 float.wav", wav(22050, 1, 32, true, 5000, (i) => ((i % 97) / 48 - 1) * 0.5)],
    ["BD1 lofi.wav", wav(96000, 1, 8, false, 12000, (i) => Math.sin(i * 0.01) * Math.exp(-i / 3000))],
  ].map(([n, b]) => { const p = join(dir, n); writeFileSync(p, b); return p; });
  const zones = files.map((p) => {
    const w = E.parseWav(readFileSync(p));
    const s = E.normalize(E.resample(w.x, w.sr, E.SMP.RATE));
    return { s, root: E.rootFromName(p.split("/").pop().replace(/\.[^.]*$/, "")) };
  });
  const js = E.buildSlot("Mix ä 12345", zones);
  execFileSync("python3", [join(HERE, "../tools/fm1_sample_upload.py"), "build", "Mix ä 12345", join(dir, "slot"), ...files]);
  const pyHdr = readFileSync(join(dir, "slot.hdr")), pyData = readFileSync(join(dir, "slot.bin"));
  ok(eq(js.hdr, pyHdr) && eq(js.data, pyData), `samples: editor == sampleio.py (${files.length} WAV formats, ${js.data.length} B)`);
  /* recording / trimming: takeSample (a cut of the raw input, faded at the cuts, normalised), autoTrim */
  const R = E.SMP.RATE, raw = new Float64Array(R);       /* 1 s: silence, a tone from 0.25 to 0.6 s, silence */
  for (let i = Math.round(R * 0.25); i < Math.round(R * 0.6); i++) raw[i] = Math.sin(i * 0.2) * 0.3;
  ok(eq(E.takeSample(raw, 0, raw.length), E.normalize(raw)) && eq(E.takeSample(raw, -9, 1e9), E.normalize(raw)),
    "samples: the whole input == normalize (files load as before); the ends are clamped");
  const [a, b] = E.autoTrim(raw), on = Math.round(R * 0.25), off = Math.round(R * 0.6);
  ok(a <= on && on - a <= Math.round(R * 0.005) + 2 && b >= off - 2 && b - off <= Math.round(R * 0.02) + 1,
    `samples: autoTrim finds the sound (${a}..${b} for ${on}..${off}: 5 ms before, 20 ms after)`);
  ok(E.autoTrim(new Float64Array(500)).join() === "0,500", "samples: autoTrim of silence keeps all");
  const cut = E.takeSample(raw, on + 1000, on + 3000);
  let pk = 0;
  for (const v of cut) pk = Math.max(pk, Math.abs(v));
  ok(cut.length === 2000 && cut[0] === 0 && Math.abs(cut[1999]) < 1000 && pk === 30000 &&
     Math.abs(cut[22]) < Math.abs(cut[22 + 63]) + 30000 * 0.6,
    "samples: a cut: its length, faded to 0 at both cut ends, peak normalised");

  /* the trimming view: zoom at the pointer, at least 256 samples, inside the input; pan; out to all */
  {
    const n = 22050;
    let v = E.zoomView(n, 0, n, 0.5, 0.5, 0);
    const z1 = v[1] - v[0] === 11025 && v[0] === 5513;                     /* x2 around the middle */
    v = E.zoomView(n, 0, n, 0.1, 0.25, 0);
    const under = Math.abs((v[0] + 0.1 * (v[1] - v[0])) - 0.1 * n) <= 1;    /* the pointer's sample stays */
    let w = [0, n];
    for (let i = 0; i < 60; i++) w = E.zoomView(n, w[0], w[1], 0.97, 0.8, 0);
    const minOk = w[1] - w[0] === 256 && w[1] <= n;
    const p = E.zoomView(n, 1000, 3000, 0.5, 1, 0.1), edge = E.zoomView(n, 21000, 22000, 0.5, 1, 1);
    const out = E.zoomView(n, 1000, 3000, 0.5, 100, 0);
    ok(z1 && under && minOk && p[0] === 1200 && p[1] === 3200 && edge[1] === n && out.join() === `0,${n}`,
      "samples: trim view: zoom at the pointer, 256 samples at least, inside the input, pan, out to all");
  }
}

/* ------------------------------------------------------- packages: JS == Python --- */
async function packages() {
  const pkg = join(HERE, "../build/tessera.fwsc");
  if (!existsSync(pkg)) {
    console.log("packages: skipped (run ./build.sh first)");
    return;
  }
  const raw = readFileSync(pkg);
  const logical = py(`import sys; raw = open(sys.argv[1], "rb").read()
sys.stdout.buffer.write(b"".join(raw[i * 48:i * 48 + 47] for i in range(20)) + raw[960:])`, pkg);
  ok(eq(logicalImage(raw), logical), "fm1pkg.js logicalImage");
  const product = py(`import sys; sys.path.insert(0, "tools")
from fm1_install import product_of
print(product_of(open(sys.argv[1], "rb").read()), end="")`, pkg).toString();
  ok(/^FM-1_8\d\d$/.test(productOf(raw)) && productOf(raw) === product,
    "fm1pkg.js productOf == Python (development and release identities)");
}

/* ------------------------------------------------- update protocol (fm1ota.js) --- */
const HS = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
const UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];

/* an FM-1 on WebMIDI: identity, then "device asks, host answers" reads of the image */
class FakeFM1 {
  constructor(image, { unplugAfter = Infinity, identity = "FM-1_015", afterWrite = "FM-1_900", loader = TESSERA_LOADER } = {}) {
    this.afterWrite = afterWrite; this.loader = loader;     // the loader step 1 starts (the package's own)
    this.image = image; this.unplugAfter = unplugAfter; this.served = 0; this.bad = 0;
    this.access = { inputs: new Map(), outputs: new Map() };
    this.boot(identity, identity === "FM-1_015" ? "FM-1" : "Tessera FM-1");
  }
  boot(identity, name) {
    this.identity = identity; this.waiting = null; this.queue = [];
    for (const m of [this.access.inputs, this.access.outputs]) { for (const p of m.values()) p.state = "disconnected"; m.clear(); }
    const id = Math.random().toString(36).slice(2);
    this.input = { id: "i" + id, name, state: "connected", onmidimessage: null, open: async () => {} };
    this.output = { id: "o" + id, name, state: "connected", open: async () => {}, send: (d) => {
      if (this.output.state !== "connected") throw new Error("InvalidStateError");
      setTimeout(() => this.rx(Array.from(d)), 1);
    } };
    this.access.inputs.set(this.input.id, this.input);
    this.access.outputs.set(this.output.id, this.output);
  }
  tx(bytes) { const i = this.input; setTimeout(() => { if (i.state === "connected" && i.onmidimessage) i.onmidimessage({ data: Uint8Array.from(bytes) }); }, 1); }
  rx(d) {
    if (eq(d, HS)) {
      const t = [...new TextEncoder().encode(this.identity)];
      const body = [0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)];
      this.tx([0xF0, ...pack7(body), 0xF7]);
    } else if (eq(d, UPGRADE)) {
      this.queue = this.identity.startsWith("ota-")
        ? [...Array.from({ length: 6 }, (_, k) => [k * 512, 512]), [0xF0000000, 8]]
        : [[0, 64], [0x40, 160], [0x1000, 512], [0xE0000000, 8]];
      this.next();
    } else if (this.waiting) {
      const u = unpack7(d.slice(1, -1));
      const [addr, len] = this.waiting;
      const got = u.slice(14, 14 + (addr >= 0xE0000000 ? 8 : len));
      const want = addr >= 0xE0000000 ? [...new TextEncoder().encode("success"), 0] : Array.from(this.image.subarray(addr, addr + len));
      if (!eq(got, want)) this.bad++;
      this.waiting = null;
      this.served++;
      if (this.served >= this.unplugAfter) { this.input.state = this.output.state = "disconnected"; return; }
      if (addr === 0xE0000000) setTimeout(() => this.boot(this.loader, this.loader === STOCK_LOADER ? "FM-1" : "Tessera Update"), 300);
      else if (addr === 0xF0000000) setTimeout(() => this.boot(this.afterWrite, this.afterWrite === "FM-1_015" ? "FM-1" : "Tessera FM-1"), 300);
      else this.next();
    }
  }
  next() {
    const r = this.queue.shift();
    if (!r) return;
    this.waiting = r;
    const [addr, len] = r;
    const u = [0, 0x59, 0x30, 0, 0, 0, 0, addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF, len & 0xFF, len >> 8, 0];
    let s = 0;
    for (let i = 6; i < 14; i++) s += u[i];
    u.push(~s & 0xFF);
    this.tx([0xF0, ...pack7(u), 0xF7]);
  }
}

async function updater() {
  const image = Uint8Array.from({ length: 0x2000 }, (_, i) => (i * 7) & 0xFF);
  const dev = new FakeFM1(image);
  const steps = [];
  const got = await new Updater(dev.access).install(image, "FM-1_900", (k) => steps.push(k), TESSERA_LOADER);
  ok(got === "FM-1_900" && dev.bad === 0 && steps.includes("write") && steps.at(-1) === "done",
    `fm1ota.js: install: running firmware -> loader -> Tessera (${dev.served} reads)`);

  const stock = new FakeFM1(image, {identity:"FM-1_83772011", afterWrite:"FM-1_015", loader:STOCK_LOADER});
  const restored = await new Updater(stock.access).install(image, "FM-1_015", null, STOCK_LOADER);
  ok(restored === "FM-1_015" && stock.bad === 0, "fm1ota.js: a Tessera returns to stock V15 through the official loader");
  // each package goes only to its own loader: the official one would write a Tessera package's head
  // over the boot data, Tessera's would write only V15's application
  const pairs = [["FM-1_015", STOCK_LOADER, TESSERA_LOADER], ["FM-1_83772011", TESSERA_LOADER, STOCK_LOADER]];
  const refused = await Promise.all(pairs.map(async ([product, own, other]) => {   // ~5 s each
    const wrong = new FakeFM1(image, {identity:"FM-1_83772011", afterWrite:product, loader:other});
    const err = await new Updater(wrong.access).install(image, product, null, own).then(() => null, (x) => x);
    return err && err.code === "wrongloader" && err.detail === other && wrong.served === 4 && wrong.identity === other;
  }));
  for (const [i, [product, own, other]] of pairs.entries()) {
    ok(refused[i], `fm1ota.js: ${product} is not written when step 1 starts ${other}`);
    const waiting = new FakeFM1(image, {afterWrite:product});
    waiting.boot(other, "Melodee Update");
    const resumedWrong = await new Updater(waiting.access).resume(image, null, product, own);
    ok(resumedWrong === false && waiting.served === 0 && waiting.identity === other,
      `fm1ota.js: ${product} never resumes in ${other}`);
  }
  const unnamed = new FakeFM1(image);
  unnamed.boot(TESSERA_LOADER, "Tessera Update");
  ok(await new Updater(unnamed.access).resume(image, null, "FM-1_900") === false && unnamed.served === 0,
    "fm1ota.js: resume without the package's loader identity writes nothing");
  const recovery = new FakeFM1(image, {afterWrite:"FM-1_015"});
  recovery.boot(STOCK_LOADER, "FM-1");
  const resumed = await new Updater(recovery.access).resume(image, null, "FM-1_015", STOCK_LOADER);
  ok(resumed && recovery.identity === "FM-1_015" && recovery.bad === 0,
    "fm1ota.js: an interrupted return to stock resumes in the official loader");

  const dev2 = new FakeFM1(image, { unplugAfter: 3 });
  dev2.boot(TESSERA_LOADER, "Melodee Update");   // a loader from an earlier version
  const t0 = Date.now();
  const done = await new Updater(dev2.access).resume(image, null, null, TESSERA_LOADER);
  ok(done === false && Date.now() - t0 < 6000, "fm1ota.js: unplugged during the write -> stops at once");

  const dev3 = new FakeFM1(image, { unplugAfter: 2 });
  const e = await new Updater(dev3.access).install(image, "FM-1_900", null, TESSERA_LOADER).then(() => null, (x) => x);
  ok(e && e.code === "lost" && e.lastRead === 0x40, "fm1ota.js: unplugged in step 1 -> error code 'lost', last read address");
  const none = new Updater({ inputs: new Map(), outputs: new Map() });
  none.findMs = 0;
  const e2 = await none.install(image, "FM-1_900", null, TESSERA_LOADER).then(() => null, (x) => x);
  ok(e2 && e2.code === "notfound", "fm1ota.js: no device -> error code 'notfound'");

  // #743: a port another app holds (Windows: one owner per MIDI port) is reported as busy, with its name
  const held = new FakeFM1(image);
  held.input.open = async () => { throw new Error("InvalidAccessError"); };
  const hu = new Updater(held.access);
  hu.findMs = 0;
  const e3 = await hu.install(image, "FM-1_900", null, TESSERA_LOADER).then(() => null, (x) => x);
  ok(e3 && e3.code === "busy" && e3.detail === held.input.name && held.served === 0,
    "fm1ota.js: a MIDI port held by another app -> error code 'busy' naming the port, nothing sent");

  // #743: an FM-1 that answers only after a moment (still starting, port just listed) is still found
  const late = new FakeFM1(image);
  const answer = late.rx.bind(late), t1 = Date.now();
  late.rx = (d) => { if (Date.now() - t1 > 2500) answer(d); };
  const got2 = await new Updater(late.access).install(image, "FM-1_900", null, TESSERA_LOADER);
  ok(got2 === "FM-1_900" && late.bad === 0, "fm1ota.js: an FM-1 that answers after ~2.5 s is found, not 'notfound'");

  // a port whose open() never settles (the FM-1 restarting) does not stop the search: its time limit holds, and fresh
  // ports (renew) are looked at on the next pass
  const stuck = new FakeFM1(image), fresh = new FakeFM1(image);
  stuck.input.open = () => new Promise(() => {});
  const su = new Updater(stuck.access), t2 = Date.now();
  su.renew = null;
  const none2 = await su.waitFor(() => true, 1000, true);
  ok(none2 === null && Date.now() - t2 < 5000, "fm1ota.js: a port that never opens: the search ends at its limit");
  let asked = 0;
  su.renew = async () => (++asked < 2 ? stuck.access : fresh.access);
  const back = await su.waitFor(() => true, 20000, true);
  ok(back && asked === 2, "fm1ota.js: .. and a fresh list of ports finds the FM-1");
}

async function patternProtocol() {
  const base = [65,0,14,92,27,64,84,...Array(14).fill(0),4];
  const info = E.parse[E.CMD.INFO]([...base,0,0x55,1,9,0x4d,1,64,1,0x42,1,3,0x50,1,8,16,0x46,1,8,32]);
  const nativeInfo = E.parse[E.CMD.INFO]([...base,0,0x55,1,9,0x4d,2,64,1,0x42,1,3,0x50,1,8,16,0x46,1,8,32]);
  ok(nativeInfo.motionVersion === 2 && nativeInfo.motionMax === 64 && nativeInfo.patterns === 8,
    "native motion: INFO v2 retains the tagged capabilities, v1 firmware still supported");
  ok(info.patterns === 8 && info.chainRows === 16 && info.backupCaps === 3 && info.fm6.bank === 32,"patterns: tagged INFO preserves preferences, motion, backup and FM6");
  ok(eq(E.req.pattern(2,1,7)[1],[2,1,7]) && E.parse[E.CMD.PATTERN]([2,1,0,7,127,8]).active===7,"patterns: bank selection uses its track and zero-based bank");
  const rows=[{banks:[0,2,4,7],repeat:3},{banks:[7,6,5,4],repeat:1}];
  const request=E.req.bankSong(1,rows);
  const reply=E.parse[E.CMD.BANK_SONG]([1,0,2,0,0,0,...request[1].slice(2)]);
  ok(JSON.stringify(reply.rows)===JSON.stringify(rows),"patterns: SONG carries independent banks for every track");
  let invalid=false; try { E.req.bankSong(1,[{banks:[0,1,2,8],repeat:1}]); } catch { invalid=true; }
  ok(invalid,"patterns: invalid bank-song values rejected before transport");
  const B=await import("./fm1backup.js");
  const ids=[0,1,2,3,4,5,6,7,8], manifest=[1,0,9];
  ids.forEach(id=>manifest.push(id,...B.bkU32(id===0?20224:id===1?604:0),...B.bkU32(0)));
  ok(B.bkManifest(manifest)[0].size===20224,"patterns: nine-object archives accept complete 32-bank projects");
}
async function stockRestore() {
  const installer = readFileSync(join(HERE, "index_pkg.html"), "utf8");
  const script = installer.match(/<script type="module">([\s\S]*?)<\/script>/)[1]
    .replace("/*META*/", JSON.stringify({version:"0.10",product:"FM-1_9010",pkg:{dual:"test.fwsc",single:"test-1core.fwsc"}}));
  const HEAD = {from:1024, to:1024 + 0x4000};
  // loader: the identity of the update loader the FM-1 is waiting in (false: running firmware);
  // button: "stock-go" (Return to official V15) or "go" (Install)
  async function run({skip = false, loader = false, recovery = false, supported = false, confirm = true, backupError = false, version = "MELODEE 0.9", installError = null, button = "stock-go", product = "FM-1_015"} = {}) {
    const calls = [], writes = [], elements = new Map();
    const element = (id) => {
      if (!elements.has(id)) elements.set(id, {checked:false, disabled:false, textContent:"", value:0, listeners:{},
        addEventListener(k, fn) { this.listeners[k] = fn; }});
      return elements.get(id);
    };
    const info = [...Buffer.from(version),0,0,92,0,64,84,4,
      ...(supported ? [16,0x55,1,0,0x4d,1,64,1,0x42,1,1] : [])];
    const context = vm.createContext({
      navigator:{language:"en", requestMIDIAccess:async () => ({})},
      document:{documentElement:{}, querySelectorAll:() => [], getElementById:element,
        body:{append() {}}, createElement:() => ({click() { calls.push("save"); }, remove() {}})},
      window:{addEventListener() {}},
      fetch:async () => ({ok:true, arrayBuffer:async () => new ArrayBuffer(0)}),
      productOf:() => "FM-1_9010", logicalImage:() => new Uint8Array(),
      TESSERA_LOADER, STOCK_LOADER,
      URL:{createObjectURL:() => "blob:test", revokeObjectURL() {}}, Blob, setTimeout:() => 0,
      confirm:(message) => { calls.push("confirm"); calls.push(message); return confirm; },
      Updater:class {
        async find(filter) {
          const id = loader ? {model:"ota-FM-1", text:loader} : {model:"FM-1", text:"FM-1_9010"};
          return filter(id) ? {id, link:{input:{},output:{},close() {}}} : null;
        }
        async findDevice(filter) {
          const dev = await this.find(filter);
          if (!dev) throw Object.assign(new Error("notfound"), {code:"notfound"});
          return dev;
        }
        async install(image, product, step, own) {
          calls.push("install"); writes.push([product, own]);
          if (installError) throw installError;
        }
        async resume(image, step, product, own) { calls.push("resume"); writes.push([product, own]); return true; }
      },
      BackupConnection:class {
        constructor() { calls.push("backup-open"); }
        async request() { calls.push("info"); return info; }
        close() { calls.push("backup-close"); }
      },
      captureBackup:async () => { calls.push("backup"); if (backupError) throw new Error("Backup failed"); return {}; },
    });
    vm.runInContext(script, context);
    await new Promise(resolve => setImmediate(resolve));
    vm.runInContext(`stock = {image:new Uint8Array(),product:${JSON.stringify(product)},head:${JSON.stringify(HEAD)}};`, context);
    if (button === "go") vm.runInContext("image = new Uint8Array(1);", context);
    element("stock-skip-backup").checked = skip;
    element("stock-recovery").checked = recovery;
    element("stock-skip-backup").listeners.change();
    const label = element("stock-go").textContent;
    await element(button).listeners.click();
    return {calls, writes, label, bar:element("bar").value, look:element("run").className, status:element("status").textContent, unlocked:!element("stock-skip-backup").disabled};
  }
  const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
  const fail = (code, more = {}) => Object.assign(new Error(code), {code}, more);
  let r = await run();
  ok(!r.calls.includes("install") && r.status.includes("select Skip backup") && r.calls.includes("backup-close") && r.unlocked,
    "stock: unsupported backups block flashing by default, explain opt-out");
  r = await run({skip:true});
  ok(r.calls.includes("install") && !r.calls.includes("info") && !r.calls.includes("backup-open")
    && r.calls.some(c => c.includes("without creating a backup")) && r.label.includes("without backup") && r.unlocked,
    "stock: explicit skip bypasses backup protocol and confirms data loss");
  r = await run({skip:true, confirm:false});
  ok(!r.calls.includes("install") && !r.calls.includes("resume") && r.unlocked,
    "stock: cancelling the no-backup confirmation never flashes");
  r = await run({supported:true});
  ok(r.calls.indexOf("backup") < r.calls.indexOf("save") && r.calls.indexOf("save") < r.calls.indexOf("confirm")
    && r.calls.indexOf("confirm") < r.calls.indexOf("install") && r.label.startsWith("Back up"),
    "stock: default flow saves the backup before confirmation and flashing");
  r = await run({supported:true, version:"TESSERA v2.0"});
  ok(r.calls.indexOf("backup") < r.calls.indexOf("save") && r.calls.indexOf("save") < r.calls.indexOf("install") &&
    !r.status.includes("select Skip backup"),
    "stock: a Tessera (INFO \"TESSERA ...\") backs up before going back to V15, not refused as unsupported");
  r = await run({supported:true, backupError:true});
  ok(!r.calls.includes("install") && !r.calls.includes("confirm") && r.calls.includes("backup-close") && r.unlocked,
    "stock: a failed backup never silently falls through to flashing");
  for (const b of ["go", "stock-go"]) {
    r = await run({skip:true, button:b, installError:fail("noreturn")});
    ok(r.bar === 100 && r.look === "ok" && r.status.startsWith("Installed, but") && r.unlocked,
      `installer (${b}): written but not found again: 100 % and says it is installed`);
    r = await run({skip:true, button:b, installError:fail("lost")});
    ok(r.bar !== 100 && r.look !== "ok", `installer (${b}): cut off in the middle is still a failure`);
  }
  r = await run({skip:true});
  ok(same(r.writes, [["FM-1_015", STOCK_LOADER]]), "stock: the official file goes only to the official loader");
  r = await run({loader:STOCK_LOADER});
  ok(!r.calls.includes("resume") && r.status.includes("Skip backup"),
    "stock: interrupted updates still require saved backup or explicit skip");
  r = await run({loader:STOCK_LOADER, skip:true});
  ok(r.calls.includes("resume") && r.calls.some(c => c.includes("without creating a backup")) && same(r.writes, [["FM-1_015", STOCK_LOADER]]),
    "stock: explicit skip can resume the official loader after data-loss confirmation");
  r = await run({loader:STOCK_LOADER, recovery:true});
  ok(r.calls.includes("resume") && r.calls.some(c => c.includes("Has the complete backup")),
    "stock: saved-backup recovery retains its existing confirmation");
  r = await run({loader:TESSERA_LOADER, skip:true});
  ok(r.writes.length === 0 && !r.calls.includes("confirm") && r.status.includes("Tessera's update mode"),
    "stock: never resumes in Tessera's loader, says to finish Tessera first");
  r = await run({loader:"ota-FM-1_123", recovery:true});
  ok(r.writes.length === 0 && r.status.includes("ota-FM-1_123"), "stock: an unknown loader gets nothing, named");
  r = await run({skip:true, installError:fail("stopped", {lastRead:HEAD.from + 0x200})});
  ok(r.status.includes("CHECK HEAD") && r.status.includes("Nothing was written") && r.status.includes("way back is V16"),
    "stock: V15 stopped at CHECK HEAD -> FAILED -5 explained, the unit needs V16");
  r = await run({skip:true, product:"FM-1_016", installError:fail("stopped", {lastRead:HEAD.from + 0x200})});
  ok(r.status.includes("CHECK HEAD") && r.status.includes("way back is V15") && r.status.includes("fm1_open"),
    "stock: V16 stopped at CHECK HEAD -> the unit needs V15, where to find it");
  r = await run({skip:true, product:"FM-1_016", installError:fail("stopped", {lastRead:0x40})});
  ok(r.status.includes("before 3.3") && same(r.writes, [["FM-1_016", STOCK_LOADER]]),
    "stock: V16 stopped before the head (a Tessera before 3.3 refuses its size) -> update Tessera first");
  r = await run({skip:true, installError:fail("stopped", {lastRead:0x40})});
  ok(!r.status.includes("before 3.3") && r.status.includes("Stopped"), "stock: V15 stopped before the head -> the usual message");
  r = await run({skip:true, installError:fail("stopped", {lastRead:HEAD.to})});
  ok(!r.status.includes("CHECK HEAD") && r.status.includes("Stopped"), "stock: stopped elsewhere -> the usual message");
  r = await run({skip:true, installError:fail("wrongloader", {detail:TESSERA_LOADER})});
  ok(r.status.includes("Tessera's update mode"), "stock: step 1 started Tessera's loader -> refused, explained");
  r = await run({button:"go", loader:STOCK_LOADER});
  ok(r.writes.length === 0 && r.status.includes("official update mode"), "install: never resumes in the official loader");
  r = await run({button:"go", loader:TESSERA_LOADER});
  ok(same(r.writes, [["FM-1_9010", TESSERA_LOADER]]), "install: resumes in Tessera's loader");
  r = await run({button:"go"});
  ok(same(r.writes, [["FM-1_9010", TESSERA_LOADER]]), "install: a Tessera package goes only to Tessera's loader");
}
async function installerBuilds() {
  const installer = readFileSync(join(HERE, "index_pkg.html"), "utf8");
  const script = installer.match(/<script type="module">([\s\S]*?)<\/script>/)[1]
    .replace("/*META*/", JSON.stringify({version:"1.0.2",product:"FM-1_91002",
      pkg:{dual:"melodee-1.0.2.fwsc",single:"melodee-1.0.2-1core.fwsc"},
      beta:{version:"1.1-beta1",product:"FM-1_83771100",branch:"develop",commit:"fedcba9876543210fedcba9876543210fedcba98",
        builtAt:"2026-10-13T09:00:00Z",pkg:{dual:"tessera-1.1-beta1.fwsc",single:"tessera-1.1-beta1-1core.fwsc"}},
      nightly:{version:"next-abcdef0",product:"FM-1_900",commit:"abcdef0123456789abcdef0123456789abcdef0123",builtAt:"2026-10-11T02:00:00Z",
        pkg:{dual:"melodee-nightly.fwsc",single:"melodee-nightly-1core.fwsc"}},
      synth:{version:"synth-1234567",product:"FM-1_900",branch:"synth-only",commit:"1234567890abcdef1234567890abcdef12345678",
        builtAt:"2026-10-12T08:00:00Z",pkg:{dual:"melodee-synth.fwsc",single:"melodee-synth-1core.fwsc"},editor:"../synth-editor/"},
      midi:{version:"1.0.2-tm3",product:"FM-1_91002",branch:"develop",commit:"0123456789abcdef0123456789abcdef01234567",
        builtAt:"2026-12-09T04:00:00Z",pkg:{dual:"tessera-midi.fwsc",single:"tessera-midi-1core.fwsc"},editor:"../editor-midi/"}}));
  const ALL = ["dual", "single", "beta-dual", "beta-single", "nightly-dual", "nightly-single", "synth-dual", "synth-single"];
  const fetched = [], installed = [], elements = new Map();
  const element = (id) => {
    if (!elements.has(id)) elements.set(id, {checked:id === "build-dual", disabled:false, textContent:"", value:0, listeners:{},
      addEventListener(k, fn) { this.listeners[k] = fn; }});
    return elements.get(id);
  };
  const context = vm.createContext({
    navigator:{language:"en", requestMIDIAccess:async () => ({})},
    document:{documentElement:{}, querySelectorAll:() => [], getElementById:element},
    window:{addEventListener() {}},
    fetch:async (url) => { fetched.push(url); return {ok:true, arrayBuffer:async () => new Uint8Array(Buffer.from(url)).buffer}; },
    productOf:(pkg) => /nightly|synth/.test(String.fromCharCode(...pkg)) ? "FM-1_900" : /beta/.test(String.fromCharCode(...pkg)) ? "FM-1_83771100" : "FM-1_91002", logicalImage:(pkg) => String.fromCharCode(...pkg),
    TESSERA_LOADER, STOCK_LOADER,
    Updater:class { async find() { return null; } async install(image, product) { installed.push([image, product]); } },
  });
  vm.runInContext(script, context);
  await new Promise(resolve => setImmediate(resolve));
  ok(fetched.join() === "melodee-1.0.2.fwsc" && element("status").textContent === "Tessera 1.0.2 (Tessera Synth, dual core)"
    && !element("go").disabled, "installer: the standard (dual-core) build is the default");
  element("build-dual").checked = false; element("build-single").checked = true;
  await element("build-single").listeners.change();
  const status = element("status").textContent;
  await element("go").listeners.click();
  ok(status === "Tessera 1.0.2 (Tessera Synth, single core)" && installed.length === 1 && installed[0][0] === "melodee-1.0.2-1core.fwsc"
    && installed[0][1] === "FM-1_91002" && !element("build-dual").disabled, "installer: Single core installs the single-core package");
  element("build-single").checked = false; element("build-dual").checked = true;
  await element("build-dual").listeners.change();
  await element("go").listeners.click();
  ok(fetched.length === 2 && installed[1][0] === "melodee-1.0.2.fwsc", "installer: back to standard, each package fetched once");
  const betaRevision = "fedcba9876543210fedcba9876543210fedcba98";
  for (const [kind, file, tag] of [["beta-dual", "tessera-1.1-beta1.fwsc", "dual core"], ["beta-single", "tessera-1.1-beta1-1core.fwsc", "single core"]]) {
    for (const k of ALL) element("build-" + k).checked = k === kind;
    await element("build-" + kind).listeners.change();
    ok(element("status").textContent === `Tessera 1.1-beta1 (beta, ${tag})`, "installer: the beta's label names its own version");
    await element("go").listeners.click();
    const [image, product] = installed.at(-1);
    ok(image === file + "?commit=" + betaRevision && product === "FM-1_83771100", "installer: each beta build installs the chosen package with its own identity");
  }
  ok(!element("beta-options").hidden && element("beta-version").textContent === "1.1-beta1"
    && element("beta-info").textContent === "develop · fedcba9 · 2026-10-13T09:00:00Z", "installer: the beta shows its version, source and build time");
  for (const k of ALL) element("build-" + k).checked = k === "dual";
  await element("build-dual").listeners.change();
  await element("go").listeners.click();
  ok(installed.at(-1)[1] === "FM-1_91002" && fetched.length === 4, "installer: back from the beta to the release, without fetching again");
  const revision = "abcdef0123456789abcdef0123456789abcdef0123";
  for (const [kind, file, tag] of [["nightly-dual", "melodee-nightly.fwsc", "dual core"], ["nightly-single", "melodee-nightly-1core.fwsc", "single core"]]) {
    for (const k of ALL) element("build-" + k).checked = k === kind;
    await element("build-" + kind).listeners.change();
    ok(element("status").textContent === `Tessera next-abcdef0 (nightly, ${tag})`, "installer: nightly label uses its own source version");
    await element("go").listeners.click();
    const [image, product] = installed.at(-1);
    ok(image === file + "?commit=" + revision && product === "FM-1_900", "installer: each nightly installs the chosen package with its own identity");
  }
  ok(!element("nightly-options").hidden && element("nightly-info").textContent.includes("abcdef0"), "installer: nightly source and build timestamp are visible");
  for (const k of ALL) element("build-" + k).checked = k === "dual";
  await element("build-dual").listeners.change();
  await element("go").listeners.click();
  ok(installed.at(-1)[1] === "FM-1_91002" && fetched.length === 6, "installer: returning from nightly restores release identity without refetching");
  const synthRevision = "1234567890abcdef1234567890abcdef12345678";
  for (const [kind, file, tag] of [["synth-dual", "melodee-synth.fwsc", "dual core"], ["synth-single", "melodee-synth-1core.fwsc", "single core"]]) {
    for (const k of ALL) element("build-" + k).checked = k === kind;
    await element("build-" + kind).listeners.change();
    ok(element("status").textContent === `Tessera synth-1234567 (synth only, ${tag})`, "installer: the synth-only label uses its own source version");
    await element("go").listeners.click();
    const [image, product] = installed.at(-1);
    ok(image === file + "?commit=" + synthRevision && product === "FM-1_900", "installer: each synth-only build installs the chosen package with its own identity");
  }
  ok(!element("synth-options").hidden && element("synth-info").textContent === "synth-only · 1234567 · 2026-10-12T08:00:00Z",
    "installer: the synth-only option shows its branch, source and build time");
  for (const k of ALL) element("build-" + k).checked = k === "dual";
  await element("build-dual").listeners.change();
  await element("go").listeners.click();
  ok(installed.at(-1)[1] === "FM-1_91002" && fetched.length === 8, "installer: returning from synth only restores the release without refetching");
  /* the editor link under the install follows the chosen build: Tessera MIDI's goes to its own editor */
  const nextFor = async (kind) => {
    for (const k of [...ALL, "midi-dual", "midi-single"]) element("build-" + k).checked = k === kind;
    await element("build-" + kind).listeners.change();
    return element("next-editor").href;
  };
  ok(await nextFor("midi-dual") === "../editor-midi/" && await nextFor("midi-single") === "../editor-midi/"
    && await nextFor("synth-dual") === "../synth-editor/" && await nextFor("nightly-dual") === "../editor/"
    && await nextFor("beta-dual") === "../editor/" && await nextFor("dual") === "../editor/",
    "installer: the editor link is the chosen build's (Tessera MIDI: editor-midi/), else the release's");
}
async function localBuild() {
  const script = readFileSync(join(HERE, "index_pkg.html"), "utf8").match(/<script type="module">([\s\S]*?)<\/script>/)[1]
    .replace("/*META*/", JSON.stringify({version:"1.0.2",product:"FM-1_91002",pkg:{dual:"dual",single:"single"}}));
  const mark = [...Buffer.from("FELUCCA-LOADER-1")];
  const file = (name, product, {loader = true, crc = true} = {}) => ({name,
    arrayBuffer:async () => new Uint8Array([crc ? 1 : 0, ...Buffer.from(product), 0, ...(loader ? mark : [])]).buffer});
  async function run(pick, {answer = true} = {}) {
    const installed = [], asked = [], elements = new Map();
    const element = (id) => {
      if (!elements.has(id)) elements.set(id, {checked:id === "build-dual", disabled:false, textContent:"", value:0, files:[], listeners:{},
        addEventListener(k, fn) { this.listeners[k] = fn; }});
      return elements.get(id);
    };
    const context = vm.createContext({
      navigator:{language:"en", requestMIDIAccess:async () => ({})},
      document:{documentElement:{}, querySelectorAll:() => [], getElementById:element},
      window:{addEventListener() {}},
      fetch:async () => ({ok:true, arrayBuffer:async () => new Uint8Array([1, ...Buffer.from("FM-1_91002"), 0]).buffer}),
      Package:class { constructor(raw) { if (!raw[0]) throw new Error("not an FM-1 .fwsc (UFW header CRC mismatch)"); } },
      productOf:(raw) => Buffer.from(raw.subarray(1, raw.indexOf(0, 1))).toString(), logicalImage:(raw) => "image:" + raw.length,
      confirm:(message) => { asked.push(message); return answer; },
      TESSERA_LOADER, STOCK_LOADER,
    Updater:class { async find() { return null; } async install(image, product) { installed.push([image, product]); } },
    });
    vm.runInContext(script, context);
    await new Promise(resolve => setImmediate(resolve));
    const before = element("local-go").disabled;
    element("local-file").files = [pick];
    await element("local-file").listeners.change();
    const status = element("status").textContent, enabled = !element("local-go").disabled;
    await element("local-go").listeners.click();
    return {before, status, enabled, installed, asked, unlocked:!element("local-file").disabled && !element("go").disabled};
  }
  let r = await run(file("tessera-1.2.9-test.fwsc", "FM-1_91029"));
  ok(r.before && r.enabled && r.status === "Test build checked: tessera-1.2.9-test.fwsc (FM-1_91029)",
    "local: Install test build stays off until a picked file checks out");
  ok(r.asked.length === 1 && r.asked[0].includes("tessera-1.2.9-test.fwsc (FM-1_91029)") && r.installed.length === 1
    && r.installed[0][1] === "FM-1_91029" && r.installed[0][0].startsWith("image:") && r.unlocked,
    "local: confirmed test build installs with the identity read from the file");
  r = await run(file("tessera-2.0.1.fwsc", "FM-1_83772001"));
  ok(r.enabled && r.installed.length === 1 && r.installed[0][1] === "FM-1_83772001", "local: Tessera's own identity (FM-1_8377) installs");
  r = await run(file("tessera-3.3.fwsc", "FM-1_833"));
  ok(r.enabled && r.installed.length === 1 && r.installed[0][1] === "FM-1_833", "local: Tessera's three-digit identity (FM-1_8XY, M-UPGRADE 3.11) installs");
  r = await run(file("long.fwsc", "FM-1_8331"));
  ok(!r.enabled && r.installed.length === 0, "local: FM-1_8 and four digits is no Tessera identity");
  r = await run(file("softwax.fwsc", "FM-1_382"));
  ok(r.enabled && r.installed.length === 1 && r.installed[0][1] === "FM-1_382" && r.asked.length === 1
    && r.asked[0].includes("not Tessera") && r.asked[0].endsWith("softwax.fwsc (FM-1_382)"),
    "local: another app on Tessera's platform (Soft Wax FM-1_382, with the loader) installs, and the confirmation says it is not Tessera");
  r = await run(file("tessera-3.3.fwsc", "FM-1_833"));
  ok(!r.asked[0].includes("not Tessera"), "local: a Tessera package's confirmation has no not-Tessera line");
  r = await run(file("app.fwsc", "FM-1_7"));
  ok(r.enabled && r.installed.length === 1, "local: a platform app's identity may have 1 to 3 digits (M-UPGRADE 3.11)");
  r = await run(file("app.fwsc", "FM-1_3821"));
  ok(!r.enabled && r.installed.length === 0, "local: four digits outside Tessera's own identities are refused");
  r = await run(file("app.fwsc", "FM-1_082"));
  ok(!r.enabled && r.installed.length === 0, "local: a leading 0 (the official firmware's range) is refused");
  r = await run(file("app.fwsc", "PERF-1_382"));
  ok(!r.enabled && r.installed.length === 0, "local: another device's identity is refused");
  r = await run(file("app.fwsc", "FM-1_382", {loader:false}));
  ok(!r.enabled && r.status.includes("no Tessera loader") && r.installed.length === 0, "local: a platform app without the loader is refused");
  r = await run(file("t.fwsc", "FM-1_91029"), {answer:false});
  ok(r.enabled && r.installed.length === 0 && r.unlocked, "local: cancelling the confirmation never flashes");
  r = await run(file("FM-1.fwsc", "FM-1_015"));
  ok(!r.enabled && r.status.startsWith("Cannot use this file: identity") && r.installed.length === 0, "local: official firmware is refused");
  r = await run(file("patched.fwsc", "FM-1_91029", {loader:false}));
  ok(!r.enabled && r.status.includes("no Tessera loader") && r.installed.length === 0, "local: a package without the loader is refused");
  r = await run(file("broken.fwsc", "FM-1_91029", {crc:false}));
  ok(!r.enabled && r.status.includes("CRC mismatch") && r.installed.length === 0, "local: a damaged package is refused");
}
async function installerBuildRaces() {
  const script = readFileSync(join(HERE, "index_pkg.html"), "utf8").match(/<script type="module">([\s\S]*?)<\/script>/)[1]
    .replace("/*META*/", JSON.stringify({version:"1.0.2",product:"FM-1_91002",pkg:{dual:"dual",single:"single"}}));
  const elements = new Map(), pending = new Map(); let installDone, installed;
  const element = id => {
    if (!elements.has(id)) elements.set(id, {checked:id === "build-dual",disabled:false,textContent:"",listeners:{},
      addEventListener(k,fn) { this.listeners[k] = fn; }});
    return elements.get(id);
  };
  const context = vm.createContext({navigator:{language:"en",requestMIDIAccess:async()=>({})},
    document:{documentElement:{},querySelectorAll:()=>[],getElementById:element},window:{addEventListener(){}},
    fetch:url=>new Promise(resolve=>pending.set(url,resolve)),productOf:()=>"FM-1_91002",
    logicalImage:pkg=>String.fromCharCode(...pkg),
    TESSERA_LOADER, STOCK_LOADER,
    Updater:class { async find(){ return null; } async install(img){installed=img;await new Promise(resolve=>installDone=resolve);} }
  });
  const finish = url => pending.get(url)({ok:true,arrayBuffer:async()=>Uint8Array.from(Buffer.from(url)).buffer});
  const tick = () => new Promise(resolve=>setImmediate(resolve));
  vm.runInContext(script, context);
  ok(element("synth-options").hidden && element("nightly-options").hidden && element("beta-options").hidden,
    "installer: no beta, synth-only or nightly choices on a site without them");
  element("build-dual").checked=false;element("build-single").checked=true;
  const single = element("build-single").listeners.change();
  ok(element("go").disabled,"installer: Install is disabled while the selected package loads");
  finish("single");await single;finish("dual");await tick();
  ok(element("status").textContent === "Tessera 1.0.2 (Tessera Synth, single core)","installer: a late standard download cannot replace the selected single-core build");
  const flash = element("go").listeners.click();await tick();
  ok(installed === "single" && element("build-dual").disabled && element("build-single").disabled,
    "installer: the selected package is fixed and build selection locked throughout writing");
  await element("build-dual").listeners.change();
  installDone();await flash;
  ok(!element("build-dual").disabled && !element("build-single").disabled,"installer: build selection unlocks after writing");
}
await stockRestore();
await installerBuilds();
await localBuild();
await installerBuildRaces();
await patternProtocol();
await editorMock();
await editorSamplePresets();
mockTables();
await editorLibrarian();
await trackEffects();
await editorGrid();
await editorLive();
await preferenceReplies();
await editorTracks();
await editorMixer();
await editorTrackParam();
await editorSong();
await editorTunings();
await editorHealth();
await portDiscovery();
await editorSessions();
await editorFm6();
await editorFm4();
editorTabs();
editorIcons();
samplesMatch();
await packages();
await updater();
console.log(failed ? `WEB TESTS FAILED (${failed})` : "web tests passed");
process.exit(failed ? 1 : 0);
