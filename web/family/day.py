#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The logos for light pages: each NAME.svg here redrawn as NAME-day.svg, black to the FM-1's light ground and each ink to its
light one (tools/gen_ui_palettes.py: LIGHT_BG, LIGHT_INKS, LIGHT_ONE). Tessera's is CHARCOAL, as on its own page.
Run after a logo changes: python3 web/family/day.py      --check: are they current?"""
import pathlib, re, sys
HERE = pathlib.Path(__file__).resolve().parent
INK = {"#ffd020": "#643c08", "#f0f0f0": "#000000", "#88c0ff": "#1e328c", "#ff9028": "#643c08", "#ff58b0": "#8c102e",
       "#ff7064": "#8c102e", "#40e0d0": "#005054", "#60ff80": "#105422", "#c096ff": "#642882", "#ffb0d8": "#8c102e", "#ffe296": "#643c08"}
OWN = {"tessera": {"#ffd020": "#222222"}}
PAPER = "#ece8dc"
bad = []
for f in sorted(HERE.glob("*.svg")):
    if f.stem.endswith("-day"):
        continue
    s, ink = f.read_text(), {**INK, **OWN.get(f.stem, {})}
    if not re.search(r'fill="#000(?:000)?"|<path d="M0 0h32v32H0z"/>', s):
        sys.exit(f"{f.name}: no black ground found")
    s = s.replace('<path d="M0 0h32v32H0z"/>', '<path fill="#000" d="M0 0h32v32H0z"/>')
    s = re.sub(r"#[0-9a-fA-F]{6}\b|#000\b", lambda m: PAPER if m[0] in ("#000", "#000000") else ink[m[0].lower()], s)
    out = f.with_name(f.stem + "-day.svg")
    if "--check" not in sys.argv:
        out.write_text(s)
    elif not out.exists() or out.read_text() != s:
        bad.append(out.name)
sys.exit("web/family/day.py: out of date: " + ", ".join(bad) if bad else 0)
