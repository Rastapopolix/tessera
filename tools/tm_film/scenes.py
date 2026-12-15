#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the diagrams (the manual's setup picture, built up; the modular close up) and the FM-1's screen, a frame at a time. Run by make.sh."""
from draw import *
import subprocess, csv, math, json
FPS=30; W_ = os.environ.get('TM_FILM', ROOT + '/build/tm_film') + '/'
def ss(x): x=min(1,max(0,x)); return math.sin(.5*math.pi*x)**2

class Take:
    def __init__(s,n):
        s.f=np.memmap(f'{W_}film/{n}/frames.rgb',np.uint8,'r').reshape(-1,240,240,3)
        s.on={}; s.crow=[]; s.inn=[]; s.map=[]; s.mod={1:[],2:[]}
        for r in csv.reader(open(f'{W_}film/{n}/log.csv')):
            t=float(r[0])
            if r[1]=='on': s.on.setdefault(int(r[2]),[]).append(t)
            elif r[1]=='crow': s.crow.append((t,r[2]))
            elif r[1]=='in': s.inn.append((t,float(r[2])))
            elif r[1]=='map': s.map.append((t,r[2:]))
            elif r[1]=='mod': s.mod[int(r[2])].append((t,int(r[3])))
        for k in s.on: s.on[k]=sorted(set(round(t,3) for t in s.on[k]))
        s.jf=[];s.ws=[]
        import re
        for t,l in s.crow:
            for v,p,lv in re.findall(r'ii\.jf\.play_voice\((\d+),([-.\d]+),([-.\d]+)\)',l): s.jf.append((t,int(v),float(lv)))
            for v,p,lv in re.findall(r'ii\.wsyn\.play_voice\((\d+),([-.\d]+),([-.\d]+)\)',l): s.ws.append((t,int(v),float(lv)))
        s.gate=[(t,float(x)) for t,l in s.crow for x in re.findall(r'output\[2\]\.volts=([-.\d]+)',l)]
        s.run=[(t,float(x)) for t,l in s.crow for x in re.findall(r'ii\.jf\.run\(([-.\d]+)\)',l)]
        s.fm=[(t,float(x)) for t,l in s.crow for x in re.findall(r'fm_index\(([-.\d]+)\)',l)]
    def frame(s,t): return np.asarray(s.f[min(len(s.f)-1,max(0,int(t*30+1e-6)))])
def last(ev,t,d=0):
    v=d
    for a in ev:
        if a[0]>t: break
        v=a[1]
    return v
CAPC={}
def cap(im,caps,t):
    """caps: [(t0,t1,text)]: each fades in and out over 0.25 s"""
    for a,b,s in caps:
        if a<=t<b:
            g=min(ss((t-a)/.25),ss((b-t)/.25))
            if s not in CAPC: CAPC[s]=caption(s)
            r=slice(800,1080); im[r]=cv2.addWeighted(im[r],1,CAPC[s][r],g,0)
LOCK=lockup()
def add(im,L,g=1.0):
    if g<=0: return
    if g>=1: cv2.add(im,L,im)
    else: cv2.addWeighted(im,1,L,g,0,im)
def screen(im,fr,x,y,k,box=True):
    s=cv2.resize(fr,(240*k,240*k),interpolation=cv2.INTER_NEAREST); im[y:y+240*k,x:x+240*k]=s
    if box: cv2.rectangle(im,(x-5,y-5),(x+240*k+4,y+240*k+4),(62,50,12),2)
# ---- the FM-1, its screen enlarged above it: the left column of every diagram
FX,FY,FS_=100,628,.23*2*2
def _fm(im,d):
    G.fm1(im,FX*2,FY*2,.80)
    u=(FX+88)*2; d.rounded_rectangle((u-30,FY*2-15,u+30,FY*2+4),6,outline=LINE,width=4)
    return None
FM,_=layer(_fm)
SX,SY,SK=142,108,1                     # (the screen's place: twice, 480)
def fm1(im,fr,g=1.0):
    add(im,FM,g)
    s=cv2.resize(fr,(448,448),interpolation=cv2.INTER_AREA) if 0 else None
# the rig: the manual's picture, at its own scale
HX,HY,HW,HH=700,395,220,135
def _hub(im,d):
    G.hub(d,HX*2,HY*2,HW*2,HH*2,(HX+50)*2); G.psu(d,(HX+12)*2,152*2); lab(d,HX+HW/2,HY+HH+16,'POWERED HUB'); lab(d,HX+50,112,'POWER',2.5,BLUE)
def _crow(im,d): r=G.crow_panel(d,1062*2,150*2,5.1); lab(d,1075,490,'CROW'); lab(d,1010,236,'CV AND',2,DIM); lab(d,1010,256,'GATES',2,DIM); return r
def _jf(im,d): r=G.jf_panel(d,1160*2,150*2,5.1); lab(d,1250,490,'JUST FRIENDS'); return r
def _ws(im,d): r=G.wslash_panel(d,1404*2,150*2,5.1); lab(d,1417,490,'W/'); return r
def _din(im,d): G.din_cable(d,1030*2,(595-22)*2); G.keyboard(d,1290*2,540*2,280*2,125*2); lab(d,1600,578,'SYNTH',3,centre=False); lab(d,1600,610,'DIN MIDI',2,DIM,False)
def _drum(im,d): G.drum_machine(d,1290*2,700*2,280*2,135*2); lab(d,1600,742,'DRUM MACHINE',3,centre=False); lab(d,1600,774,'USB MIDI',2,DIM,False)
L_HUB,L_CROW,L_JF,L_WS,L_DIN,L_DRUM=[layer(f)[0] for f in (_hub,_crow,_jf,_ws,_din,_drum)]
U=(FX+88,FY-7)
CY=HY+HH/2; SPL=978
P_FM=Path([U,(U[0],FY-25),(632,FY-25),(632,CY),(HX-8,CY)])
P_PW=Path([(HX+50,232),(HX+50,HY-6)],BLUE,4)
OUT=(HX+HW+8,CY)
P_DIN=Path([OUT,(SPL,CY),(SPL,595),(1022,595)]); P_DIN2=Path([(1210,595),(1282,595)])
P_DRUM=Path([OUT,(SPL,CY),(SPL,767),(1282,767)])
P_CROW=Path([OUT,(SPL,CY),(SPL,439),(1054,439)])
P_CV=Path([(1054,330),(1000,330)],Y,4)
II=118
P_II=[Path([(1075,150),(1075,II),(1250,II),(1250,150)],Y,4,False),Path([(1250,II),(1417,II),(1417,150)],Y,4,False)]
DEV={'din':(3,6,8),'drum':(1,7),'crow':(2,),'jf':(5,),'ws':(4,)}
def rig_static(im,t,T):
    """T: when each part comes in"""
    g=lambda k: ss((t-T[k])/.5)
    add(im,LOCK)
    for k,L in (('hub',L_HUB),('din',L_DIN),('drum',L_DRUM),('crow',L_CROW),('jf',L_JF),('ws',L_WS)): add(im,L,g(k))
    P_PW.draw(im,ss((t-T['hub']-.4)/.6)); P_FM.draw(im,ss((t-T['hub']-.4)/.8))
    P_DIN.draw(im,ss((t-T['din'])/.6)); P_DIN2.draw(im,ss((t-T['din']-.5)/.3)); P_DRUM.draw(im,ss((t-T['drum'])/.7)); P_CROW.draw(im,ss((t-T['crow'])/.6))
    P_CV.draw(im,ss((t-T['crow']-.5)/.3))
def flow(im,path,times,t,dur,col=(255,255,255),r=6,t0=-9):
    import bisect
    i=bisect.bisect_left(times,t)
    while i<len(times) and times[i]<t+dur:
        u=1-(times[i]-t)/dur
        if times[i]-dur>=t0: dot(im,path.at(u),r,col)
        i+=1
BASE={}
def rig(im,tk,t,T,tt=None):
    tt=t if tt is None else tt       # (tt: the take's time)
    key=tuple(T.items())
    if t>max(T.values())+1.6:
        if key not in BASE: b=np.zeros_like(im); rig_static(b,1e6,T); BASE[key]=b
        im[:]=BASE[key]
    else: rig_static(im,t,T)
    off=tt-t
    if t>T['jf']:
        on=any(abs(x[0]-tt)<.25 for x in tk.jf+tk.ws)
        P_II[0].draw(im,ss((t-T['jf'])/.5),1,14,t*60)
    if t>T['ws']: P_II[1].draw(im,ss((t-T['ws'])/.5),1,14,t*60)
    for k,p in (('din',P_DIN),('drum',P_DRUM),('crow',P_CROW),('jf',P_CROW),('ws',P_CROW)):
        for ch in DEV[k]:
            flow(im,P_FM,[x-.5 for x in tk.on.get(ch,[])],tt,.5,t0=T[k]+.2+off); flow(im,p,tk.on.get(ch,[]),tt,.45,t0=T[k]+.7+off)
    if t>T['din']+.8: flow(im,P_DIN2,tk.on.get(3,[]),tt,.12)
    if t>T['crow']+.8: flow(im,P_CV,tk.on.get(2,[]),tt,.2)
    if t>T['jf']: leds(im,tk,tt,1160,150,2.55)
    if t>T['ws']: wleds(im,tk,tt,1404,150,2.55)
    fm1col(im,tk,tt,1)
def fm1col(im,tk,tt,g):
    add(im,FM,g)
    fr=tk.frame(tt)
    x,y=FX+int(262*.4)+3,FY+int(22*.4)+3; m=cv2.resize(fr,(84,84),interpolation=cv2.INTER_AREA); im[y:y+84,x:x+84]=m
    s=cv2.resize(fr,(480,480),interpolation=cv2.INTER_NEAREST); im[102:582,60:540]=s; cv2.rectangle(im,(55,97),(544,586),(70,57,14),2)
def lev(ev,v,t):
    l=0;t1=0
    for a,k,x in ev:
        if a>t: break
        if k in (v,0): l=x; t1=a
    return l,t-t1
def leds(im,tk,t,x,y,mm):
    w=14*5.08*mm; h=128.5*mm
    for k in range(6):
        l,a=lev(tk.jf,k+1,t); b=1.0 if l>0 else max(0,1-a/.8)
        if b>0.02: dot(im,(x+w*(.095+k*.162),y+h*.815),2.0*mm*.9,Y,b)
def wleds(im,tk,t,x,y,mm):
    w=2*5.08*mm; h=128.5*mm
    for k,fy in enumerate((.27,.355,.455,.865)):
        l,a=lev(tk.ws,k+1,t); b=1.0 if l>0 else max(0,1-a/.5)
        if b>0.02: dot(im,(x+w/2,y+h*fy),2.0*mm,Y,b)

# ---- the modular, close up
MM=4.75; MH=128.5*MM; MY=170
def hpw(h): return h*5.08*MM
XC,XJ,XW=1190,1340,1800
XO,XR=985,800                      # the oscillator's panel, the random one's
def _mhub(im,d):
    d.rounded_rectangle((640*2,400*2,730*2,460*2),16,outline=LINE,width=5); lab(d,685,420,'HUB',3)
def _mcrow(im,d): G.crow_panel(d,XC*2,MY*2,MM*2); lab(d,XC+hpw(1),MY+MH+18,'CROW')
def _mjf(im,d): G.jf_panel(d,XJ*2,MY*2,MM*2); lab(d,XJ+hpw(7),MY+MH+18,'JUST FRIENDS')
def _mws(im,d): G.wslash_panel(d,XW*2,MY*2,MM*2); lab(d,XW+hpw(1),MY+MH+18,'W/')
def _osc(im,d):
    x,y,w=XO*2,(MY+95)*2,120*2; h=(MH-190)*2
    d.rounded_rectangle((x,y,x+w,y+h),14,outline=LINE,width=5); G.knob(d,x+w/2,y+110,62,MM*2,.7); G.knob(d,x+w*.3,y+250,34,MM*2,-.5); G.knob(d,x+w*.72,y+250,34,MM*2,1.1)
    for jx,jy in OJ: G.jack(d,jx*2,jy*2,MM*2)
    lab(d,XO+60,MY+95+MH-190+16,'VOICE',3)
OJ=((XO+90,MY+95+230),(XO+90,MY+95+310),(XO+30,MY+95+230),(XO+30,MY+95+310))
def _rnd(im,d):
    x,y,w=XR*2,(MY+95)*2,120*2; h=(MH-190)*2
    d.rounded_rectangle((x,y,x+w,y+h),14,outline=LINE,width=5); G.knob(d,x+w/2,y+120,56,MM*2,-.9)
    r=40
    for k in range(5): d.rectangle((x+36+k*36,y+300-[30,80,16,60,44][k],x+36+k*36+26,y+300),outline=LINE,width=4)
    for jx,jy in RJ: G.jack(d,jx*2,jy*2,MM*2)
    lab(d,XR+60,MY+95+MH-190+16,'RANDOM',3)
RJ=((XR+90,MY+95+230),(XR+90,MY+95+310))
ML={k:layer(f)[0] for k,f in dict(hub=_mhub,crow=_mcrow,jf=_mjf,ws=_mws,osc=_osc,rnd=_rnd).items()}
CX=XC+hpw(1); cy_=lambda f: MY+MH*f
Q_FM=Path([U,(U[0],FY-25),(600,FY-25),(600,430),(632,430)])
Q_USB=Path([(738,430),(765,430),(765,812),(1165,812),(1165,cy_(.885)),(XC-5,cy_(.885))])
Q_O1=Path([(CX-16,cy_(.37)),(1150,cy_(.37)),(1150,OJ[0][1]),(OJ[0][0]+20,OJ[0][1])],Y,5)
Q_O2=Path([(CX-16,cy_(.49)),(1132,cy_(.49)),(1132,OJ[1][1]),(OJ[1][0]+20,OJ[1][1])],Y,5)
Q_I1=Path([(RJ[0][0]+16,RJ[0][1]),(936,RJ[0][1]),(936,215),(1130,215),(1130,cy_(.13)),(CX-18,cy_(.13))],(150,220,150),5)
Q_I2=Path([(RJ[1][0]+16,RJ[1][1]),(952,RJ[1][1]),(952,238),(1112,238),(1112,cy_(.25)),(CX-18,cy_(.25))],(150,220,150),5)
MI=128
Q_II=[Path([(CX,MY),(CX,MI),(XJ+hpw(7),MI),(XJ+hpw(7),MY)],Y,5,False),Path([(XJ+hpw(7),MI),(XW+hpw(1),MI),(XW+hpw(1),MY)],Y,5,False)]
def bar(im,x,y,v,name,g):
    l=np.zeros((60,250,3),np.uint8); i=Image.fromarray(l); d=ImageDraw.Draw(i)
    mono(d,0,0,f'{name} {v:+.1f}V',3,WARM); d.rectangle((0,34,239,43),outline=(90,74,20)); m=120+int(v/5*119); d.rectangle((min(120,m),34,max(120,m),43),fill=Y)
    add_at(im,np.asarray(i),x,y,g)
def add_at(im,L,x,y,g):
    h,w=L.shape[:2]; r=im[y:y+h,x:x+w]; im[y:y+h,x:x+w]=cv2.addWeighted(r,1,L,g,0)
def modular(im,tk,t,T):
    g=lambda k: ss((t-T[k])/.5)
    add(im,LOCK)
    for k in ('hub','crow','osc','jf','ws','rnd'): add(im,ML[k],g(k))
    Q_FM.draw(im,ss((t-T['hub'])/.5)); Q_USB.draw(im,ss((t-T['crow'])/.8))
    Q_O1.draw(im,ss((t-T['cv'])/.6)); Q_O2.draw(im,ss((t-T['cv']-.3)/.6))
    if t>T['jf']: Q_II[0].draw(im,ss((t-T['jf'])/.6),1,16,t*70)
    if t>T['ws']: Q_II[1].draw(im,ss((t-T['ws'])/.6),1,16,t*70)
    Q_I1.draw(im,ss((t-T['rnd']-.3)/.8)); Q_I2.draw(im,ss((t-T['rnd']-.6)/.8))
    usb=tk.on.get(3,[])+(tk.on.get(1,[]) if t>T['jf'] else [])+(tk.on.get(2,[]) if t>T['ws'] else [])
    usb=sorted(usb)
    flow(im,Q_FM,[x-.6 for x in usb],t,.45,t0=T['hub']+.5); flow(im,Q_USB,[x-.15 for x in usb],t,.5,t0=T['crow']+.8)
    on3=tk.on.get(3,[])
    flow(im,Q_O1,on3,t,.2,t0=T['cv']+.6); flow(im,Q_O2,on3,t,.2,t0=T['cv']+.9)
    if t>T['rnd']+1.4: flow(im,Q_I1,[x for x,_ in tk.inn],t,.4); flow(im,Q_I2,[x+.04 for x,_ in tk.inn],t,.35)
    if t>T['jf']: leds(im,tk,t,XJ,MY,MM)
    if t>T['ws']: wleds(im,tk,t,XW,MY,MM)
    if t>T['mod']:
        k=ss((t-T['mod'])/.4)*(1-ss((t-T['rnd']+.6)/.5))
        if k>0: bar(im,XJ+14,840,last(tk.run,t),'RUN',k); bar(im,1650,840,last(tk.fm,t),'FM',k); 
        # RUN's jack, empty, glows with its voltage
        v=abs(last(tk.run,t))/3*k; dot(im,(XJ+hpw(14)*.095,cy_(.65)),3.2*MM*.45,Y,min(1,.25+v) if k>0 else 0) if k>0 else None
    fm1col(im,tk,t,1)
TM=dict(hub=.2,crow=.5,osc=2.6,cv=5.4,jf=11.0,ws=22.2,mod=34.4,rnd=46.2)
TR=dict(hub=4,din=6,drum=10,crow=16,jf=20,ws=20.5)
def device(im,tk,tt):
    add(im,LOCK); screen(im,tk.frame(tt),600,120,3)
