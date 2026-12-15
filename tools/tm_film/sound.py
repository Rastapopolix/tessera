#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the two mixes, the limiter and the loudness. Run by make.sh."""
from mix import *
import json
def fade_in_at(x,t,f=.25):
    g=np.zeros(len(x),np.float32); a=int(t*FS); n=int(f*FS); g[a:]=1; g[a:a+n]=np.sin(.5*np.pi*np.arange(n)/n)**2 if t>0 else 1
    return x*g[:,None]
def edges(x,a,b):
    g=np.ones(len(x),np.float32); n=int(a*FS); 
    if n: g[:n]=np.sin(.5*np.pi*np.arange(n)/n)**2
    n=int(b*FS)
    if n: g[-n:]*=np.cos(.5*np.pi*np.arange(n)/n)**2
    return x*g[:,None]
def rigmix(scene,secs,T=None):
    T=T or {}
    log=f'{W}film/{scene}/log.csv'; n=secs*FS
    P={ 'drum':(stem(scene,1,secs,10,1),-19,0,.05,'drum'),
        'bass':(lp(mod(scene,'osc',secs),1400),-20.5,0,.0,'crow'),
        'stab':(lp(hp(stem(scene,3,secs,19,23),180),6000),-23,-.15,.40,'din'),
        'lead':(mod(scene,'w',secs),-24,.22,.45,'ws'),
        'pad':(hp(hp(mod(scene,'jf',secs),190),150),-24.5,0,.35,'jf'),
        'keys':(lp(hp(stem(scene,6,secs,12,19,12),250),7500),-28.5,-.4,.5,'din'),
        'wood':(hp(stem(scene,7,secs,12,35,0),200),-30,.45,.4,'drum'),
        'low':(hp(lp(stem(scene,8,secs,6,14),700),90),-35,0,.15,'din')}
    dr=P['drum'][0]; P['drum']=(dr+1.6*hp(dr,2500),)+P['drum'][1:]
    dry=np.zeros((n,2),np.float32); wet=np.zeros_like(dry); g=duck(log,n)
    for k,(x,db,p,s,dev) in P.items():
        x=norm(x[:n],db); x=pan(fade_in_at(x,T.get(dev,0)),p)
        if k in('stab','pad','low','bass'): x=x*(g if k!='bass' else (.5+.5*g))
        dry+=x; wet+=x*s
    y=dry+hp(rev(wet),180)*.75
    return y+.9*hp(y,1800)
def modmix(secs,T):
    s='modular'
    osc=fade_in_at(norm(lp(mod(s,'osc',secs),1600),-21.5),T['cv']+.5)
    jf=norm(hp(hp(mod(s,'jf',secs),130),100),-22)
    w=norm(mod(s,'w',secs),-21.5)
    v=norm(hp(stem(s,5,secs,12,37),150),-25)
    d=int(.75*60/84*FS)                        # a dotted eighth's echo on the line and the volts
    def echo(x):
        o=np.zeros_like(x)
        for k in range(1,4): o[k*d:]+=lp(x[:-k*d],2600)[:, ::-1 if k%2 else 1]*.42**k
        return o
    w=w+echo(w); v=pan(v,-.3); v=v+echo(v)
    dry=osc+jf+pan(w,.2)+v
    return dry+hp(rev(osc*.06+jf*.45+w*.4+v*.5),170)*.9
def limit(x,ceil=.89):
    a=np.abs(x).max(1); w=int(.004*FS); from_=np.lib.stride_tricks
    from scipy.ndimage import maximum_filter1d,uniform_filter1d
    g=np.minimum(1,ceil/np.maximum(maximum_filter1d(a,2*w+1),1e-6)); g=uniform_filter1d(g,w)
    return np.clip(x*g[:,None],-ceil,ceil)
def lufs(x,name='/tmp/l.wav'):
    wavfile.write(name,FS,(np.clip(x,-1,1)*32767).astype(np.int16))
    r=subprocess.run(['ffmpeg','-hide_banner','-nostats','-i',name,'-af','ebur128','-f','null','-'],capture_output=True,text=True).stderr
    return float(r.split('Summary:')[1].split('I:')[1].split('LUFS')[0])
