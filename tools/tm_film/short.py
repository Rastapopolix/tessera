#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's short cut (tessera-midi-1.0-short.mp4, 78 s): one piece of music from end to end, joined on its bar lines from
the takes short, map and form; after make.sh's takes and sound: short.py [STILLS.png], short.py with no name makes the film."""
from render import *
from sound import *
T2 = dict(hub=.1, din=.2, drum=2, crow=4, jf=8, ws=8.3)
ON = dict(hub=-9, crow=-9, osc=-9, cv=-9, jf=-9, ws=-9, mod=1e9, rnd=1e9)
SECS = 78.0
# film from, to, take, the take's time at `from` (the music; the picture keeps to it)
CUTS = [(0, 44, 'short', 0), (44, 50, 'map', 4), (50, 62, 'map', 14), (62, 78, 'form', 26)]
SHOTS = [0, 14, 26, 36, 44, 50, 62, 72, 78]
SAY = [(.3, 3.9, "The FM-1, a sequencer for your gear"), (4.2, 7.7, "Synths and drum machines"), (8.2, 13.7, "crow, Just Friends and W/"),
       (14.3, 19.7, "Just Friends plays the chords"), (20.2, 25.7, "W/ plays the melody, straight from ii"),
       (26.3, 30.8, "Euclid on any drum, over the groove"), (31.2, 35.7, "Seven cowbells in sixteen"),
       (36.3, 39.9, "GROW: a melody grown like a plant"), (40.2, 43.7, "Eight tracks, a generator on each"),
       (44.2, 46.9, "The whole piece, in your browser"), (47.1, 49.9, "Click tracks out of section B"),
       (52.0, 56.3, "B plays without drums or bass"), (56.7, 59.8, "Then A brings them back"),
       (62.3, 67.3, "A boatman crosses with each section"), (67.7, 71.7, "The rain leaves with the old shore")]
for a, b, s in SAY: assert b - a >= 2.6 and len(s) / (b - a) < 15 and len(s) <= 38, s


def close_up():                                  # the modular's drawing, played by the rig's tracks
    k = Take('short')
    k.on = {3: k.on.get(2, []), 1: k.on.get(5, []), 2: k.on.get(4, [])}; k.inn = []
    return k


def last_card():
    i = Image.fromarray(endc().copy()); q = ImageDraw.Draw(i)
    for k, l in enumerate(("SOUNDS: TESSERA SYNTH'S ENGINES, AND APPROXIMATIONS", "OF THE VOICE, JUST FRIENDS AND W/.")):
        mono(q, (1920 - text_w(l, 3)) // 2, 900 + k * 38, l, 3, (150, 146, 134))
    return np.asarray(i)


KM = None


def shot_at(t):
    global KM
    im = Z()
    if t < 14: rig(im, take('short'), t, T2)
    elif t < 26: KM = KM or close_up(); modular(im, KM, t, ON)
    elif t < 44:
        device(im, take('short'), t)
        if t < 36:
            ring(im, 1620, 480, 16, 5, t, 'OPEN HAT', 1)
            if t >= 31: ring(im, 300, 480, 16, 7, t, 'COWBELL', ss((t - 31) / .3))
    elif t < 50: im = editor(t - 40)
    elif t < 62: im = editor(t - 36)
    elif t < 72: im = lake(t - 36)
    else: return still('short_end', last_card, t - 72, 6, .5, 2)
    a = max(x for x in SHOTS if x <= t); b = min(x for x in SHOTS if x > t)
    im = dim(im, min(ss((t - a + .03) / .15) if a else ss(t / .4), ss((b - t) / .15)))
    cap(im, SAY, t)
    return im


def music():
    src = dict(short=rigmix('short', 50, T2), map=rigmix('map', 84), form=rigmix('form', 80))
    f = int(.012 * FS); out = np.zeros((int(SECS * FS) + f, 2), np.float32)
    ref = rms(src['map'][4 * FS:14 * FS])
    for k in ('short', 'form'): src[k] = src[k] * 10 ** ((ref - rms(src[k][26 * FS:36 * FS])) / 20)
    for a, b, k, at in CUTS:                     # each join a 12 ms crossfade on the bar line
        n = int((b - a) * FS) + f; x = src[k][int(at * FS):int(at * FS) + n].copy()
        if a: x[:f] *= np.linspace(0, 1, f)[:, None]
        x[-f:] *= np.linspace(1, 0, f)[:, None]
        out[int(a * FS):int(a * FS) + n] += x
    out = out[:int(SECS * FS)]; n = int(5.5 * FS)
    out[-n:] *= (np.cos(.5 * np.pi * np.arange(n) / n) ** 2)[:, None]
    out = limit(out * 10 ** ((-16.5 - lufs(out)) / 20))
    print('I', lufs(out, W + 'film/short.wav'), 'peak', np.abs(out).max())


if len(sys.argv) > 1:
    ts = [1, 6, 12, 17, 23, 29, 34, 38, 45.2, 49.5, 54, 59, 64, 67, 68.8, 75]
    m = Image.new('RGB', (4 * 485, 4 * 275), '#444')
    for i, t in enumerate(ts): m.paste(Image.fromarray(shot_at(t)).resize((480, 270), Image.LANCZOS), (i % 4 * 485, i // 4 * 275))
    m.save(sys.argv[1])
else:
    music(); o = W + 'tessera-midi-1.0-short'
    p = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '1920x1080', '-framerate', '30', '-i', '-',
        '-i', W + 'film/short.wav', '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '17', '-pix_fmt', 'yuv420p', '-color_range', 'tv', '-colorspace', 'bt709',
        '-color_primaries', 'bt709', '-color_trc', 'bt709', '-vf', 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p', '-c:a', 'aac', '-b:a', '256k', '-ar', '48000',
        '-movflags', '+faststart', o + '.tmp.mp4'], stdin=subprocess.PIPE)
    for i in range(int(SECS * 30)): p.stdin.write(shot_at(i / 30).tobytes())
    p.stdin.close(); assert p.wait() == 0; os.replace(o + '.tmp.mp4', o + '.mp4')
    at = lambda t: f'00:{int(t) // 60:02d}:{int(t) % 60:02d},{int(round(t * 1000)) % 1000:03d}'
    open(o + '.srt', 'w').write('\n'.join(f'{k + 1}\n{at(a)} --> {at(b)}\n{s}\n' for k, (a, b, s) in enumerate(SAY)))
