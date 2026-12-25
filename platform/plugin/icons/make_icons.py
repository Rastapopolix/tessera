#!/usr/bin/env python3
"""The standalone app's icons, Cosmati's logo: a square in a diamond in a square, after the floors the Cosmati laid:
cosmati.ico (Windows: 16 to 256 px) and cosmati.icns (macOS: 16 to 1024 px). Whole pixels at every size: from 128 px the
logo's own 37 x 37 dots (web/family/cosmati.png's), below that simpler ones drawn for 16, 24 and 32, where 37 would blur.
The panel's header has it in one ink (panel.cpp). Needs Pillow. Run from anywhere: python3 platform/plugin/icons/make_icons.py"""
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
YEL, BLUE, PINK, BLACK = (0xFF, 0xD0, 0x20, 255), (0x88, 0xC0, 0xFF, 255), (0xFF, 0x58, 0xB0, 255), (0, 0, 0, 255)


def dots(n, rule):
    """n x n dots by rule(q, d): the distance from the middle as a square's (q) and as a diamond's (d), in half dots"""
    im = Image.new("RGBA", (n, n), BLACK)
    for y in range(n):
        for x in range(n):
            a, b = abs(2 * x - n + 1), abs(2 * y - n + 1)
            im.putpixel((x, y), rule(max(a, b), a + b))
    return im


def logo37(q, d):
    if q in (32, 34) or q <= 2 or 8 <= q <= 10:
        return YEL
    if d in (28, 30):
        return BLUE
    return PINK if d >= 40 and q <= 26 else BLACK


def small16(q, d):
    if q == 15 or q <= 3:
        return YEL
    if d == 12:
        return BLUE
    return PINK if d >= 18 and q <= 11 else BLACK


def small24(q, d):
    if q >= 21 or q <= 5:
        return YEL
    if d in (16, 18):
        return BLUE
    return PINK if d >= 26 and q <= 17 else BLACK


def small32(q, d):
    if q >= 29 or q <= 7:
        return YEL
    if d in (22, 24, 26):
        return BLUE
    return PINK if d >= 34 and q <= 23 else BLACK


def draw(px):
    n, rule = {16: (16, small16), 24: (24, small24), 48: (24, small24), 32: (32, small32), 64: (32, small32)}.get(px, (37, logo37))
    k = px // n
    im = Image.new("RGBA", (px, px), BLACK)
    im.paste(dots(n, rule).resize((n * k, n * k), Image.NEAREST), ((px - n * k) // 2,) * 2)
    return im


def main():
    ico = [draw(px) for px in (256, 128, 64, 48, 32, 24, 16)]
    ico[0].save(HERE / "cosmati.ico", format="ICO", sizes=[im.size for im in ico], append_images=ico[1:])
    draw(1024).save(HERE / "cosmati.icns", format="ICNS", append_images=[draw(px) for px in (512, 256, 128, 64, 32, 16)])
    print("icons:", HERE / "cosmati.ico", HERE / "cosmati.icns")


if __name__ == "__main__":
    main()
