#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""The Tessera MIDI manual's hardware picture (MIDI.md, MIDI SETUP), in the guide clips' style: outlines on black,
the FM-1's panel in outline (tools/guide_video.py's layout), labels in the device's 5 x 7 font.

  python3 tools/gen_setup_diagram.py        (writes assets/brand/midi_setup.png; needs Pillow)

Top: USB HOST on. A power supply into a powered (PD) hub's power input, the FM-1 into its
upstream port, the devices into its downstream ones; the hub powers and charges the FM-1 back up the USB-C cable
that carries its MIDI out, and passes the MIDI on to crow (its ii bus on to Just Friends and W/, its outputs to the
modular), a USB-to-MIDI cable into a synth with DIN MIDI or a
MIDI-to-CV module, and a synth or drum machine with USB MIDI. Under the title: one device with its own power
(batteries or a supply: an EP-40, another FM-1 as a USB MIDI device; both tried) straight in, no hub. Bottom left: USB
HOST off, the FM-1 a device of a computer or iPad. Bottom right: two hosts (the FM-1 with USB HOST on, and norns or
a computer) do not talk without a USB MIDI host box between them. Drawn at twice the size and halved, for smooth
lines."""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_brand import text as mono, text_w                # noqa: E402  (the device's 5 x 7 font)
from guide_video import BG, CTRL, DIM, DIMTXT, HOT, PANEL_H, PANEL_W, WHITE   # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "assets/brand/midi_setup.png"
W, H = 3560, 2100                                       # drawn here; saved at half
LINE = (205, 205, 205)                                  # a device's outline
POWER = (120, 200, 255)                                 # power, never MIDI
BAD = (255, 112, 100)
GAP = 16                                                # every arrow stops this far short of a device, and leaves it as far off


def label(d, x, y, s, px=4, fill=WHITE, centre=True):
    mono(d, x - text_w(s, px) // 2 if centre else x, y, s, px, fill)


def arrow(d, a, b, fill, width=8, head=26):
    """a line a -> b with a head at b"""
    (x0, y0), (x1, y1) = a, b
    n = max(1.0, ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5)
    ux, uy = (x1 - x0) / n, (y1 - y0) / n
    d.line((a, (x1 - head * 0.8 * ux, y1 - head * 0.8 * uy)), fill=fill, width=width)   # (stops under the head: a sharp tip)
    d.polygon([(x1, y1), (x1 - head * ux - head * 0.6 * uy, y1 - head * uy + head * 0.6 * ux),
               (x1 - head * ux + head * 0.6 * uy, y1 - head * uy - head * 0.6 * ux)], fill=fill)


def path(d, pts, fill, width=8, end_arrow=True):
    for a, b in zip(pts, pts[1:-1]):
        d.line((a, b), fill=fill, width=width)
        d.ellipse((b[0] - width // 2, b[1] - width // 2, b[0] + width // 2, b[1] + width // 2), fill=fill)
    if end_arrow:
        arrow(d, pts[-2], pts[-1], fill, width)
    else:
        d.line((pts[-2], pts[-1]), fill=fill, width=width)


def dashed(d, a, b, fill, width=6, dash=26, gap=16):
    (x0, y0), (x1, y1) = a, b
    n = max(1.0, ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5)
    t = 0.0
    while t < n:
        e = min(n, t + dash)
        d.line(((x0 + (x1 - x0) * t / n, y0 + (y1 - y0) * t / n), (x0 + (x1 - x0) * e / n, y0 + (y1 - y0) * e / n)),
               fill=fill, width=width)
        t = e + gap


def fm1(im, x, y, scale):
    """the FM-1's panel in outline only (guide_video.py's layout, no names), scale of its 1000 x 560 drawing"""
    d = ImageDraw.Draw(im)
    k = lambda v: round(v * scale)                      # noqa: E731
    big = scale > 0.5                                   # (the main drawing: the devices' weight)
    lw = 5 if big else 3
    lw2 = 4 if big else 2

    def box(x0, y0, x1, y1, r, w=lw):
        d.rounded_rectangle((x + k(x0), y + k(y0), x + k(x1), y + k(y1)), k(r), outline=LINE, width=w)
    box(0, 0, PANEL_W, PANEL_H, 28, lw)
    box(262, 22, 488, 248, 14)                          # the screen
    box(535, 136, 977, 290, 12, lw2)
    box(22, 312, 978, 548, 16, lw2)
    for kind, g, _ in CTRL.values():
        if kind == "knob":
            cx, cy, r = x + k(g[0]), y + k(g[1]), k(26)
            d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=LINE, width=lw)
            d.line((cx, cy, cx + k(12), cy - k(14)), fill=LINE, width=lw2)
        else:
            box(*g, 20 if kind in ("white", "black") else 10, lw2)
    return k(PANEL_W) + 1, k(PANEL_H) + 1


def module(d, x, y, w, h, jacks, knobs=0):
    """a Eurorack panel: an outline, knobs across the top, rows of jacks"""
    d.rounded_rectangle((x, y, x + w, y + h), 14, outline=LINE, width=5)
    for i in range(knobs):
        cx = x + w * (i + 1) // (knobs + 1)
        d.ellipse((cx - 30, y + 60, cx + 30, y + 120), outline=LINE, width=5)
    rows = (len(jacks) + 1) // 2
    for k in range(len(jacks)):
        cx = x + w * (1 + k % 2) // 3
        cy = y + h - 70 - (rows - 1 - k // 2) * 70
        d.ellipse((cx - 17, cy - 17, cx + 17, cy + 17), outline=LINE, width=4)


U_MM = 128.5                                            # a Eurorack panel's height, mm; an HP 5.08 mm


def rack(d, x, y, hp, mm):
    """a panel's outline, hp wide, 3U tall at mm px a millimetre: returns its width and height"""
    w, h = round(hp * 5.08 * mm), round(U_MM * mm)
    d.rounded_rectangle((x, y, x + w, y + h), max(4, round(mm * 1.2)), outline=LINE, width=5)
    return w, h


def jack(d, cx, cy, mm, box=False):
    r = 3.2 * mm
    if box:                                             # (a jack on a dark square: Just Friends' outputs, W/'s OUT)
        b = 4.6 * mm
        d.rounded_rectangle((cx - b, cy - b, cx + b, cy + b), round(mm), outline=LINE, width=3)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=LINE, width=4)
    d.ellipse((cx - r * 0.45, cy - r * 0.45, cx + r * 0.45, cy + r * 0.45), outline=LINE, width=3)


def knob(d, cx, cy, r, mm, angle=-0.6):
    import math
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=LINE, width=5)
    d.line((cx, cy, cx + r * 0.75 * math.sin(angle), cy - r * 0.75 * math.cos(angle)), fill=LINE, width=5)


def hole(d, cx, cy, mm):
    r = 1.6 * mm
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=DIM, width=3)


def crow_panel(d, x, y, mm):
    """monome crow, 2HP: a screw hole, the two inputs, the four outputs on an inset, the USB port near the foot
    (Theo's drawing and monome's photo); returns its size and the USB port's centre"""
    w, h = rack(d, x, y, 2, mm)
    cx = x + w / 2
    hole(d, x + w * 0.3, y + h * 0.025, mm)
    hole(d, x + w * 0.3, y + h * 0.975, mm)
    for f in (0.13, 0.25):
        jack(d, cx, y + h * f, mm)
    d.rounded_rectangle((x + w * 0.16, y + h * 0.31, x + w * 0.84, y + h * 0.79), round(mm), outline=LINE, width=3)
    for f in (0.37, 0.49, 0.61, 0.73):
        jack(d, cx, y + h * f, mm)
    uy = y + h * 0.885
    d.rounded_rectangle((cx - 1.6 * mm, uy - 3.2 * mm, cx + 1.6 * mm, uy + 3.2 * mm), round(mm * 0.6), outline=LINE,
                        width=4)
    return w, h, (cx, uy)


def jf_panel(d, x, y, mm):
    """Mannequins Just Friends, 14HP, from its panel: INTONE and the large TIME up top, RAMP, FM and CURVE below,
    the two switches, the CV inputs, six TRIGGER inputs over six LEDs over the six outputs on dark squares"""
    w, h = rack(d, x, y, 14, mm)
    X = lambda f: x + w * f                             # noqa: E731
    Y = lambda f: y + h * f                             # noqa: E731
    for fx in (0.10, 0.90):
        hole(d, X(fx), Y(0.02), mm)
        hole(d, X(fx), Y(0.98), mm)
    knob(d, X(0.27), Y(0.15), 6.8 * mm, mm, 1.0)        # INTONE
    knob(d, X(0.74), Y(0.20), 10.5 * mm, mm, -0.4)      # TIME
    d.ellipse((X(0.74) - 8.2 * mm, Y(0.20) - 8.2 * mm, X(0.74) + 8.2 * mm, Y(0.20) + 8.2 * mm), outline=LINE, width=3)
    knob(d, X(0.16), Y(0.34), 6.8 * mm, mm, -0.6)       # RAMP
    knob(d, X(0.52), Y(0.40), 6.8 * mm, mm, 1.2)        # FM
    knob(d, X(0.84), Y(0.505), 6.8 * mm, mm, 1.6)       # CURVE
    for fx, fy in ((0.255, 0.495), (0.075, 0.56)):      # the RANGE and MODE switches
        d.rounded_rectangle((X(fx) - 1.3 * mm, Y(fy) - 2.4 * mm, X(fx) + 1.3 * mm, Y(fy) + 2.4 * mm), round(mm * 0.6),
                            outline=LINE, width=3)
    for fx, fy in ((0.42, 0.55), (0.26, 0.60), (0.58, 0.60), (0.095, 0.65), (0.42, 0.65), (0.74, 0.65)):
        jack(d, X(fx), Y(fy), mm)                       # FM, RAMP, TIME, RUN, INTONE, CURVE
    jack(d, X(0.905), Y(0.65), mm, box=True)            # MIX
    cols = [0.095 + k * 0.162 for k in range(6)]
    for fx in cols:
        jack(d, X(fx), Y(0.75), mm)                     # the TRIGGER inputs
        r = 1.2 * mm
        d.ellipse((X(fx) - r, Y(0.815) - r, X(fx) + r, Y(0.815) + r), outline=LINE, width=3)
        jack(d, X(fx), Y(0.885), mm, box=True)          # the outputs, IDENTITY to 6N
    return w, h


def wslash_panel(d, x, y, mm):
    """Mannequins W/, 2HP, from its panel: two small controls, LOOP, PLAY and RECORD buttons, THIS, THAT and IN, a
    small control, OUT on a dark square at the foot"""
    w, h = rack(d, x, y, 2, mm)
    cx = x + w / 2
    Y = lambda f: y + h * f                             # noqa: E731
    hole(d, x + w * 0.65, Y(0.02), mm)
    hole(d, x + w * 0.65, Y(0.98), mm)
    for fy, r in ((0.13, 2.3), (0.19, 1.7), (0.865, 1.7)):
        d.ellipse((cx - r * mm, Y(fy) - r * mm, cx + r * mm, Y(fy) + r * mm), outline=LINE, width=4)
    for fy in (0.27, 0.355, 0.455):                     # the buttons
        r = 2.6 * mm
        d.ellipse((cx - r, Y(fy) - r, cx + r, Y(fy) + r), outline=LINE, width=4)
        d.ellipse((cx - r * 0.55, Y(fy) - r * 0.55, cx + r * 0.55, Y(fy) + r * 0.55), fill=LINE)
    for fy in (0.57, 0.665, 0.76):                      # THIS, THAT, IN
        jack(d, cx, Y(fy), mm)
    d.rounded_rectangle((x + 5, Y(0.885), x + w - 5, Y(0.955)), 5, outline=LINE, width=3)
    jack(d, cx, Y(0.92), mm)                            # OUT
    return w, h


def midicv_panel(d, x, y, mm):
    """a MIDI-to-CV module, 4HP (after Erica Synths' Black MIDI-CV): a GLIDE knob, three rows of two jacks with LEDs
    between, two voice LEDs, the DIN MIDI socket at the foot"""
    w, h = rack(d, x, y, 4, mm)
    X = lambda f: x + w * f                             # noqa: E731
    Y = lambda f: y + h * f                             # noqa: E731
    hole(d, X(0.2), Y(0.02), mm)
    hole(d, X(0.8), Y(0.98), mm)
    knob(d, X(0.5), Y(0.13), 5.2 * mm, mm, -0.5)        # GLIDE
    for fy in (0.32, 0.44, 0.56):                       # CLK MOD, CV1 GATE1, CV2 GATE2
        jack(d, X(0.27), Y(fy), mm)
        jack(d, X(0.73), Y(fy), mm)
        r = 0.9 * mm
        d.ellipse((X(0.5) - r, Y(fy) - r, X(0.5) + r, Y(fy) + r), outline=LINE, width=3)
    for fy in (0.655, 0.69):                            # 1 VOICE, 2 VOICE
        r = 0.9 * mm
        d.ellipse((X(0.5) - r, Y(fy) - r, X(0.5) + r, Y(fy) + r), outline=LINE, width=3)
    din(d, X(0.5), Y(0.83), 6.6 * mm, 5)
    return w, h


def din(d, cx, cy, r, width):
    """a DIN MIDI socket: a circle, five pins round its top, the key at the foot"""
    import math
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=LINE, width=width)
    for k in range(5):
        a = math.pi * (0.1 + 0.2 * k)
        px, py = cx - r * 0.6 * math.cos(a), cy - r * 0.6 * math.sin(a) + r * 0.15
        q = max(3, r * 0.1)
        d.ellipse((px - q, py - q, px + q, py + q), fill=LINE)
    d.rectangle((cx - r * 0.12, cy + r * 0.72, cx + r * 0.12, cy + r), fill=LINE)


def keyboard(d, x, y, w, h):
    d.rounded_rectangle((x, y, x + w, y + h), 18, outline=LINE, width=5)
    d.rounded_rectangle((x + 26, y + 26, x + w * 2 // 5, y + h * 2 // 5), 8, outline=LINE, width=4)
    for i in range(3):
        cx = x + w * 3 // 5 + i * 70
        d.ellipse((cx - 22, y + 34, cx + 22, y + 78), outline=LINE, width=4)
    k0, k1, n = y + h // 2, y + h - 22, 14
    kw = (w - 52) / n
    for i in range(n + 1):
        d.line((x + 26 + i * kw, k0, x + 26 + i * kw, k1), fill=LINE, width=3)
    d.line((x + 26, k0, x + w - 26, k0), fill=LINE, width=3)
    d.line((x + 26, k1, x + w - 26, k1), fill=LINE, width=3)
    for i in range(n):
        if i % 7 not in (2, 6):
            bx = x + 26 + (i + 1) * kw
            d.rectangle((bx - kw * 0.28, k0, bx + kw * 0.28, k0 + (k1 - k0) * 0.6), fill=LINE)


def drum_machine(d, x, y, w, h):
    d.rounded_rectangle((x, y, x + w, y + h), 18, outline=LINE, width=5)
    d.rounded_rectangle((x + 26, y + 26, x + w // 2 - 10, y + 100), 8, outline=LINE, width=4)
    for i in range(3):
        cx = x + w // 2 + 40 + i * 80
        d.ellipse((cx - 24, y + 38, cx + 24, y + 86), outline=LINE, width=4)
    pw = (w - 52 - 7 * 16) / 8
    for r in range(2):
        for i in range(8):
            px0 = x + 26 + i * (pw + 16)
            py0 = y + 132 + r * (pw + 16)
            d.rounded_rectangle((px0, py0, px0 + pw, py0 + pw), 8, outline=LINE, width=4)


def hub(d, x, y, w, h, pd_x):
    """a powered hub and its three kinds of port: its upstream USB-C on the left (the FM-1, the host), its PD power
    input on top at pd_x, four downstream USB-A ports on the right (the devices)"""
    d.rounded_rectangle((x, y, x + w, y + h), 20, outline=LINE, width=5)
    cy = y + h // 2
    d.rounded_rectangle((x + 18, cy - 30, x + 40, cy + 30), 8, outline=LINE, width=4)       # upstream, USB-C (inside the outline)
    label(d, x + 58, cy - 14, "FM-1", 4, DIMTXT, centre=False)
    d.rounded_rectangle((pd_x - 30, y + 18, pd_x + 30, y + 40), 8, outline=POWER, width=4)  # PD in, USB-C
    label(d, pd_x, y + 58, "PD IN", 4, POWER)
    for i in range(4):                                  # downstream, USB-A
        py = y + 30 + i * (h - 60) // 4
        d.rounded_rectangle((x + w - 54, py + 8, x + w - 20, py + (h - 60) // 4 - 8), 6, outline=LINE, width=4)
    label(d, x + w - 72 - text_w("DEVICES", 4), cy - 14, "DEVICES", 4, DIMTXT, centre=False)


def psu(d, x, y):
    """a wall supply: a box with two prongs"""
    d.rounded_rectangle((x, y, x + 150, y + 130), 16, outline=POWER, width=5)
    for dx in (45, 105):
        d.rectangle((x + dx - 8, y - 40, x + dx + 8, y), fill=POWER)
    bolt = [(x + 85, y + 22), (x + 52, y + 74), (x + 76, y + 74), (x + 62, y + 112), (x + 102, y + 56), (x + 78, y + 56)]
    d.polygon(bolt, fill=POWER)


def battery_device(d, x, y, w, h):
    """a small groovebox on its own power: a screen, a knob, two rows of pads, a battery mark"""
    d.rounded_rectangle((x, y, x + w, y + h), 14, outline=LINE, width=5)
    d.rounded_rectangle((x + 18, y + 16, x + w // 2, y + 52), 6, outline=LINE, width=3)
    d.ellipse((x + w - 62, y + 16, x + w - 26, y + 52), outline=LINE, width=3)
    pw = (w - 36 - 7 * 8) / 8
    for r in range(2):
        for i in range(8):
            px0, py0 = x + 18 + i * (pw + 8), y + 68 + r * (pw + 8)
            d.rounded_rectangle((px0, py0, px0 + pw, py0 + pw), 5, outline=LINE, width=3)
    bx0, by0 = x + w // 2 + 20, y + 24                  # the battery, in power's colour
    d.rectangle((bx0, by0, bx0 + 44, by0 + 20), outline=POWER, width=3)
    d.rectangle((bx0 + 44, by0 + 6, bx0 + 50, by0 + 14), fill=POWER)
    d.rectangle((bx0 + 5, by0 + 5, bx0 + 28, by0 + 15), fill=POWER)


def din_cable(d, x, y):
    """a USB-to-MIDI cable's box with a DIN plug: returns where the USB end and the DIN end are"""
    d.rounded_rectangle((x, y, x + 170, y + 90), 14, outline=LINE, width=5)
    label(d, x + 85, y + 31, "USB", 4, DIMTXT)
    cx, cy = x + 300, y + 45
    d.ellipse((cx - 44, cy - 44, cx + 44, cy + 44), outline=LINE, width=5)
    for k in range(5):
        a = 3.1416 * (0.15 + 0.175 * k)
        px, py = cx - 26 * __import__("math").cos(a), cy - 26 * __import__("math").sin(a) + 12
        d.ellipse((px - 5, py - 5, px + 5, py + 5), fill=LINE)
    d.line((x + 170, cy, cx - 44, cy), fill=LINE, width=8)
    return (x, y + 45), (cx + 44, cy)


def laptop(d, x, y, w, h):
    d.rounded_rectangle((x + 40, y, x + w - 40, y + h - 60), 14, outline=LINE, width=5)
    d.rounded_rectangle((x + 70, y + 30, x + w - 70, y + h - 90), 6, outline=DIM, width=3)
    d.polygon([(x, y + h - 40), (x + w, y + h - 40), (x + w - 30, y + h), (x + 30, y + h)], outline=LINE, width=5)
    d.line((x + 40, y + h - 60, x, y + h - 40), fill=LINE, width=5)
    d.line((x + w - 40, y + h - 60, x + w, y + h - 40), fill=LINE, width=5)


def norns_box(d, x, y, w, h):
    """monome norns from above (Theo's drawing): K1 and E1 upper left, the screen lower left, E2 and E3 at the right
    with K2 and K3 below them"""
    d.rounded_rectangle((x, y, x + w, y + h), 14, outline=LINE, width=5)
    X = lambda f: x + w * f                             # noqa: E731
    Y = lambda f: y + h * f                             # noqa: E731
    d.rounded_rectangle((X(0.07), Y(0.57), X(0.51), Y(0.90)), 4, outline=LINE, width=4)    # the screen
    for fx, fy, enc in ((0.11, 0.41, False), (0.22, 0.41, True), (0.69, 0.66, True), (0.85, 0.66, True),
                        (0.60, 0.87, False), (0.77, 0.87, False)):     # K1 E1 E2 E3 K2 K3
        r = w * (0.045 if enc else 0.034)
        d.ellipse((X(fx) - r, Y(fy) - r, X(fx) + r, Y(fy) + r), outline=LINE, width=4)


def main():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)

    # ------------------------------------------------------------------ USB HOST on
    label(d, 90, 70, "USB HOST ON: THE FM-1 PLAYS YOUR GEAR", 6, HOT, centre=False)
    label(d, 90, 140, "MENU > USB HOST. UP TO 4 DEVICES ON A POWERED HUB.", 4, DIMTXT, centre=False)

    # or one device with its own power (batteries or a supply) straight in, no hub (an EP-40, another FM-1)
    ty = 240
    label(d, 90, ty, "OR ONE DEVICE WITH ITS OWN POWER: NO HUB", 4, HOT, centre=False)
    s0w, s0h = fm1(im, 90, ty + 70, 0.26)
    label(d, 90 + s0w // 2, ty + 70 + s0h + 18, "USB HOST ON", 3, DIMTXT)
    bx, bw, bh = 560, 300, 150
    by0 = ty + 70 + s0h // 2 - bh // 2
    battery_device(d, bx, by0, bw, bh)
    label(d, bx + bw // 2, by0 + bh + 18, "BATTERY OR OWN SUPPLY", 3, DIMTXT)
    arrow(d, (90 + s0w + GAP, by0 + bh // 2), (bx - GAP, by0 + bh // 2), HOT, 8)
    label(d, (90 + s0w + bx) // 2, by0 + bh // 2 - 50, "USB-C", 3, DIMTXT)

    fx, fy = 90, 700
    fw, fh = fm1(im, fx, fy, 0.9)
    label(d, fx + fw // 2, fy + fh + 30, "FM-1 WITH TESSERA MIDI", 5)
    port = (fx + fw, fy + 150)                          # (where the cable runs to the hub, beside the FM-1)
    usb = (fx + round(fw * 0.22), fy)                   # its USB-C: on the top edge, towards the left
    d.rounded_rectangle((usb[0] - 34, usb[1] - 16, usb[0] + 34, usb[1] + 4), 6, outline=LINE, width=4)
    over = fy - 90

    hx, hw, hh = 1350, 440, 270
    hy = port[1] - hh // 2
    label(d, hx + hw // 2, hy + hh + 30, "POWERED HUB (PD)", 5)

    # power: the supply into the hub, the hub back up the cable into the FM-1
    px, py = hx + 30, 330
    psu(d, px, py)
    label(d, px + 75, py - 100, "POWER", 4, POWER)
    arrow(d, (px + 75, py + 150), (px + 75, hy - GAP), POWER, 8)
    hub(d, hx, hy, hw, hh, px + 75)

    # the FM-1 <-> hub cable: MIDI one way, power the other
    path(d, [(usb[0], usb[1] - 16 - GAP), (usb[0], over), (port[0] + 60, over), (port[0] + 60, port[1]), (hx - GAP, port[1])],
         HOT, 10)
    mx = (port[0] + 60 + hx) // 2
    label(d, mx, port[1] - 110, "MIDI OUT", 4, HOT)
    arrow(d, (mx - 100, port[1] - 40), (mx + 100, port[1] - 40), HOT, 5, 18)
    arrow(d, (mx + 100, port[1] + 44), (mx - 100, port[1] + 44), POWER, 5, 18)
    label(d, mx, port[1] + 76, "POWER IN", 4, POWER)

    # the hub's three devices
    out = (hx + hw + GAP, hy + hh // 2)
    split = 1900

    # 1: crow, its ii bus (on its back) on to Just Friends and W/, its outputs to the modular
    mm, top = 5.1, 215
    cx = 2010
    cw, ch, usb = crow_panel(d, cx, top, mm)
    label(d, cx + cw // 2, top + ch + 26, "CROW", 5)
    path(d, [out, (split, out[1]), (split, usb[1]), (cx - GAP, usb[1])], HOT, 10)
    jx = 2170
    jw, _ = jf_panel(d, jx, top, mm)
    label(d, jx + jw // 2, top + ch + 26, "JUST FRIENDS", 5)
    wx = 2610
    ww, _ = wslash_panel(d, wx, top, mm)
    label(d, wx + ww // 2, top + ch + 26, "W/", 5)
    ii_y = top - 60
    for xx in (cx + cw // 2, jx + jw // 2, wx + ww // 2):
        dashed(d, (xx, top), (xx, ii_y), HOT)
    dashed(d, (cx + cw // 2, ii_y), (wx + ww // 2, ii_y), HOT)
    label(d, (cx + jx + jw) // 2 - 40, ii_y - 54, "II BUS", 4, HOT)
    oy = top + ch * 0.55                                # crow's outputs, out to the modular
    arrow(d, (cx - GAP, oy), (cx - 130, oy), HOT, 8)
    for k, t in enumerate(("CV AND GATES", "TO YOUR", "MODULAR")):
        label(d, cx - 150 - text_w(t, 4), oy - 120 + k * 50, t, 4, DIMTXT, centre=False)

    # 2: a USB-to-MIDI cable into a synth with DIN MIDI
    ry = 1190
    usb_end, din_end = din_cable(d, 2000, ry)
    path(d, [out, (split, out[1]), (split, usb_end[1]), (usb_end[0] - GAP, usb_end[1])], HOT, 10)
    label(d, 2085 + 130, ry + 120, "USB-MIDI CABLE", 4, DIMTXT)
    kx, ky, kw, kh = 2540, ry - 70, 560, 250
    keyboard(d, kx, ky, kw, kh)
    arrow(d, (din_end[0] + GAP, din_end[1]), (kx - GAP, din_end[1]), HOT, 8)
    label(d, kx + kw // 2, ky + kh + 26, "SYNTH OR DRUM MACHINE", 5)
    label(d, kx + kw // 2, ky + kh + 80, "WITH DIN MIDI", 5)
    mcx, mtop = 3250, ky - 130                          # or a MIDI-to-CV module on the same cable
    mcw, mch = midicv_panel(d, mcx, mtop, mm)
    label(d, (kx + kw + mcx) // 2, din_end[1] - 17, "OR", 5, HOT)
    label(d, mcx + mcw // 2, mtop + mch + 26, "MIDI TO CV", 4)
    label(d, mcx + mcw // 2, mtop + mch + 70, "MODULE", 4)

    # 3: a drum machine or synth with USB MIDI
    dy = 1600
    dmx, dmw, dmh = 2540, 560, 300
    drum_machine(d, dmx, dy, dmw, dmh)
    path(d, [out, (split, out[1]), (split, dy + dmh // 2), (dmx - GAP, dy + dmh // 2)], HOT, 10)
    label(d, dmx + dmw // 2, dy + dmh + 26, "SYNTH OR DRUM MACHINE", 5)
    label(d, dmx + dmw // 2, dy + dmh + 80, "WITH USB MIDI", 5)

    # ------------------------------------------------------------------ USB HOST off, and two hosts
    by = 1640
    d.line(((90, by - 70), (1800, by - 70)), fill=DIM, width=3)
    label(d, 90, by, "USB HOST OFF: A DEVICE", 5, HOT, centre=False)
    sw, sh = fm1(im, 90, by + 110, 0.36)
    lx, lw, lh = 590, 300, 220
    laptop(d, lx, by + 110, lw, lh)
    arrow(d, (90 + sw + GAP, by + 110 + sh // 2), (lx - GAP, by + 110 + sh // 2), HOT, 8)
    label(d, lx + lw // 2, by + 110 + lh + 26, "COMPUTER OR IPAD", 4)

    tx = 1000
    label(d, tx, by, "TWO HOSTS: NO LINK", 5, BAD, centre=False)
    s2w, s2h = fm1(im, tx, by + 110, 0.30)
    label(d, tx + s2w // 2, by + 110 + s2h + 20, "USB HOST ON", 3, DIMTXT)
    nx, nw, nh = tx + s2w + 170, 280, 178
    norns_box(d, nx, by + 110, nw, nh)
    label(d, nx + nw // 2, by + 110 + nh + 20, "NORNS, COMPUTER", 3, DIMTXT)
    mid = (tx + s2w + nx) // 2, by + 110 + s2h // 2
    d.line(((tx + s2w + GAP, mid[1]), (nx - GAP, mid[1])), fill=DIM, width=6)
    d.line(((mid[0] - 34, mid[1] - 34), (mid[0] + 34, mid[1] + 34)), fill=BAD, width=10)
    d.line(((mid[0] - 34, mid[1] + 34), (mid[0] + 34, mid[1] - 34)), fill=BAD, width=10)
    label(d, tx, by + 110 + max(s2h, nh) + 80, "A USB MIDI HOST BOX GOES BETWEEN", 3, DIMTXT, centre=False)

    OUT.parent.mkdir(parents=True, exist_ok=True)
    im.resize((W // 2, H // 2), Image.LANCZOS).save(OUT, optimize=True)
    print(f"{OUT.relative_to(ROOT)}: {W // 2} x {H // 2}")


if __name__ == "__main__":
    main()
