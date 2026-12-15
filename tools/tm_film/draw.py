#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the film's line drawings: layers on black, 1920 x 1080, drawn at twice the size with the manual's own functions"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, ROOT + '/tools')
import cv2, numpy as np
from PIL import Image, ImageDraw
import gen_setup_diagram as G
from gen_brand import mark, text as mono, text_w
Y=(255,208,32); WARM=(236,234,226); LINE=G.LINE; BLUE=G.POWER; DIM=(120,118,110)
def canvas(): 
    im=Image.new('RGB',(3840,2160)); return im,ImageDraw.Draw(im)
def done(im): return cv2.resize(np.asarray(im),(1920,1080),interpolation=cv2.INTER_AREA)
def layer(f):
    im,d=canvas(); r=f(im,d); return done(im),r
def lab(d,x,y,s,px=3,c=WARM,centre=True):          # x, y in film pixels, px a film pixel's font scale
    q=int(px*2); mono(d,int(x*2)-(text_w(s,q)//2 if centre else 0),int(y*2),s,q,c)
def wrap(s,n):
    out=[];l=''
    for w in s.split():
        if len((l+' '+w).strip())<=n: l=(l+' '+w).strip()
        else: out.append(l); l=w
    return out+[l]
def caption(s,c=WARM,px=8):
    im=Image.new('RGB',(1920,1080)); d=ImageDraw.Draw(im)
    ls=wrap(s,(1920-120)//(6*px)); y=948-(len(ls)-1)*34-28
    for l in ls: mono(d,(1920-text_w(l,px))//2,y,l,px,c); y+=78
    return np.asarray(im)
def lockup():
    im=Image.new('RGB',(1920,1080)); d=ImageDraw.Draw(im); mark(d,76,62,14); mono(d,118,48,'TESSERA MIDI 1.0',4,(178,146,22)); return np.asarray(im)
def card(lines,m=56,y0=330,c=Y):
    im=Image.new('RGB',(1920,1080)); d=ImageDraw.Draw(im)
    if m: mark(d,960,y0,m)
    y=y0+190 if m else 430
    for s,px,dimmed in lines:
        for l in wrap(s,(1920-160)//(6*px)):
            mono(d,(1920-text_w(l,px))//2,y,l,px,tuple(int(v*.72) for v in c) if dimmed else c); y+=7*px+max(12,3*px)
        y+=3*px
    return np.asarray(im)
class Path:
    """a cable: a polyline in film pixels; drawn up to a share p, and the point a share along it"""
    def __init__(s,pts,col=Y,w=5,head=True):
        s.p=np.array(pts,np.float64); s.c=col; s.w=w; s.head=head
        s.l=np.hypot(*(np.diff(s.p,axis=0).T)); s.L=s.l.sum(); s.cum=np.r_[0,np.cumsum(s.l)]
    def at(s,u):
        d=np.clip(u,0,1)*s.L; i=min(len(s.l)-1,np.searchsorted(s.cum,d,'right')-1)
        return s.p[i]+(s.p[i+1]-s.p[i])*((d-s.cum[i])/max(s.l[i],1e-9))
    def draw(s,im,u,g=1.0,dash=0,phase=0):
        c=tuple(int(v*g) for v in s.c); SH=4; f=lambda q:tuple(int(round(v*16)) for v in q)
        if u<=0: return
        if dash:
            d=-(phase%(dash*1.6)); end=s.L*u
            while d<end:
                a,b=max(d,0),min(d+dash,end)
                if b>a: cv2.line(im,f(s.at(a/s.L)),f(s.at(b/s.L)),c,s.w,cv2.LINE_AA,SH)
                d+=dash*1.6
            return
        end=s.L*u-(14 if s.head and u>=1 else 0); q=[s.p[0]]
        for i in range(len(s.l)):
            if s.cum[i+1]<end: q.append(s.p[i+1])
        q.append(s.at(end/s.L))
        for a,b in zip(q,q[1:]): cv2.line(im,f(a),f(b),c,s.w,cv2.LINE_AA,SH)
        if s.head and u>=1:
            e=s.p[-1]; v=(s.p[-1]-s.p[-2]); v=v/np.hypot(*v); n=np.array([-v[1],v[0]])
            cv2.fillConvexPoly(im,np.array([f(e),f(e-v*18+n*11),f(e-v*18-n*11)],np.int32),c,cv2.LINE_AA,SH)
def dot(im,xy,r,c,a=1.0):
    cv2.circle(im,tuple(int(round(v*16)) for v in xy),int(r*16),tuple(int(v*a) for v in c),-1,cv2.LINE_AA,4)
