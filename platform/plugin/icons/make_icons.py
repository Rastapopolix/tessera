#!/usr/bin/env python3
"""The standalone app's icons, Cosmati's logo: a frame, four corners and a diamond, after the floors the Cosmati laid:
cosmati.ico (Windows: 16 to 256 px) and cosmati.icns (macOS: 16 to 1024 px). Whole pixels at every size: 16, 24 and 32 dots
for the small ones, 64 from 64 px up. The shape is web/family/cosmati.svg's, without its margin.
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


def logo(n):
    """the logo's rule on n dots; at 16 the corners a dot larger, or they are specks"""
    k = 0.75 if n == 16 else 0.6875

    def rule(q, d):
        if q > n * 0.81:
            return YEL
        if q < n * k and d > n * 0.87:
            return BLUE
        return PINK if d < n * 0.55 and q > n * 0.116 else BLACK
    return rule


def draw(px):
    n = {16: 16, 24: 24, 48: 24, 32: 32}.get(px, 64)
    return dots(n, logo(n)).resize((px, px), Image.NEAREST)


def main():
    ico = [draw(px) for px in (256, 128, 64, 48, 32, 24, 16)]
    ico[0].save(HERE / "cosmati.ico", format="ICO", sizes=[im.size for im in ico], append_images=ico[1:])
    draw(1024).save(HERE / "cosmati.icns", format="ICNS", append_images=[draw(px) for px in (512, 256, 128, 64, 32, 16)])
    print("icons:", HERE / "cosmati.ico", HERE / "cosmati.icns")


if __name__ == "__main__":
    main()
