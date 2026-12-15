#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the sounds: a stem a track from tests/tm_voices.c, the modules from tests/tm_modules.c, a room. Run by make.sh."""
import os,subprocess,sys,numpy as np
from scipy.signal import fftconvolve,butter,sosfilt
from scipy.io import wavfile
W = os.environ.get('TM_FILM', os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) + '/build/tm_film') + '/'; FS=44100
def stem(scene,ch,secs,eng,pre,tr=0,*p):
    o=f'{W}film/{scene}/s{ch}.wav'
    subprocess.run([W+'tm_voices',f'{W}film/{scene}/log.csv',str(ch),str(secs),str(eng),str(pre),str(tr),o,*p],check=True)
    return wavfile.read(o)[1].astype(np.float32)/32768
def mod(scene,k,secs):
    o=f'{W}film/{scene}/m_{k}.wav'; subprocess.run([W+'tm_modules',f'{W}film/{scene}/log.csv',str(secs),k,o],check=True)
    return wavfile.read(o)[1].astype(np.float32)/32768
def rms(x): 
    a=np.abs(x).max(1); g=a>a.max()*.02
    return 20*np.log10(np.sqrt((x[g]**2).mean())+1e-9)
def norm(x,db): return x*10**((db-rms(x))/20)
rng=np.random.default_rng(3)
def ir(sec,lo=250,hi=5200,pre=.018):
    n=int(sec*FS); t=np.arange(n)/FS
    h=rng.normal(size=(n,2)).astype(np.float32)*np.exp(-6.9*t/sec)[:,None]
    d=np.exp(-6.9*t/(sec*.45))[:,None]   # highs die sooner
    s=butter(2,[lo,1800],'band',fs=FS,output='sos'); s2=butter(2,[1800,hi],'band',fs=FS,output='sos')
    h=sosfilt(s,h,axis=0)+sosfilt(s2,h*d,axis=0)*.7
    h=np.vstack([np.zeros((int(pre*FS),2)),h]); return (h/np.sqrt((h**2).sum(0))).astype(np.float32)
IR=ir(2.6)
def rev(x): return np.stack([fftconvolve(x[:,c],IR[:,c])[:len(x)] for c in (0,1)],1)
def hp(x,f): return sosfilt(butter(2,f,'high',fs=FS,output='sos'),x,axis=0)
def lp(x,f): return sosfilt(butter(2,f,'low',fs=FS,output='sos'),x,axis=0)
def pan(x,p): return x*np.array([min(1,1-p),min(1,1+p)],np.float32)
def duck(log,n,ch=1,note=36,depth=.35):
    g=np.ones(n,np.float32); e=1-depth*np.exp(-np.arange(int(.35*FS))/FS/.09)
    for l in open(log):
        r=l.split(',')
        if len(r)==5 and r[1]=='on' and int(r[2])==ch and int(r[3])==note:
            i=int(float(r[0])*FS); m=min(len(e),n-i)
            if m>0: g[i:i+m]=np.minimum(g[i:i+m],e[:m])
    return g[:,None]
