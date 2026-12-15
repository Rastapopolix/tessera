#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the film's sound track, film/audio.wav. Run by make.sh."""
from sound import *; from plan import *
S=dict(SEC); N=lambda s:int(round(s*30))*1470
rig=rigmix('rig',100,TR); rigd=rigmix('rig',100); mp=rigmix('map',84); md=modmix(75,TM)
LV={}
def lev(x,t): return x*10**((t-lufs(x))/20)
a=edges(rig[:N(28)],.01,1.0); b=edges(rigd[N(28):N(68)],1.0,1.0); c=edges(md[:N(60.5)],.2,1.6); d=mp[:N(70)].copy()
g=10**((-17-lufs(rigd[N(28):N(68)]))/20); a*=g;b*=g;d*=g; c=lev(c,-18)
d=edges(d,.6,0); m=N(62); k=np.arange(N(70)-m)/(N(70)-m); d[m:]*=(np.clip(1-(k-.1)/.9,0,1)**1.6)[:,None].clip(0,1)
out=[]
for n,s in SEC:
    z=np.zeros((N(s),2),np.float32)
    if n=='rig': z=a
    if n=='dev': z=b
    if n=='mod': z=c
    if n=='map': z=d[:N(62)]
    if n=='end': z=d[N(62):N(70)]
    out.append(z)
x=limit(np.vstack(out)); print('I',lufs(x,W+'film/audio.wav'),'peak',np.abs(x).max(),len(x)/FS)
for n,q in (('rig tail',a[N(20):]),('dev',b),('mod',c),('map',d[:N(62)])): print(n,lufs(q))
