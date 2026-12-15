#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
"""Tessera MIDI 1.0's video: the web editor's Map tab, filmed: the real page on its mock device, the piece map given by the firmware's own (the map take's log), clicked at the take's times. Run by make.sh."""
import http.server, threading, json, csv, math, sys, os
from playwright.sync_api import sync_playwright
W = os.environ.get('TM_FILM', os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) + '/build/tm_film') + '/'; OUT=W+'film/map/shots/'; os.makedirs(OUT,exist_ok=True)
src=open(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) + '/web/editor.html',encoding='utf-8').read()
def rep(a,b):
    global src
    assert src.count(a)==1,a; src=src.replace(a,b)
# the mock device's piece: the firmware's own map (tm_film's log), as it stood at this moment of the film
rep("function mapMockPiece(lf) {","""function mapMockPiece(lf) {
  const F = globalThis.__fw;
  if (F) { const L = F.let, out = F.out; const roles = [2, 1, 3, 4, 3, 4, 2, 5];
    return { n: F.n, ms: 8000, bars: 4, planned: true, moves: true, let: L, start: F.start, en: F.en, out, roles, anchors: 128 }; }""")
rep("st.mapT0 == null ? -1 : Math.floor((Date.now() - st.mapT0) / pc.ms) % pc.n)","globalThis.__fw.now)")
rep("set(X.FORM, 2); set(X.PHRASE, 0); [0, 1, 2, 3].forEach((k) => set(X.REP1 + k, 4)); set(X.LENGTH, 3); set(X.ENTRIES, 40);\n  [3, 1, 3, 2, 3, 4, 5, 5].forEach((r, tr) => (lf[X.ROLE][tr] = r));\n  [0, 1, 3].forEach((tr) => (lf[X.CELLA + 1][tr] = 2));\n  lf[X.CELLA + 2][3] = 2;",
    "set(X.FORM, 2); set(X.PHRASE, 0); [2, 1, 1, 1].forEach((v, k) => set(X.REP1 + k, v)); set(X.LENGTH, 2); set(X.ENTRIES, 0);\n  [2, 1, 3, 4, 3, 4, 2, 5].forEach((r, tr) => (lf[X.ROLE][tr] = r));\n  [0, 1, 2].forEach((l) => lf[X.CELLA + l].fill(1));")
class Q(http.server.SimpleHTTPRequestHandler):
    def __init__(s,*a,**k): super().__init__(*a,directory=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) + '/web',**k)
    def log_message(s,*a): pass
    def do_GET(s):
        if s.path.startswith('/film.html'):
            b=src.encode(); s.send_response(200); s.send_header('Content-Type','text/html; charset=utf-8'); s.send_header('Content-Length',str(len(b))); s.end_headers(); s.wfile.write(b)
        else: super().do_GET()
srv=http.server.ThreadingHTTPServer(('127.0.0.1',8125),Q); threading.Thread(target=srv.serve_forever,daemon=True).start()
fw=[]
for r in csv.reader(open(W+'film/map/log.csv')):
    if r[1]=='map':
        n=int(r[2]); fw.append((float(r[0]),dict(n=n,now=int(r[3]),let=[ord(c.upper())-65 for c in r[4]],start=[c.islower() for c in r[4]],
            out=[int(r[5][2*i:2*i+2],16) for i in range(n)],en=[int(r[6][2*i:2*i+2],16) for i in range(n)])))
def at(t):
    v=fw[0][1]
    for a,b in fw:
        if a<=t: v=b
    return v
CSS="""header,h1,.hero,[data-t=mapHelp],#mapeditnote,.mapcur,#mapat,#p-map h2,#p-map h3,footer,.maptwrap{display:none!important}
html{overflow:hidden} #p-map{padding-top:0!important;margin-top:0!important}"""
CLICKS=[]   # (t, kind, args): the same times as tests/tm_film.c's MAP_S
def cell(t,tr,ph): CLICKS.append((t,'cell',(tr,ph)))
cell(5.0,0,2); cell(7.2,1,2); cell(9.4,6,2); cell(26.4,2,4); cell(28.0,4,4); cell(28.5,4,4); cell(30.0,3,4)
CLICKS.append((31.4,'btn','#mapundo'))
CLICKS+= [(35.2,'shape',None),(39.0,'drag',(2,88)),(42.0,'drag',(4,35)),(45.0,'btn','#mapapply')]
T0,T1=3.0,48.4; STEP=.1
with sync_playwright() as p:
    b=p.chromium.launch(executable_path=os.environ.get('CHROME') or None)
    pg=b.new_page(viewport={'width':1200,'height':475},device_scale_factor=1.6)
    pg.on('pageerror',lambda e:print('E',str(e)[:300]))
    pg.add_init_script('globalThis.__fw='+json.dumps(at(T0)))
    pg.goto('http://127.0.0.1:8125/film.html?mock=tm'); pg.click('#connect'); pg.wait_for_timeout(2500)
    pg.click('#tab-map'); pg.check('#edit-on'); pg.wait_for_timeout(2500)
    pg.add_style_tag(content=CSS); pg.wait_for_timeout(300)
    top=pg.evaluate("(()=>{const r=document.querySelector('#mapread').getBoundingClientRect();scrollTo(0,r.top+scrollY-8);return document.documentElement.scrollHeight})()")
    print('height',top); pg.wait_for_timeout(200)
    def J(x): return pg.evaluate(x)
    def target(k,a):
        if k=='cell':
            r=J("(()=>{const s=document.querySelector('#mapbox svg');const r=s.getBoundingClientRect();return [r.left,r.top,r.width,r.height]})()"); n=at(0)['n']; cw=(r[2]-134)/n
            return (r[0]+132+(a[1]+.62)*cw, r[1]+r[3]-2-(8-a[0])*18+9)
        if k=='btn': q=a
        elif k=='shape': q='#lf-129-0'
        elif k=='drag':
            return tuple(J(f"(()=>{{const c=document.querySelectorAll('#mapbox .hnd')[{a[0]}].getBoundingClientRect();return [c.left+c.width/2,c.top+c.height/2]}})()"))
        return tuple(J(f"(()=>{{const c=document.querySelector('{q}').getBoundingClientRect();return [c.left+c.width/2,c.top+c.height/2]}})()"))
    print(J("[...document.querySelectorAll('#mapgroups [id^=lf-]')].map(e=>e.id).join()"))
    pos=[]; cur=(640.,420.); start=cur; ci=0; drag=None; lastfw=None; n=0; tgt=None; tgt_for=-1; prev=T0
    t=T0
    while t<=T1+1e-6:
        if ci<len(CLICKS):
            tc,k,a=CLICKS[ci]; lead=min(.9,max(.15,tc-prev-.1)); lead0=tc-(1.6 if k=='drag' else 0)
            if t>=lead0-lead and tgt_for!=ci: tgt=target(k,a); tgt_for=ci; start=cur
            if tgt_for==ci and not drag:
                u=min(1,max(0,(t-(lead0-lead))/lead)); u=u*u*(3-2*u); cur=(start[0]+(tgt[0]-start[0])*u,start[1]+(tgt[1]-start[1])*u)
                pg.mouse.move(*cur)
            if k=='drag' and tgt_for==ci and t>=lead0-1e-6:
                if not drag:
                    pg.mouse.down(); h=64.; v0={2:55,4:100}[a[0]]; drag=(cur[1],-(a[1]-v0)/100*h)
                u=min(1,(t-lead0)/1.5); u=u*u*(3-2*u); cur=(cur[0],drag[0]+drag[1]*u); pg.mouse.move(*cur)
            if t>=tc-1e-6:
                J('globalThis.__fw='+json.dumps(at(t+.04)))
                if k in('cell','btn'): pg.mouse.down(); pg.mouse.up()
                elif k=='shape': pg.select_option('#lf-129-0','9')
                elif k=='drag': pg.mouse.up(); drag=None
                pg.wait_for_timeout(420); prev=tc; ci+=1; start=cur
        f=at(t+.02)
        if f is not lastfw:
            J('globalThis.__fw='+json.dumps(f)); J("document.querySelector('#mapread').click()"); pg.wait_for_timeout(250); lastfw=f
        pg.screenshot(path=f'{OUT}{n:04d}.jpg',type='jpeg',quality=92); pos.append((round(t,3),cur[0]*1.6,cur[1]*1.6)); n+=1
        t=round(t+STEP,3)
    print(J("document.querySelector('#mappend').textContent"),J("JSON.stringify([...document.querySelectorAll('#mapbox .cell')].map(e=>e.textContent).join(''))"))
json.dump(dict(pos=pos,clicks=[(c[0],c[1]) for c in CLICKS],t0=T0,step=STEP),open(W+'film/map/shots.json','w')); print(n,'shots')
