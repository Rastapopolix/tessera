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
'dev':[(.4,3.9,"HOME: four tracks at a time"),(4.0,7.9,"Then the other four"),(8.0,13.6,"Or all eight on one screen")],
'drums':[(.3,3.8,"ATLAS: a map of drum patterns"),(4.2,8.2,"Thirteen genre banks: techno..."),(8.4,12.2,"...house, with its own kick and clap"),(12.4,16.0,"...breaks, DnB, garage, dub"),(16.2,19.6,"...and afro"),(20.0,25.6,"A fourth part fills the near misses"),(26.2,31.2,"Euclid on any drum, over the groove"),(31.6,35.8,"Seven cowbells, spread over sixteen"),(36.4,39.7,"Its own note, channel and length")],
'grow':[(.3,4.9,"GROW: a melody grown like a plant"),(5.3,10.1,"Another plant, another melody"),(10.6,16.6,"CELLS: a new generation every bar"),(17.1,23.1,"Another rule, another tree")],
'chords':[(.3,5.2,"Ninths, elevenths, up to six notes"),(5.5,10.6,"Open voicings: DROP2 and DROP3"),(11.0,16.0,"Spread it out, put the root below"),(16.6,21.6,"Write a progression, chord by chord"),(21.9,26.9,"Each chord has a type of its own"),(27.4,32.3,"STEPS: transpose and invert each hit")],
'midi':[(.3,5.3,"Echoes and strums, made of notes"),(5.5,10.7,"Velocity curves, doubles, note ranges"),(10.9,16.1,"Push a track late, a channel per note"),(16.3,21.5,"Split the keys, step through patches"),(21.7,24.5,"An LFO, sent as a CC"),(24.8,30.9,"And the setup: ports, clocks, crow")],
'slow':[(.3,4.6,"STAGES: up to eight values in turn"),(4.9,9.9,"Here they set the stabs' filter"),(10.2,14.6,"A step lasts a sixteenth, or 4 bars"),(15.3,20.4,"BREATH: one slow swell over bars"),(20.8,26.6,"It lifts the pad, then lets it go")],
'entr':[(.3,5.0,"ENTRIES: who plays in A, B and C"),(5.3,9.2,"In, out, or fading in"),(9.5,13.6,"Set a piece up as a grid")],
'moves':[(.3,4.9,"MOVES draws the small cuts, by bar"),(5.2,8.6,"In a style: dub, techno, house, DnB"),(8.9,13.6,"Or cut a bar yourself")],
'land':[(.3,5.3,"MAP: the whole piece on the FM-1"),(5.9,11.5,"Scroll ahead to see who plays when"),(12.3,17.4,"LANDSCAPE: a boatman in every section"),(17.7,21.9,"He crosses as the section plays"),(22.2,25.6,"In its last bar his lantern lights"),(25.9,29.7,"The rain leaves with the old shore")],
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
CARDS=dict(c_dev=("Eight tracks","Twice Tessera Synth's four"),c_drums=("Drums","ATLAS and Euclid"),c_grow=("Living melodies","GROW and CELLS"),
 c_chords=("Chords","More types, more voicings"),c_midi=("Made for MIDI","Ten pages of effects, thirteen of setup"),c_slow=("Slow movement","STAGES and BREATH"),
 c_mod=("Out to the modular","crow, Just Friends and W/"),c_form=("The long form","ENTRIES, MOVES, MAP and LANDSCAPE"),c_map=("The Map","The same piece, in your browser"))
def ring(im,cx,cy,n,k,t,name,g):
    """a lane's Euclid: n steps round, k of them struck, the one playing lit"""
    l=np.zeros((440,440,3),np.uint8); now=(int(t/.125+1e-6)-(7 if n==12 else 0))%n; u=t/.125%1
    cv2.circle(l,(220*16,220*16),150*16,(70,57,14),2,cv2.LINE_AA,4)
    for i in range(n):
        a=2*math.pi*i/n-math.pi/2; x,y=220+150*math.cos(a),220+150*math.sin(a); hit=(i+1)*k%n<k; on=i==now
        r=(15 if hit else 5)+(7*(1-u) if on and hit else 0)
        cv2.circle(l,(int(x*16),int(y*16)),int((r+5)*16),(0,0,0),-1,cv2.LINE_AA,4)
        cv2.circle(l,(int(x*16),int(y*16)),int(r*16),(255,255,255) if on and hit else Y if hit else (150,122,30),-1,cv2.LINE_AA,4)
    i=Image.fromarray(l); q=ImageDraw.Draw(i)
    for j,(s,sc,c) in enumerate(((name,3,WARM),(f'{k} IN {n}',5,Y))): mono(q,220-text_w(s,sc)//2,180+j*36,s,sc,c)
    add_at(im,np.asarray(i),cx-220,cy-220,g)
def rings(im,t):
    if t>26: ring(im,1620,480,16,0 if t<27.2 else 2 if t<27.6 else 3 if t<28 else 5,t,'OPEN HAT',ss((t-26)/.4))
    if t>31.6: ring(im,300,480,12 if t>=37 else 16,0 if t<32.2 else 4 if t<32.7 else 7,t,'COWBELL',ss((t-31.6)/.4))
def wall(t):
    im=Z(); add(im,LOCK)
    for k in range(15):
        g=ss((t-.12-.13*k)/.3)
        if g>0:
            x,y=540+(k%5)*260,24+(k//5)*258; f=take('midi').frame(32+k+.8); im[y:y+240,x:x+240]=dim(f,g)
            cv2.rectangle(im,(x-4,y-4),(x+243,y+243),tuple(int(v*g) for v in (62,50,12)),2)
    return im
def lake(tt):
    im=Z(); f=take('form').frame(tt)[106:218]; s=cv2.resize(f,(240*6,112*6),interpolation=cv2.INTER_NEAREST)
    im[90:90+112*6,240:1680]=s; cv2.rectangle(im,(235,85),(1684,90+112*6+4),(62,50,12),2); return im
def frame(sec,t,d):
    if sec=='intro': return intro(t,d)
    if sec=='title': return still('t',title,t,d,.8)
    if sec in CARDS: return still(sec,lambda:card([(CARDS[sec][0],14,False),(CARDS[sec][1],6,True)],0),t,d)
    if sec=='end': return still('e',endc,t,d,.6,2.5)
    if sec=='rig': im=Z(); rig(im,take('rig'),t,TR)
    if sec=='dev': im=Z(); device(im,take('rig'),28+t)
    if sec in ('grow','chords','slow'): im=Z(); device(im,take(sec),t)
    if sec=='drums': im=Z(); device(im,take('drums'),t); rings(im,t)
    if sec=='midi':
        if t<24.3: im=Z(); device(im,take('midi'),t); im=dim(im,ss((24.3-t)/.25))
        else: im=dim(wall(t-24.3),ss((t-24.3)/.25+.02))
    if sec=='entr': im=Z(); device(im,take('form'),t)
    if sec=='moves': im=Z(); device(im,take('moves'),16+t)
    if sec=='land':
        if t<17.6: im=Z(); device(im,take('form'),14+t); im=dim(im,ss((17.6-t)/.25))
        else: im=dim(lake(t+14),ss((t-17.6)/.25+.02))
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
        o=f'{W_}film/v{k:02d}_{sec}.mp4'; n=round(d*30)
        p=subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','1920x1080','-framerate','30','-i','-','-c:v','libx264','-preset','veryfast','-crf','17','-pix_fmt','yuv420p','-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709','-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p',o[:-4]+'.tmp.mp4'],stdin=subprocess.PIPE)
        for i in range(n): p.stdin.write(frame(sec,i/30,d).tobytes())
        p.stdin.close(); assert p.wait()==0; os.replace(o[:-4]+'.tmp.mp4',o); print(sec,n,flush=True)
