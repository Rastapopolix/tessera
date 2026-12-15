#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: its captions as a file (tessera-midi-1.0.srt), and the sections' times for a list of chapters. Run by make.sh."""
from render import CAPS, SEC, W_


def at(t):
    m = int(round(t * 1000))
    return f'{m // 3600000:02d}:{m // 60000 % 60:02d}:{m // 1000 % 60:02d},{m % 1000:03d}'


t, out = 0, []
for sec, secs in SEC:
    print(f'{int(t) // 60}:{int(t) % 60:02d} {sec}')
    for a, b, text in CAPS.get(sec, [(0, secs, 'Tessera MIDI 1.0: the FM-1 as a sequencer for your gear')] if sec == 'title' else []):
        out.append(f'{len(out) + 1}\n{at(t + a)} --> {at(t + b)}\n{text}\n')
    t += secs
open(W_ + 'tessera-midi-1.0.srt', 'w').write('\n'.join(out))
