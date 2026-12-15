#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""The web editor's device library for Tessera MIDI's device templates (firmware/src/tpl.c, editor command 77), made
from midi.guide (https://midi.guide, https://github.com/pencilresearch/midi): one CSV of controls per device, and for
some a .triggers.csv of drum sounds. midi.guide is CC BY-SA 4.0 (Pencil Research and its contributors); the library
this writes is derived from it and is CC BY-SA 4.0 too, credited in the file and in the editor.

    python3 tools/gen_midi_guide.py PATH/TO/midi [web/midi_guide.json]
    python3 tools/gen_midi_guide.py --check [web/midi_guide.json]     (the file's shape: tests/run_tests.sh)

The library: {"source", "license", "changes", "commit", "devices": [{"m": maker, "d": device, "p": controls,
"t": drum sounds}]}, devices sorted by maker and name. A control is [name, cc, cc_lsb, nrpn]: its CC number 0..127
(-1 none), the CC's fine part 0..127 (-1 none: a 7-bit CC; cc + 32 makes it a 14-bit CC on the device), its NRPN
number 0..16383 (msb x 128 + lsb; -1 none). Controls with none of them (SysEx only) are left out. A drum sound is
[name, channel 1..16 (0: the track's), note 0..127]. Nothing else of midi.guide's (descriptions, ranges, notes) is
kept: the editor needs the numbers and names only."""
import csv
import json
import subprocess
import sys
from pathlib import Path

LICENSE = "CC BY-SA 4.0, https://creativecommons.org/licenses/by-sa/4.0/"
SOURCE = "midi.guide by Pencil Research and contributors, https://midi.guide (github.com/pencilresearch/midi)"
CHANGES = ("Converted to JSON by Tessera's tools/gen_midi_guide.py: names and MIDI numbers only. Devices midi.guide "
           "lacks added by Tessera from their makers' manuals: Teenage Engineering EP-40 Riddim.")

# Devices midi.guide lacks, from their makers' manuals (a midi.guide entry of the same maker and name wins). The
# drum sounds go into a drum track's lanes in order: BD SD CP CH OH TM RS CB, then X1..X4 (firmware/src/tpl.c).
# EP-40 Riddim (teenage.engineering/guides/ep-40, 14.2 midi note map, 14.3 cc map): group A's twelve pads are notes
# 36..47 (36 ".", 37 "0", 38 "enter", 39..47 "1".."9"), groups B..D 48..83, on the unit's channel; a pad with a MIDI
# channel of its own (sound edit) plays chromatically on it. All twelve drum sounds stay in group A, on the pads
# General MIDI's notes land on (kick 36, snare 38, clap 39, closed hat 42, open hat 46, tom 45, rim 37), the bell on
# "2" (GM's 56 would be group B), so B..D keep their own channels for pitched sounds. (midi.guide's EP-133 entry
# lists the four groups as four sounds, which put a drum track's snare, clap and hat on groups B..D.)
EXTRAS = [
    {"m": "Teenage Engineering", "d": "EP-40 Riddim",
     "p": [["Bank select", 0, 32, -1], ["Vibrato", 1, -1, -1], ["FX knob X", 12, -1, -1], ["FX knob Y", 13, -1, -1],
           ["Sustain pedal", 64, -1, -1]],
     "t": [["A pad . (kick)", 0, 36], ["A pad enter (snare)", 0, 38], ["A pad 1 (clap)", 0, 39],
           ["A pad 4 (closed hat)", 0, 42], ["A pad 8 (open hat)", 0, 46], ["A pad 7 (tom)", 0, 45],
           ["A pad 0 (rim)", 0, 37], ["A pad 2 (bell)", 0, 40], ["A pad 3", 0, 41], ["A pad 5", 0, 43],
           ["A pad 6", 0, 44], ["A pad 9", 0, 47]]},
]


def num(s, lo, hi):
    """a cell's whole number in lo..hi, else None"""
    s = (s or "").strip()
    try:
        v = int(float(s))
    except ValueError:
        return None
    return v if lo <= v <= hi and float(s) == v else None


def rows(path):
    with open(path, newline="", encoding="utf-8-sig") as f:
        for r in csv.DictReader(f):
            yield {(k or "").strip().lower(): (v or "").strip() for k, v in r.items() if k}


def controls(path):
    out, seen = [], set()
    for r in rows(path):
        name = r.get("parameter_name", "")
        cc, lsb = num(r.get("cc_msb"), 0, 127), num(r.get("cc_lsb"), 0, 127)
        nm, nl = num(r.get("nrpn_msb"), 0, 127), num(r.get("nrpn_lsb"), 0, 127)
        nrpn = nm * 128 + nl if nm is not None and nl is not None else None
        if not name or (cc is None and nrpn is None):
            continue
        p = [name, -1 if cc is None else cc, -1 if cc is None or lsb is None else lsb, -1 if nrpn is None else nrpn]
        if tuple(p) not in seen:
            seen.add(tuple(p))
            out.append(p)
    return out


def sounds(path):
    out = []
    for r in rows(path):
        name = r.get("sound_name", "")
        ch = num(r.get("midi_channel"), 1, 16) or 0
        note = num(r.get("note_number_default_value"), 0, 127)
        if note is None:
            note = num(r.get("note_number_min_value"), 0, 127)
        if name and note is not None:
            out.append([name, ch, note])
    return out


def build(src):
    src = Path(src)
    devs = {}
    for path in sorted(src.glob("*/*.csv")):
        if path.parent.name.startswith(".") or path.name.startswith("template"):
            continue
        trig = path.name.endswith(".triggers.csv")
        dev = path.name[: -len(".triggers.csv")] if trig else path.name[: -len(".csv")]
        first = next(rows(path), None)
        maker = (first or {}).get("manufacturer") or path.parent.name
        name = (first or {}).get("device") or dev
        d = devs.setdefault((path.parent.name, dev), {"m": maker, "d": name, "p": [], "t": []})
        if trig:
            d["t"] = sounds(path)
        else:
            d["p"] = controls(path)
    have = {(d["m"].lower(), d["d"].lower()) for d in devs.values()}
    for d in EXTRAS:
        if (d["m"].lower(), d["d"].lower()) not in have:
            devs[("", d["m"] + "/" + d["d"])] = {"m": d["m"], "d": d["d"], "p": [list(p) for p in d["p"]],
                                                  "t": [list(t) for t in d["t"]]}
    lib = [d for _, d in sorted(devs.items(), key=lambda kv: (kv[1]["m"].lower(), kv[1]["d"].lower()))
           if d["p"] or d["t"]]
    try:
        commit = subprocess.run(["git", "-C", str(src), "rev-parse", "HEAD"], capture_output=True, text=True,
                                check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        commit = ""
    for d in lib:
        if not d["t"]:
            del d["t"]
    return {"source": SOURCE, "license": LICENSE, "changes": CHANGES, "commit": commit, "devices": lib}


def check(path):
    lib = json.loads(Path(path).read_text(encoding="utf-8"))
    assert "CC BY-SA 4.0" in lib["license"] and "midi.guide" in lib["source"], "the credit and the licence"
    assert len(lib["devices"]) > 100, "the devices"
    for d in lib["devices"]:
        assert d["m"] and d["d"] and (d["p"] or d.get("t")), d
        for name, cc, lsb, nrpn in d["p"]:
            assert name and -1 <= cc <= 127 and -1 <= lsb <= 127 and -1 <= nrpn <= 16383 and (cc >= 0 or nrpn >= 0)
            assert lsb < 0 or cc >= 0
        for name, ch, note in d.get("t", []):
            assert name and 0 <= ch <= 16 and 0 <= note <= 127
    print(f"midi guide: {len(lib['devices'])} devices, "
          f"{sum(len(d['p']) for d in lib['devices'])} controls, {sum(1 for d in lib['devices'] if d.get('t'))} drum maps")


def main(argv):
    if argv and argv[0] == "--check":
        check(argv[1] if len(argv) > 1 else Path(__file__).resolve().parent.parent / "web" / "midi_guide.json")
        return 0
    if not argv:
        print(__doc__)
        return 2
    out = Path(argv[1]) if len(argv) > 1 else Path(__file__).resolve().parent.parent / "web" / "midi_guide.json"
    out.write_text(json.dumps(build(argv[0]), ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")
    check(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
