#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ABOUT's maker's mark (firmware/src/about_mark.h) from tools/about_mark.png, 120 x 120, one ink. The sky's dots and the floor's
tiles are drawn by code (ui_menu.c about_ground): only what differs from them is stored, a row as a mask of its 15 bytes (u16,
bit 0 the left), then those that are not 0. Run it again if the picture changes:  python3 tools/gen_about_mark.py [--check]"""
import sys
from pathlib import Path

from PIL import Image

R = Path(__file__).resolve().parents[1]
Y0, Y1 = 3, 117                                          # the rows with anything in them


def ground(x, y):                                        # as about_ground
    if y < 108:
        return x % 7 == 3 and y % 7 == 3
    q = (y - 108) % 5
    return y < 117 and q < 4 and x % 5 < 4 and (q in (0, 3) or x % 5 in (0, 3))


im = Image.open(R / "tools/about_mark.png").convert("L")
assert im.size == (120, 120)
ink = [[im.getpixel((x, y)) > 0 for x in range(120)] for y in range(120)]
assert not any(any(ink[y]) for y in range(120) if not Y0 <= y < Y1)
out = []
for y in range(Y0, Y1):
    row = [sum((ink[y][8 * k + i] != ground(8 * k + i, y)) << (7 - i) for i in range(8)) for k in range(15)]
    mask = sum(1 << k for k in range(15) if row[k])
    out += [mask & 255, mask >> 8] + [v for v in row if v]
text = (f"/* made by tools/gen_about_mark.py: the maker's mark (ABOUT), {len(out)} bytes */\n"
        f"enum {{ ABOUT_MARK_Y0 = {Y0}, ABOUT_MARK_Y1 = {Y1} }};\nstatic const uint8_t ABOUT_MARK[{len(out)}] = {{\n"
        + "".join("    " + ",".join(map(str, out[i:i + 32])) + ",\n" for i in range(0, len(out), 32)) + "};\n")
f = R / "firmware/src/about_mark.h"
if "--check" in sys.argv:
    if f.read_text() != text:
        sys.exit("about_mark.h is not what tools/gen_about_mark.py makes")
else:
    f.write_text(text)
print(len(out), "bytes")
