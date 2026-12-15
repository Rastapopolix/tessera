#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the film's sound track, film/audio.wav. Run by make.sh."""
from sound import *; from featmix import *; from plan import *
S=dict(SEC); N=lambda s:int(round(s*30))*1470
rig=rigmix('rig',100,TR); rigd=rigmix('rig',100); mp=rigmix('map',84); md=modmix(75,TM); fo=rigmix('form',80); mo=rigmix('moves',40)
def lev(x,t): return x*10**((t-lufs(x))/20)
g=10**((-17-lufs(rigd[N(28):N(68)]))/20)
def cut(x,a,s,l=None,i=.35,o=1.0):
    y=x[N(a):N(a)+N(s)].copy(); return edges(lev(y,l) if l else y*g,i,o)
O=dict(rig=cut(rig,0,S['rig'],i=.01),dev=cut(rigd,28,S['dev'],i=1.0),drums=cut(drums_mix(),0,S['drums'],-17.5,.05),grow=cut(grow_mix(),0,S['grow'],-18.5,.05),
 chords=cut(chords_mix(),0,S['chords'],-18,.05),midi=cut(midi_mix(),0,S['midi'],-17.5,.05),slow=cut(slow_mix(),0,S['slow'],-18.5,.05),mod=cut(md,0,S['mod'],-18,.2,1.6),
 entr=cut(fo,0,S['entr'],-17.5,.05,.4),moves=cut(mo,16,S['moves'],-17.5,.3,.4),land=cut(fo,14,S['land'],-17.5,.3,1.2))
d=edges(mp[:N(70)]*g,.6,0); m=N(62); k=np.arange(N(70)-m)/(N(70)-m); d[m:]*=(np.clip(1-(k-.1)/.9,0,1)**1.6)[:,None]
O['map']=d[:m]; O['end']=d[m:]
x=limit(np.vstack([O.get(n,np.zeros((N(s),2),np.float32))[:N(s)] for n,s in SEC])); print('I',lufs(x,W+'film/audio.wav'),'peak',np.abs(x).max(),len(x)/FS)
for n,q in O.items(): print(n,round(lufs(q),1),end='; ')
