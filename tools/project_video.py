#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""A Tessera MIDI project's screens as video, for a demo filmed on a device: the project (a .tsp) played from PLAY,
untouched, as the firmware plays it (tests/tm_project_video.c, built here as Tessera MIDI), each page asked for a
clip as long as the piece.

  python3 tools/project_video.py PROJECT.tsp OUTDIR [--secs 220] [--clips landscape,home,...] [--color MOSAIC]
                                 [--ink FFFFFF] [--fps 30] [--still 120] [--caption] [--stretch 1.0] [--offset 0]

OUTDIR gets landscape-uncut.mp4 (LANDSCAPE, no caption), a clip per page asked (clips: below), stills/<clip>.png (the
frame at --still s) and timing.csv (the CHAIN's sections, the tracks ENTRIES takes out and lets in, the piece's peak
and end, in seconds from PLAY) with log.csv (every note out, every line to crow, the form's changes).

Each frame is the 240 x 240 screen drawn 4x, nearest, centred on 1920 x 1080 black (with --caption the page's name
in a corner), in --color: MENU > COLOR's ink or colour set (a device setting, not saved with the project: the
host's grey when not given; --ink then tints that grey). The firmware draws a frame every 1472 samples (44100/1472 = 29.96 frames a second); the MP4 is
--fps 30 constant (each output frame the screen at its time; 0: the exact 44100/1472). No audio: TM makes none.

A recording of the device playing it may run at another speed than the render (a device's clock against the
recorder's): --stretch R plays the picture R times as long (R = the render's tempo / the take's, from the take's
onsets), so it lines up with the take end to end; --offset S (where PLAY falls in the take) only adds timing.csv's
column of times in the take. The video starts at PLAY either way.

--card NAME:SECS:TITLE|LINE|.. adds a title card for the edit (the Tessera mark, yellow on black, the 5 x 7 font,
fades in and out), NAME.mp4 and stills/NAME.png, in the clips' format.
Needs ffmpeg (on the PATH, FFMPEG=path, or imageio-ffmpeg) and numpy, Pillow; a C compiler, run from the repo with
build/gen made (./build.sh).
"""
import argparse
import csv
import os
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build/host/tm_project_video"
FS, SPF, SCR = 44100, 1472, 240
W, H, SCALE = 1920, 1080, 4
FLAGS = ("-DTESSERA_MIDI_ONLY=1 -DMELODEE_PHYS=0 -DMELODEE_ORACLE=0 -DMELODEE_TRIO=0 -DMELODEE_USB_AUDIO=0 "
         "-DMELODEE_ACCESS=1 -DMELODEE_LOOK=1 -DCORE_TRACKS=8 -DMELODEE_VOICE_BUDGET=0 -DTESS_LFO_SLOPE=1 "
         "-DTESS_PC_IN=1 -DTESS_GENERATE=0").split() + ['-DMELODEE_VERSION="midi"']
# clip name: (the renderer's PAGE, TRACK 1..8 or 0 the project's own, the caption)
CLIPS = {"landscape-uncut": ("LANDSCAPE", 0, None),
         "home-1-4": ("HOME", 0, "HOME 1-4"), "home-5-8": ("HOME58", 0, "HOME 5-8"), "home-all": ("ALL", 0, "ALL TRACKS"),
         **{f"gen-t{t}": ("GEN", t, f"T{t} GEN") for t in range(1, 9)},
         "entries": ("ENTRIES", 0, "ENTRIES"), "chain": ("CHAIN", 0, "CHAIN"), "piece": ("PIECE", 0, "PIECE"),
         "energy": ("ENERGY", 0, "ENERGY"), "mixer": ("MIXER", 0, "MIXER")}


def build():
    if BIN.exists() and BIN.stat().st_mtime > max(p.stat().st_mtime for p in (ROOT / "firmware/src").rglob("*.[ch]")) \
            and BIN.stat().st_mtime > (ROOT / "tests/tm_project_video.c").stat().st_mtime:
        return
    BIN.parent.mkdir(parents=True, exist_ok=True)
    cc = os.environ.get("CC", "cc").split()
    subprocess.run(cc + ["-O1", "-ffp-contract=off", "-w", "-Ibuild/gen", "-Ifirmware/src", *FLAGS, "-o", str(BIN),
                         "tests/tm_project_video.c", "-lm"], cwd=ROOT, check=True)


def ffmpeg():
    exe = os.environ.get("FFMPEG") or shutil.which("ffmpeg")
    if exe:
        return exe
    import imageio_ffmpeg
    return imageio_ffmpeg.get_ffmpeg_exe()


def host_path(exe, p):
    """a path as the ffmpeg given reads it (a Windows ffmpeg.exe run from WSL: its Windows path)"""
    if exe.lower().endswith(".exe") and shutil.which("wslpath"):
        return subprocess.run(["wslpath", "-w", str(p)], capture_output=True, text=True, check=True).stdout.strip()
    return str(p)


def caption_png(s, ink, path):
    """the caption in the bottom left corner, in the device's 5 x 7 font (tools/gen_brand.py), 4 px a dot, on a
    transparent 1920 x 1080 laid over the clip"""
    sys.path.insert(0, str(ROOT / "tools"))
    from gen_brand import text                          # noqa: E402  (the Mono look's font)
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    text(ImageDraw.Draw(im), 48, H - 48 - 7 * 4, s, 4, fill=tuple(ink) + (255,))
    im.save(path)


def clip(tsp, out, name, page, track, secs, ink, fps, still, caption, stretch=1.0, log=None):
    exe = ffmpeg()
    mp4 = out / f"{name}.mp4"
    vf = f"scale={SCR * SCALE}:{SCR * SCALE}:flags=neighbor,pad={W}:{H}:(ow-iw)/2:(oh-ih)/2:black"
    cap = []
    if caption:
        png = out / f".{name}-caption.png"
        caption_png(caption, ink, png)
        cap = ["-loop", "1", "-i", host_path(exe, png)]
        vf = f"[0:v]{vf}[s];[s][1:v]overlay=0:0:shortest=1"
    if stretch != 1.0:
        vf += f",setpts=PTS*{stretch:.6f}"
    if fps:
        vf += f",fps={fps}"
    cmd = [exe, "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{SCR}x{SCR}",
           "-framerate", f"{FS}/{SPF}", "-i", "-", *cap, "-filter_complex" if cap else "-vf", vf, "-c:v", "libx264",
           "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p", "-g", "30", "-movflags", "+faststart", "-an",
           host_path(exe, mp4)]
    enc = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    args = [str(BIN), str(tsp), str(secs), page, str(track)] + ([str(log)] if log else [])
    ren = subprocess.Popen(args, stdout=subprocess.PIPE)
    tint = np.asarray(ink, dtype=np.uint16)
    n, still_at, fb = 0, round(still * FS / SPF), SCR * SCR * 3
    while True:
        b = ren.stdout.read(fb)
        if len(b) < fb:
            break
        f = np.frombuffer(b, np.uint8).reshape(SCR, SCR, 3)
        if ink != [255, 255, 255]:
            f = (f.astype(np.uint16) * tint // 255).astype(np.uint8)
        if n == still_at:
            (out / "stills").mkdir(exist_ok=True)
            Image.fromarray(f).resize((SCR * SCALE, SCR * SCALE), Image.NEAREST).save(out / "stills" / f"{name}.png")
        enc.stdin.write(f.tobytes())
        n += 1
    enc.stdin.close()
    if ren.wait() or enc.wait():
        raise SystemExit(f"{name}: the render or ffmpeg failed")
    if caption:
        png.unlink()
    print(f"{mp4}: {n} frames, {n * SPF / FS * stretch:.2f} s")


def timing(log, path, stretch=1.0, offset=0.0):
    """log.csv's form lines -> timing.csv: what changes, when"""
    rows, prev, peak = [], None, (-1, 0.0)
    with open(log, newline="") as f:
        for r in csv.reader(f):
            if r[0] != "form":
                continue
            t, letter, out, warn, pc, shape = float(r[1]), r[2], r[3], r[4], int(r[5]), int(r[6])
            if pc >= 0 and shape > peak[0]:
                peak = (shape, t)
            playing = len(r) < 9 or r[8] == "1"
            if prev is not None and prev[4] and not playing:
                rows.append((t, "stop", "the piece stopped (its end)", ""))
            if not playing:
                prev = None if prev is None else prev[:4] + (False,)
                continue
            if prev is None:
                rows.append((t, "start", f"section {letter}", "out: " + (" ".join(f"T{c}" for c in out if c != ".") or "none")))
            else:
                if letter != prev[0]:
                    rows.append((t, "section", f"{prev[0]} -> {letter}", ""))
                for k, (a, b) in enumerate(zip(prev[1], out)):
                    if a == "." and b != ".":
                        rows.append((t, "out", f"T{k + 1} out", ""))
                    elif a != "." and b == ".":
                        rows.append((t, "in", f"T{k + 1} in", ""))
                for k, (a, b) in enumerate(zip(prev[2], warn)):
                    if a == "." and b != ".":
                        rows.append((t, "warn", f"T{k + 1} about to change (ENTRIES' warning)", ""))
                if prev[3] < 100 <= pc:
                    rows.append((t, "piece", "the piece's end", ""))
            prev = (letter, out, warn, pc, True)
    if peak[0] >= 0:
        rows.append((peak[1], "piece", "the piece's peak (its shape's highest)", f"shape {peak[0]}"))
    rows.sort(key=lambda r: r[0])
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["video s", "video mm:ss.s", "take s", "what", "event", "note", "render s"])
        for t, what, ev, note in rows:
            v = t * stretch
            w.writerow([f"{v:.3f}", f"{int(v // 60)}:{v % 60:04.1f}", f"{v + offset:.3f}", what, ev, note, f"{t:.3f}"])
    print(f"{path}: {len(rows)} events")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("tsp", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--secs", type=int, default=220)
    ap.add_argument("--clips", default=",".join(CLIPS), help="names from: " + " ".join(CLIPS))
    ap.add_argument("--ink", default="FFFFFF", help="the ink as RGB hex (the device's Settings > COLOR)")
    ap.add_argument("--color", help="MENU > COLOR: YELLOW .. LILAC, MOSAIC, SUNSET, OCEAN, NEON (the device's)")
    ap.add_argument("--fps", default="30", help="the MP4's frame rate (0: the firmware's 44100/1472)")
    ap.add_argument("--still", type=float, default=120.0, help="the stills' time, s from PLAY")
    ap.add_argument("--caption", action="store_true", help="each clip's page name in a corner (not landscape-uncut)")
    ap.add_argument("--stretch", type=float, default=1.0, help="the picture this many times as long (a take's speed)")
    ap.add_argument("--offset", type=float, default=0.0, help="PLAY's place in the take, s (timing.csv only)")
    ap.add_argument("--card", action="append", default=[], metavar="NAME:SECS:TITLE|LINE|..",
                    help="a title card NAME.mp4 (the mark, TITLE large, the lines smaller); --clips '' for cards only")
    a = ap.parse_args()
    ink = [int(a.ink[i:i + 2], 16) for i in (0, 2, 4)]
    fps = None if a.fps in ("0", "") else a.fps
    a.out.mkdir(parents=True, exist_ok=True)
    build()
    if a.color:
        os.environ["TM_PV_COLOR"] = a.color.upper()
    names = [c for c in a.clips.split(",") if c]
    bad = [c for c in names if c not in CLIPS]
    if bad:
        raise SystemExit("no clip " + " ".join(bad))
    log = a.out / "log.csv"
    for i, name in enumerate(names):
        page, track, cap = CLIPS[name]
        clip(a.tsp, a.out, name, page, track, a.secs, ink, fps, a.still / a.stretch, cap if a.caption else None, a.stretch,
             log if i == 0 else None)
    if names:
        timing(log, a.out / "timing.csv", a.stretch, a.offset)
    for c in a.card:
        name, secs, lines = c.split(":", 2)
        card(a.out, name, float(secs), lines.split("|"), fps or "30")


def card(out, name, secs, lines, fps):
    """a title card, NAME.mp4 and stills/NAME.png: the mark (tools/gen_brand.py) in the Mono look's yellow on black,
    the first line large under it, the rest smaller, in the 5 x 7 font; 0.6 s fades in from black and out"""
    sys.path.insert(0, str(ROOT / "tools"))
    from gen_brand import BG, INK, centred, mark, text_w   # noqa: E402  (the brand pictures' ink, font and mark)
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    px = [12 if text_w(lines[0], 12) <= W - 240 else 9] + [5] * (len(lines) - 1)
    tall = 270 + 90 + sum(7 * p + 3 * p for p in px)    # (the mark, a gap, the lines: the whole block centred)
    y = (H - tall) // 2
    mark(d, W // 2, y + 135, 80)
    y += 270 + 90
    for i, (s, p) in enumerate(zip(lines, px)):
        centred(d, W, y, s, p, INK)
        y += 7 * p + (6 * p if i == 0 else 3 * p)
    (out / "stills").mkdir(exist_ok=True)
    png = out / "stills" / f"{name}.png"
    im.save(png)
    exe = ffmpeg()
    fade = 0.6
    subprocess.run([exe, "-y", "-loglevel", "error", "-loop", "1", "-framerate", str(fps), "-i", host_path(exe, png),
                    "-t", f"{secs}", "-vf", f"fade=in:st=0:d={fade},fade=out:st={secs - fade}:d={fade}",
                    "-r", str(fps), "-c:v", "libx264", "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p",
                    "-g", "30", "-movflags", "+faststart", "-an", host_path(exe, out / f"{name}.mp4")], check=True)
    print(f"{out / name}.mp4: {secs:.1f} s")


if __name__ == "__main__":
    sys.exit(main())
