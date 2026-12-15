#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the film's sections and when each part of the rig comes in. Run by make.sh."""
TR=dict(hub=1.6,din=4,drum=8,crow=12,jf=16,ws=16.6)
TM=dict(hub=.1,crow=.4,osc=1.0,cv=1.8,jf=11.0,ws=22.2,mod=34.4,rnd=46.2)
# (name, take, from, to)
INTRO,TITLE,CARD=3.7,5.4,2.5
SEC=[('intro',INTRO),('title',TITLE),('rig',28.0),('c_dev',CARD),('dev',14.0),('c_drums',CARD),('drums',40.0),('c_grow',CARD),('grow',23.5),
 ('c_chords',CARD),('chords',32.7),('c_midi',CARD),('midi',31.3),('c_slow',CARD),('slow',27.0),('c_mod',CARD),('mod',60.5),
 ('c_form',CARD),('entr',14.0),('moves',14.0),('land',30.0),('c_map',CARD+.3),('map',62.0),('end',8.0)]
