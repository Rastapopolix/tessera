#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the features' own takes, mixed: each a small piece, played by Tessera Synth's engines. Run by make.sh."""
from sound import *
def cc(scene,ch,num,n,d0=64,sm=.03):
    """a track's CC as a curve over the take, 0..1, smoothed as a synth would"""
    ev=[(float(r[0]),int(r[4])) for r in (l.strip().split(',') for l in open(f'{W}film/{scene}/log.csv')) if len(r)==5 and r[1]=='cc' and int(r[2])==ch and int(r[3])==num]
    g=np.full(n,d0/127,np.float32)
    for t,v in ev: g[int(t*FS):]=v/127
    k=int(sm*FS); return np.convolve(np.pad(g,(k,0),'edge'),np.ones(k,np.float32)/k,'valid')[1:n+1]
def mixd(scene,secs,P,echo=None,beat=.5):
    """P: name -> (stem, level dB, pan, reverb send, ducked by the kick)"""
    n=secs*FS; dry=np.zeros((n,2),np.float32); wet=np.zeros_like(dry); g=duck(f'{W}film/{scene}/log.csv',n)
    for k,(x,db,p,s,dk) in P.items():
        x=pan(norm(x[:n],db),p)
        if dk: x=x*g
        if echo and k in echo:
            d=int(.75*beat*FS); o=np.zeros_like(x)
            for i in range(1,4): o[i*d:]+=lp(x[:-i*d],2400)[:,::-1 if i%2 else 1]*.4**i
            x=x+o
        dry+=x; wet+=x*s
    y=dry+hp(rev(wet),180)*.75
    return y+.7*hp(y,1800)
def kit(s,secs,kt=1,tr=10):
    x=stem(s,tr,secs,10,kt); return x+1.4*hp(x,2500)
def drums_mix():
    s,S='drums',60
    a=stem(s,1,S,10,1); b=stem(s,11,S,10,1); d=a+b*.8; d=d+1.4*hp(d,2500)
    return mixd(s,S,dict(d=(d,-18,0,.06,0),pad=(lp(hp(stem(s,2,S,19,1),150),5000),-27,0,.4,1),bass=(lp(stem(s,3,S,6,9),1500),-23,0,0,1)))
def grow_mix():
    s,S='grow',50
    return mixd(s,S,dict(g=(lp(hp(stem(s,1,S,12,19),180),7000),-22,-.2,.45,0),c=(hp(stem(s,2,S,12,35),200),-25,.35,.4,0),pad=(lp(hp(stem(s,3,S,6,8),130),3500),-27,0,.4,0)),('g','c'),60/92)
def chords_mix():
    s,S='chords',50
    return mixd(s,S,dict(k=(hp(stem(s,1,S,19,11),110),-20,0,.3,0),bass=(lp(stem(s,2,S,6,9),1500),-22,0,0,1),d=(kit(s,S,0,3),-23,0,.1,0)))
def slow_mix():
    s,S='slow',50; n=S*FS
    x=hp(stem(s,1,S,19,23),150)[:n]; f=cc(s,1,74,n)[:,None]
    x=lp(x,420)*(1-f)+lp(x,1500)*np.minimum(f*1.6,1)*.6+x*f**2*.7          # (CC 74: the filter)
    p=hp(stem(s,2,S,6,15),110)[:n]
    p=norm(p,-21)*(.06+.94*cc(s,2,7,n,0,.06)**1.3)[:,None]                  # (CC 7: its level)
    y=mixd(s,S,dict(stab=(x,-22,-.1,.35,0),d=(kit(s,S,0,3),-25,0,.15,0)),('stab',),.75)
    return y+p+hp(rev(p*.4),180)*.75
def midi_mix():
    s,S='midi',60
    return mixd(s,S,dict(d=(kit(s,S,0,1),-19,0,.06,0),k=(hp(stem(s,2,S,6,5)+stem(s,3,S,6,5)*0+stem(s,5,S,6,5)+stem(s,4,S,6,5)*0,150),-26,-.1,.35,1),
        lead=(lp(hp(stem(s,3,S,12,7),220),7500),-26,.25,.4,0),bass=(lp(stem(s,4,S,6,0,-12),1600),-22,0,0,1)))
