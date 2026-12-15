#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the film: every section drawn and encoded (render.py [SECTION ..]), film/vN_section.mp4. Run by make.sh."""
import sys,os
from scenes import *; from plan import *; import plan
import scenes; scenes.TR=plan.TR; scenes.TM=plan.TM
TR,TM=plan.TR,plan.TM
H,Wd=1080,1920
def Z(): return np.zeros((H,Wd,3),np.uint8)
def dim(im,g): return im if g>=.999 else cv2.convertScaleAbs(im,alpha=g,beta=0)
CAPS={
'rig':[(.3,3.8,"No sound of its own"),(4.0,7.8,"It plays yours: a synth, over MIDI"),(8.0,11.8,"A drum machine, over USB"),(12.0,15.8,"crow, and a voice in your modular"),(16.0,21.6,"Just Friends and W/ on the ii bus"),(22.0,27.6,"One hub, one cable to the FM-1")],
'dev':[(.4,3.9,"HOME: four tracks at a time"),(4.0,7.9,"Then the other four"),(8.0,13.8,"Or all eight on one screen"),(14.0,19.8,"Chords of up to six notes"),(20.0,25.8,"An echo made of MIDI notes"),(26.0,33.8,"GROW: a melody grown like a plant"),(34.0,39.6,"Each drum: its own note and channel")],
'mod':[(.3,5.5,"crow turns a track into voltages"),(5.7,10.8,"Pitch on output 1, a gate on 2"),(11.4,16.8,"Just Friends plays the chords"),(17.0,22.4,"Six voices, no MIDI module between"),(22.8,28.3,"W/ plays a line over them"),(28.5,33.9,"Velocity sets each note's level"),(34.4,39.8,"Mods move their sound"),(40.0,45.7,"RUN and FM, with no patch cable"),(46.4,50.9,"And voltages come back in"),(51.1,58.8,"Random volts, played in key")],
'map':[(.2,2.9,"Plug the FM-1 into a computer"),(3.3,9.2,"Click a track in B to take it out"),(9.8,15.7,"Drums, bass and wood sit B out"),(16.2,23.6,"The FM-1 plays what you drew"),(25.6,29.4,"Stabs out of C, the pad fading in"),(29.7,33.4,"Changed your mind? Undo"),(34.6,43.6,"Draw the energy, point by point"),(44.2,47.8,"Apply keeps it"),(48.3,54.6,"Save it, unplug, play it on your gear"),(55.0,61.6,"Eight tracks, 32 mods, one map")]}
for k,v in CAPS.items():
    for a,b,s in v: assert b-a>=2.6 and len(s)/(b-a)<15 and len(s)<=38,(k,s,len(s))
INTRO_F=[l.split() for l in open(W_+'film/intro/frames.txt') if l.strip()]
def intro(t,d):
    u=0
    for n,ms in INTRO_F:
        u+=int(ms)/1000
        if t<u or n==INTRO_F[-1][0]:
            im=Z(); f=np.asarray(Image.open(W_+'film/intro/'+n).convert('RGB')); im[60:1020,480:1440]=cv2.resize(f,(960,960),interpolation=cv2.INTER_NEAREST); break
    return dim(im,ss((d-t)/.4))
_C={}
def still(key,f,t,d,i=.4,o=.4):
    if key not in _C: _C[key]=f()
    return dim(_C[key],min(ss(t/i),ss((d-t)/o)))
def title():
    im=card([("TESSERA MIDI 1.0",16,False),("The FM-1 as a sequencer for your gear",6,True)],56,330).copy()
    d=Image.fromarray(im); q=ImageDraw.Draw(d)
    for k,l in enumerate(("IT MAKES NO SOUND OF ITS OWN. HERE, TESSERA SYNTH'S ENGINES PLAY THE SYNTHS,","AND APPROXIMATIONS STAND IN FOR CROW'S VOICE, JUST FRIENDS AND W/.")): mono(q,(1920-text_w(l,3))//2,900+k*38,l,3,(150,146,134))
    return np.asarray(d)
def endc(): return card([("TESSERA MIDI 1.0",16,False),("rastapopolix.github.io/tessera",6,True),("Free, GPL-3.0. Installs from the browser.",5,True)],56,330)
SH=json.load(open(W_+'film/map/shots.json')); POS=np.array(SH['pos'])
import functools
@functools.lru_cache(8)
def shot(i): return cv2.cvtColor(cv2.imread(f'{W_}film/map/shots/{i:04d}.jpg'),cv2.COLOR_BGR2RGB)
ARROW=np.array([(0,0),(0,30),(7.5,23.5),(12.5,35),(18,32.6),(13,21.5),(23,21.5)])*1.25
def editor(t):
    im=Z(); i=min(len(POS)-1,int((t-3.0)/.1+1e-6)); im[100:860]=shot(i); add(im,LOCK)
    x=np.interp(t,POS[:,0],POS[:,1]); y=np.interp(t,POS[:,0],POS[:,2])+100
    for tc,k in SH['clicks']:
        u=(t-tc)/.45
        if 0<=u<1 and k!='shape' or (k=='shape' and 0<=u<1): cv2.circle(im,(int(x*16),int(y*16)),int((10+34*u)*16),tuple(int(v*(1-u)) for v in (255,255,255)),3,cv2.LINE_AA,4)
    p=((ARROW+[x,y])*16).astype(np.int32); cv2.fillPoly(im,[p],(255,255,255),cv2.LINE_AA,4); cv2.polylines(im,[p],True,(0,0,0),2,cv2.LINE_AA,4)
    return im
LX,LY,LW,LHt=900,150,900,640
L_LAP=layer(lambda im,d:G.laptop(d,LX*2,LY*2,LW*2,LHt*2))[0]
P_LAP=Path([U,(U[0],FY-25),(640,FY-25),(640,LY+LHt-15),(LX-10,LY+LHt-15)])
def laptop(t,tk):
    im=Z(); add(im,LOCK); add(im,L_LAP); g=ss((t-.9)/.5)
    x0,y0,x1,y1=LX+40,LY+20,LX+LW-40,LY+LHt-50
    s=shot(0); w=x1-x0; h=int(w*760/1920); q=cv2.resize(s,(w,h),interpolation=cv2.INTER_AREA); yy=y0+(y1-y0-h)//2
    im[y0:y1,x0:x1]=dim(np.full((y1-y0,w,3),17,np.uint8),g); im[yy:yy+h,x0:x1]=dim(q,g)
    P_LAP.draw(im,ss(t/.8)); fm1col(im,tk,t,1); return im
TK={}
def take(n):
    if n not in TK: TK[n]=Take(n)
    return TK[n]
def frame(sec,t,d):
    if sec=='intro': return intro(t,d)
    if sec=='title': return still('t',title,t,d,.8)
    if sec=='card1': return still('c1',lambda:card([("Eight tracks",14,False),("Twice Tessera Synth's four",6,True)],0),t,d)
    if sec=='card2': return still('c2',lambda:card([("Out to the modular",14,False),("crow, Just Friends and W/",6,True)],0),t,d)
    if sec=='card3': return still('c3',lambda:card([("The Map",14,False),("Compose the piece in your browser",6,True)],0),t,d)
    if sec=='end': return still('e',endc,t,d,.6,2.5)
    if sec=='rig': im=Z(); rig(im,take('rig'),t,TR)
    if sec=='dev': im=Z(); device(im,take('rig'),28+t)
    if sec=='mod': im=Z(); modular(im,take('modular'),t,TM)
    if sec=='map':
        if t<3.0: im=dim(laptop(t,take('map')),ss((3.0-t)/.25))
        elif t<48: im=dim(editor(t),min(ss((t-3.0)/.25+.02),ss((48-t)/.25)))
        else: im=Z(); rig(im,take('map'),100+t-48,TR,t); im=dim(im,ss((t-48)/.3+.02))
    cap(im,CAPS[sec],t)
    return dim(im,min(ss(t/.4),ss((d-t)/.4)))
if __name__=='__main__':
    for k,(sec,d) in enumerate(SEC):
        if len(sys.argv)>1 and sec not in sys.argv[1:]: continue
        o=f'{W_}film/v{k}_{sec}.mp4'; n=round(d*30)
        p=subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','1920x1080','-framerate','30','-i','-','-c:v','libx264','-preset','veryfast','-crf','17','-pix_fmt','yuv420p','-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709','-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p',o[:-4]+'.tmp.mp4'],stdin=subprocess.PIPE)
        for i in range(n): p.stdin.write(frame(sec,i/30,d).tobytes())
        p.stdin.close(); assert p.wait()==0; os.replace(o[:-4]+'.tmp.mp4',o); print(sec,n,flush=True)
