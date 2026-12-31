# Zeichnet die Bilder der Szenen (Startbild, Uhr, Wecker, Suche ...) nach src/szenen_bilder.h.
# Eigene Zeichnungen, keine fremden Vorlagen. Aufruf: python werkzeuge/szenenbilder.py
import math, numpy as np
from PIL import Image, ImageDraw
S=8
def rgb(h): return np.array([h>>16,h>>8&255,h&255],float)
class B:
    def __init__(s,w,h): s.w,s.h=w,h; s.p=np.zeros((h*S,w*S,3)); s.a=np.zeros((h*S,w*S),bool)
    def maske(s,f):
        m=Image.new("L",(s.w*S,s.h*S)); f(ImageDraw.Draw(m)); return np.array(m)>127
    def form(s,f,o,u,kante=1.0,hell=.35,dunkel=.35,nur=None):
        m=s.maske(f) if callable(f) else f
        if nur is not None: m=m&nur
        ys=np.where(m.any(1))[0]
        if not len(ys): return m
        t=np.clip((np.arange(s.h*S)-ys[0])/max(1,ys[-1]-ys[0]),0,1)[:,None,None]
        c=np.broadcast_to(rgb(o)*(1-t)+rgb(u)*t,s.p.shape).copy()
        d=int(kante*S)
        if d:
            def sch(dx,dy):
                r=np.zeros_like(m); H,W=m.shape
                r[max(0,dy):H+min(0,dy),max(0,dx):W+min(0,dx)]=m[max(0,-dy):H+min(0,-dy),max(0,-dx):W+min(0,-dx)]; return r
            l=m&~sch(d//2,d); k=m&~sch(-d//2,-d)
            c[l]=c[l]*(1-hell)+255*hell; c[k]=c[k]*(1-dunkel)
        s.p[m]=c[m]; s.a|=m; return m
    def poly(s,pt,*a,**k): return s.form(lambda d:d.polygon([(x*S,y*S) for x,y in pt],fill=255),*a,**k)
    def ell(s,cx,cy,rx,ry,*a,**k): return s.form(lambda d:d.ellipse([(cx-rx)*S,(cy-ry)*S,(cx+rx)*S,(cy+ry)*S],fill=255),*a,**k)
    def rr(s,x,y,w,h,r,*a,**k): return s.form(lambda d:d.rounded_rectangle([x*S,y*S,(x+w)*S-1,(y+h)*S-1],r*S,fill=255),*a,**k)
    def lin(s,pt,b,o,u=None,**k): 
        def f(d):
            d.line([(x*S,y*S) for x,y in pt],fill=255,width=int(b*S),joint="curve")
            for x,y in pt: d.ellipse([(x-b/2)*S,(y-b/2)*S,(x+b/2)*S,(y+b/2)*S],fill=255)
        k.setdefault("kante",0); return s.form(f,o,o if u is None else u,**k)
    def bogen(s,cx,cy,r,a,e,b,o,**k): k.setdefault("kante",0); return s.form(lambda d:d.arc([(cx-r)*S,(cy-r)*S,(cx+r)*S,(cy+r)*S],a,e,fill=255,width=int(b*S)),o,o,**k)
    def dreh(s,cx,cy,g):   # alles bisherige drehen
        for i in range(3):
            s.p[:,:,i]=np.array(Image.fromarray(s.p[:,:,i].astype("uint8")).rotate(g,center=(cx*S,cy*S),resample=0))
        s.a=np.array(Image.fromarray((s.a*255).astype("uint8")).rotate(g,center=(cx*S,cy*S)))>127
    def fertig(s,umriss=0x1C100A):
        a=s.a.reshape(s.h,S,s.w,S).mean((1,3)); c=(s.p*s.a[:,:,None]).reshape(s.h,S,s.w,S,3).sum((1,3))/np.maximum(1,s.a.reshape(s.h,S,s.w,S).sum((1,3)))[:,:,None]
        v=a>=.5; r=np.zeros((s.h,s.w,4),"uint8"); r[v,:3]=np.clip(c[v],0,255); r[v,3]=255
        if umriss is not None:
            n=np.zeros_like(v); n[1:]|=v[:-1]; n[:-1]|=v[1:]; n[:,1:]|=v[:,:-1]; n[:,:-1]|=v[:,1:]
            o=n&~v; r[o,:3]=rgb(umriss); r[o,3]=255
        return Image.fromarray(r)

M={}
b=B(66,62)                                             # SD-Karte ueber dem Schlitz
b.rr(3,46,60,14,3,0x5B6680,0x262D3E,1.3); b.rr(12,49,42,4,1.5,0x0A0D14,0x0A0D14,0)
b.poly([(17,4),(41,4),(49,12),(49,44),(17,44)],0x5A8AD8,0x23407E,1.5)
b.rr(21,18,24,20,2,0xFDFBF0,0xDCD6C0,.6)
for k in range(5): b.rr(20.5+k*4.4,6.5,2.8,7.5,.6,0xFFE27A,0xC8880E,0)
b.lin([(25,24),(41,24)],1.4,0x8A93A8); b.lin([(25,29),(37,29)],1.4,0x8A93A8)
M["sd"]=b.fertig()
b=B(66,62)                                             # GPS-Aufsatz
b.rr(4,40,58,18,4,0x5B6680,0x262D3E,1.3); b.rr(10,45,28,8,1.5,0x122036,0x1C3458,0)
for k in range(3): b.ell(45+k*5.5,49,1.6,1.6,0xD8DEEA,0x9AA3B4,0)
b.rr(17,20,32,20,3,0xF6EAD0,0xC4AE84,1.4); b.rr(22,24,22,12,1.5,0xF2C050,0xB87C14,.8); b.ell(33,30,2,2,0x5A3A08,0x5A3A08,0)
for r in (9,15): b.bogen(33,17,r,215,325,2.2,0x7CC0FF)
M["gps"]=b.fertig()
b=B(200,30)                                            # lange Gurke
b.rr(7,3,190,24,12,0x8CD868,0x1C6428,2.4,.35,.35)
for y in (10,15,20): b.lin([(18,y),(186,y)],1,0x2C7A34)
rn=np.random.RandomState(3)
for k in range(34): x=16+k*5.2; y=[7.5,12.6,17.6,22][k%4]; b.ell(x,y,1.2,1.2,0xDDF7BC,0x9AD070,0)
b.rr(18,5,150,2.2,1,0xD6F5B4,0xD6F5B4,0); b.lin([(3,13),(8,15)],4,0xB08A40,0x7A5A1E)
M["gurke"]=b.fertig()
b=B(74,72)                                             # Wecker
b.lin([(19,62),(13,69)],5,0xB87A44,0x5E3818); b.lin([(55,62),(61,69)],5,0xB87A44,0x5E3818)
b.ell(20,14,11,9,0xFFE27A,0xB87A0E,1.4); b.ell(54,14,11,9,0xFFE27A,0xB87A0E,1.4); b.rr(34,3,6,12,2,0xE8ECF4,0x8C96A8,.8)
b.ell(37,40,28,28,0xE86450,0x8A1E18,2); b.ell(37,40,22.5,22.5,0xFFFDF2,0xD9D2BC,1,0,.2)
for k in range(12): w=k*math.pi/6; b.ell(37+18.6*math.sin(w),40-18.6*math.cos(w),1.6 if k%3==0 else .9,1.6 if k%3==0 else .9,0x3A2A20,0x3A2A20,0)
# Zeiger zeichnet die Firmware (Weckzeit)
M["wecker"]=b.fertig()
def sat(an):
    b=B(30,24); o,u=(0xFFE27A,0xC8880E) if an else (0x69748E,0x3A435A); q,v=(0x6CA8F0,0x2C5CB0) if an else (0x4A5470,0x2C3449)
    b.rr(1,8,9,8,1,q,v,.6); b.rr(20,8,9,8,1,q,v,.6); b.lin([(5.5,8),(5.5,16)],.7,0xD8E8FF if an else 0x69748E); b.lin([(24.5,8),(24.5,16)],.7,0xD8E8FF if an else 0x69748E)
    b.rr(11,5,8,13,2,o,u,1); b.lin([(15,18),(15,21)],1.6,o); b.ell(15,21,3,1.6,0xFFFFFF if an else 0x808BA6,0xC8D0E0 if an else 0x59637C,0); return b.fertig()
M["satan"]=sat(1); M["sataus"]=sat(0)
b=B(58,50)                                             # Kruemels Haeuschen
b.poly([(10,24),(29,8),(48,24)],0x9A6234,0xB87A44,0); b.rr(8,22,42,26,2,0xC98A50,0x7A4A24,1.4)
for y in (29,36,42): b.lin([(9,y),(49,y)],.9,0x6A3E1C)
b.poly([(2,25),(29,3),(56,25),(52,28),(29,9.5),(6,28)],0xD8604A,0x8A2A20,1.4)
b.form(lambda d:d.pieslice([20*S,27*S,38*S,61*S],180,360,fill=255),0x3A1E0E,0x24120A,0)
b.ell(29,18.6,3.4,3.4,0xFFE88A,0xF0A828,0)
M["haus"]=b.fertig()
o=["// Erzeugt von werkzeuge/szenenbilder.py - nicht von Hand aendern.\n#pragma once\n"]
for n,f in M.items():
    p=[0xF81F if q[3]==0 else (q[0]>>3)<<11|(q[1]>>2)<<5|q[2]>>3 for q in np.array(f).reshape(-1,4).tolist()]
    o.append("static const uint16_t SZ_PX_%s[]={%s};\nstatic const Kleinbild SZ_%s={%d,%d,SZ_PX_%s};\n"%(n,",".join(map(hex,p)),n.upper(),f.width,f.height,n))
from pathlib import Path
Path(__file__).resolve().parent.parent.joinpath("src/szenen_bilder.h").write_text("".join(o),"utf-8",newline="\n")
