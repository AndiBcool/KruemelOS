# Zeichnet Fundstuecke, Truhe, Pult und Teller (eigene Zeichnungen) -> src/fund_bilder.h
import math, numpy as np
from pathlib import Path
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
F=[]
GO,GU=0xFFE27A,0xD08A10
def gurke(gold):
    b=B(24,24); o,u,st,gl=(0xFFE88A,0xC47C08,0xA86A06,0xFFFBE0) if gold else (0x7CC95A,0x1F6B2C,0x17552A,0xD6F5B4)
    b.rr(1.5,8,21,9,4.5,o,u,1.4,.3,.35)
    for y in (10.6,14.2): b.lin([(5,y),(19,y)],.7,st)
    for x,y in ((6,12.4),(10,11.8),(14,12.6),(18,12.0)): b.ell(x,y,.75,.75,gl,gl,0)
    b.rr(5,8.7,9,1.3,.6,gl,gl,0); b.dreh(12,12,18); b.lin([(1.6,16.6),(2.8,15.4)],1.8,0x7A5A1E if not gold else 0x9A6206)
    if gold: b.poly([(18,1),(19,4),(22,5),(19,6),(18,9),(17,6),(14,5),(17,4)],0xFFFFFF,0xFFF4B0,0)
    return b.fertig()
F.append(gurke(0))
b=B(24,24)                                                            # Loewenzahn
b.lin([(12,12),(12.6,17),(12,22.4)],1.8,0x6FC25A,0x2F7A34); b.poly([(12,22.5),(5,20),(2,15.5),(6,17),(7,15.8),(10,18.6)],0x6CC05A,0x2A7030,.7); b.poly([(12.5,22.5),(18,20),(22,16),(18,17),(17,15.6),(14,18.6)],0x5DB04C,0x256A2C,.7)
for k in range(14): w=k*math.pi/7; b.ell(12+6.2*math.cos(w),8+6.0*math.sin(w),2.1,2.1,0xFFD93A,0xF0A818,.4)
for k in range(9): w=k*math.pi/4.5+.3; b.ell(12+3.4*math.cos(w),8+3.3*math.sin(w),1.9,1.9,0xFFEE70,0xFFC828,.4)
b.ell(12,8,2.2,2.2,0xF7A81C,0xC87408,.5); F.append(b.fertig())
b=B(24,24)                                                            # Moehre
for x,y,g in ((7.5,2.2,0),(12,1,1),(16.5,2.2,0)): b.lin([(12,8.5),((12+x)/2,5),(x,y)],2.2,0x86D662 if g else 0x4FAF48,0x2F8238)
b.poly([(6,8.5),(9,6.8),(15,6.8),(18,8.5),(16.6,14),(12.8,22.6),(11.2,22.6),(7.4,14)],0xFFA63C,0xE0641A,1.3,.35,.25)
for x,y,l in ((7.6,10.6,4),(13,13,3.2),(9,16,3)): b.lin([(x,y),(x+l,y+.3)],.8,0xB84A10)
F.append(b.fertig())
b=B(24,24)                                                            # Antenne
b.poly([(5.5,22.5),(7,18.5),(17,18.5),(18.5,22.5)],0x8A94A8,0x434B5C,.8); b.lin([(12,19),(12,9)],2.6,0xE8ECF4,0x9AA3B4,kante=.5)
b.ell(12,8.5,2.7,2.7,0xFF7A66,0xC4241C,.8); b.ell(11.2,7.6,.8,.8,0xFFFFFF,0xFFFFFF,0)
for r in (6,9.6): b.bogen(12,8.8,r,205,248,1.6,0x7CC0FF); b.bogen(12,8.8,r,292,335,1.6,0x7CC0FF)
F.append(b.fertig(0x14203A))
b=B(24,24)                                                            # Kompass
b.rr(10,0.8,4,4,1.5,GO,GU,.6); b.ell(12,13,10,10,0xFFDE80,0x9A6410,1.2); b.ell(12,13,7.6,7.6,0xFFFDF2,0xD8DCE6,.8,.0,.25)
for k in range(4): w=k*math.pi/2; b.ell(12+6.2*math.cos(w),13+6.2*math.sin(w),.7,.7,0x5A6070,0x5A6070,0)
b.poly([(16.4,8.0),(10.4,11.8),(13.4,14.4)],0xF45A48,0xB81E18,0); b.poly([(7.6,18.0),(10.4,11.8),(13.4,14.4)],0x5F7FB4,0x2C4270,0); b.ell(12,13,1.1,1.1,GO,GU,0); F.append(b.fertig())
b=B(24,24)                                                            # Heuballen
b.rr(1.6,6.6,20.8,15,3,0xF2D27A,0xB07C28,1.3)
rn=np.random.RandomState(4)
for k in range(26): x,y=rn.uniform(3,19),rn.uniform(8.5,20); b.lin([(x,y),(x+rn.uniform(1.6,3.2),y+rn.uniform(-.8,.8))],.7,[0xFFE9A6,0x94641C,0xD8AC4C][k%3])
for x in (7,16): b.rr(x,6.6,1.9,15,.4,0xD0583C,0x8A2C1C,0)
for x,y in ((4,6.5),(11,6),(19,6.6)): b.lin([(x,y+1),(x-1,y-2.4)],1,0xE8C468)
F.append(b.fertig())
b=B(24,24)                                                            # Kuschelkissen
b.poly([(2,6.5),(5,7.4),(12,6),(19,7.4),(22,6.5),(21.2,10),(21.8,14),(21,18),(22,21.5),(19,20.8),(12,22.2),(5,20.8),(2,21.5),(3,18),(2.2,14),(2.8,10)],0xFFC4DC,0xD8688E,1.4)
for x,y in ((6.5,10),(17.5,10),(6.5,18.4),(17.5,18.4)): b.ell(x,y,1,1,0xFFFFFF,0xFFE4EE,0)
b.ell(10.2,13,2.4,2.3,0xF0486E,0xD83058,0); b.ell(13.8,13,2.4,2.3,0xF0486E,0xD83058,0); b.poly([(8,14),(16,14),(12,18.2)],0xDC345C,0xC02048,0); F.append(b.fertig(0x3A1424))
b=B(24,24)                                                            # Fernbedienung
b.rr(6.5,1.4,11,21.4,3,0x6E7890,0x272D3C,1.2); b.ell(12,5.2,1.9,1.9,0xFF6A58,0xC0201A,.4)
for r in range(3):
    for c in range(3): b.rr(8.2+c*2.8,8.8+r*2.7,2,1.7,.5,0xF4F6FA,0xB8C0D0,0)
b.rr(8.2,17.4,3.4,2.6,.8,0x6FD07A,0x2F8A44,0); b.rr(12.6,17.4,3.4,2.6,.8,0x6CA8F0,0x2C5CB0,0); F.append(b.fertig(0x0C0F18))
b=B(24,24)                                                            # Schluessel
def ring(d):
    d.ellipse([1.5*S,6*S,12.5*S,17*S],fill=255); d.ellipse([4.6*S,9.1*S,9.4*S,13.9*S],fill=0)
b.form(ring,GO,GU,1); b.rr(11.6,10,11,3,1,0xFFE27A,0xC88410,.7); b.rr(16,12.6,2.2,4,.5,0xE8AC2C,0xB87408,.4); b.rr(19.8,12.6,2.4,5,.5,0xE8AC2C,0xB87408,.4); b.dreh(12,12,28); F.append(b.fertig())
b=B(24,24)                                                            # Notenblatt
b.poly([(3.5,2.5),(17,1.5),(20.5,4.6),(20.5,22),(3.5,22)],0xFFFBEC,0xE2D2A6,.8,.1,.2); b.poly([(17,1.5),(17,5),(20.5,4.6)],0xD8C48C,0xB89C60,0)
for y in (6.6,8.4,10.2): b.lin([(5.4,y),(15.5,y)],.5,0xB8A67C)
b.rr(9,8.6,1.8,8.6,.3,0x2A3A78,0x2A3A78,0); b.rr(15.6,7.4,1.8,8.6,.3,0x2A3A78,0x2A3A78,0); b.poly([(9,8.6),(17.4,7.2),(17.4,10),(9,11.4)],0x3E56A8,0x2A3A78,0)
b.ell(8.4,17.6,2.5,2,0x4A66C0,0x223066,0); b.ell(15,16.4,2.5,2,0x4A66C0,0x223066,0); F.append(b.fertig())
b=B(24,24)                                                            # Funkturm
for p,q in (((12,6),(5,22)),((12,6),(19,22))): b.lin([p,q],2,0xF2F5FA,0x8C96A8)
for y,h in ((10.5,1.6),(14.6,3.2),(18.8,4.9)): b.lin([(12-h,y),(12+h,y)],1.3,0xE0503C)
for (x,y),(u,v) in (((10.4,10.6),(15,14.6)),((9,14.6),(16.8,18.8)),((7.2,18.8),(18,22))): b.lin([(x,y),(u,v)],.8,0xB4BCCB)
b.rr(3.6,21,16.8,2,.6,0x9AA3B4,0x565E70,0); b.ell(12,5,2.1,2.1,0xFF8A70,0xD02A20,.4)
for r in (5.4,):
    b.bogen(12,5,r,150,210,1.5,0x7CC0FF); b.bogen(12,5,r,330,390,1.5,0x7CC0FF)
F.append(b.fertig(0x14203A))
F.append(gurke(1))
b=B(24,24)                                                            # Stern
def st(R,r,cx=12,cy=12.6): return [(cx+(R if i%2==0 else r)*math.sin(i*math.pi/5),cy-(R if i%2==0 else r)*math.cos(i*math.pi/5)) for i in range(10)]
b.poly(st(11.2,5.2),0xFFE884,0xE08E0C,1.2)
P=st(10,4.6)
for i in range(0,10,2): b.poly([(12,12.6),P[i],P[i+1]],0xFFF3B4,0xFFC83C,0)
b.ell(9.4,9.4,1,1,0xFFFFFF,0xFFFFFF,0); F.append(b.fertig())
b=B(24,24)                                                            # Krone
b.ell(12,20.4,9.6,2.6,0xD0384A,0x7E1420,0); b.poly([(2.2,20),(1.4,7),(7,12.6),(12,3.6),(17,12.6),(22.6,7),(21.8,20)],0xFFEA8C,0xD48C10,1.2)
b.rr(2.2,17,19.6,4.6,1.4,0xFFD850,0xA86C08,.8)
for x,y in ((1.9,6.6),(12,3.4),(22.1,6.6)): b.ell(x if 2<x<22 else (2.2 if x<12 else 21.8),y,1.6,1.6,0xFFF8D0,0xF0B030,0)
b.ell(12,19.2,1.8,1.6,0xFF6A78,0xB81428,0); b.ell(6.4,19.2,1.3,1.3,0x7CC8FF,0x2060C0,0); b.ell(17.6,19.2,1.3,1.3,0x7CC8FF,0x2060C0,0); F.append(b.fertig())
# --- Moebel ---
M={}
b=B(38,40)                                                            # offene Schatztruhe
b.poly([(3,17),(3.6,8),(7,3.4),(12,1.6),(26,1.6),(31,3.4),(34.4,8),(35,17)],0xB87440,0x6E3F1E,1.3)                 # Deckel innen/aussen
b.poly([(6,17),(6.6,9.4),(9.4,6),(13,4.8),(25,4.8),(28.6,6),(31.4,9.4),(32,17)],0x3A1E0E,0x5A3116,0)
for x in (7.4,27.6): b.rr(x,2.2,3,14.8,.6,0xFFE27A,0xB87A0E,.5)
b.ell(19,18.4,14.6,6.2,0xFFE888,0xD08C12,0)                                                                      # Goldhaufen
for x,y in ((8,18),(12,14.8),(16.4,13),(21,12.8),(25.6,14.8),(30,18),(14,17.6),(19,16.6),(24,17.8),(10.4,20),(28,20.4)):
    b.ell(x,y,2.7,1.9,0xFFF6BC,0xDC9A18,.5,.2,.4)
b.poly([(12,10.4),(14.4,8.6),(16.8,10.4),(14.4,14.2)],0xFF8A94,0xB8142C,.5); b.poly([(22.6,10.8),(25,8.8),(27.4,10.8),(25,14.8)],0xA8E4FF,0x2468C8,.5)
b.ell(19.4,11.6,1.6,1.6,0xFFFFFF,0xC8D4E8,.4)
b.rr(2,20,34,18,2,0xC07A40,0x6A3A18,1.3)                                                                          # Kasten
for y in (26,32): b.lin([(3,y),(35,y)],.9,0x55300F)
for x,y,l in ((13,23,6),(24,29,5),(12,35,4),(22,34.6,5)): b.lin([(x,y),(x+l,y)],.6,0xD89860)
b.rr(2,20,34,3.2,1,0xFFE27A,0xB87A0E,.7)
for x in (5.4,28.6): b.rr(x,20,4,18,.6,0xFFE27A,0xB0720A,.8); [b.ell(x+2,y,.9,.9,0xFFF8D0,0xE0A828,0) for y in (25.6,30.4,35.4)]
b.rr(14.6,20.6,8.8,10,2,0xFFF0A8,0xC4860E,1); b.ell(19,24.8,1.5,1.5,0x3A2008,0x3A2008,0); b.poly([(18.3,25),(19.7,25),(20.3,28.8),(17.7,28.8)],0x3A2008,0x3A2008,0)
M["truhe"]=b.fertig()
b=B(38,40)                                                            # Stehpult mit Tagebuch, Feder und Kerze
b.rr(16,27,6,9,1,0xA56A38,0x5E3818,1); b.poly([(9,39),(11,35),(27,35),(29,39)],0xB87A44,0x5E3818,1)                 # Fuss
b.poly([(2.4,25),(35.6,25),(33.6,29.6),(4.4,29.6)],0xC98A50,0x70431E,1.2)                                             # Platte
b.poly([(3,10),(35,10),(36.4,25.4),(1.6,25.4)],0xC0483A,0x74201A,1.2)                                                 # Einband
b.poly([(4.4,10.2),(12,8.4),(19,11),(26,8.4),(33.6,10.2),(34.6,23.4),(26,21.8),(19,24.2),(12,21.8),(3.4,23.4)],0xCDB484,0xA88C58,0) # Seitenschnitt
b.poly([(5,9),(12,7.2),(18.8,9.8),(18.8,23),(12,20.6),(4.2,22)],0xFFFAEA,0xEAD9B0,.6,.1,.12)
b.poly([(33,9),(26,7.2),(19.2,9.8),(19.2,23),(26,20.6),(33.8,22)],0xFFFDF2,0xF0E0BA,.6,.1,.12)
b.poly([(17.4,9.4),(19,10),(20.6,9.4),(20.6,22.4),(19,23.2),(17.4,22.4)],0xD0B888,0xB89C68,0)
for k,(y,l) in enumerate(((11,9),(13.2,7.6),(15.4,8.8),(17.6,6))): b.lin([(6.8,y+.2),(6.8+l,y+.9)],.8,0x9C8460)
b.ell(27,12.6,2.6,2.3,0xE8A860,0xB06A30,0); 
for dx,dy in ((-3,-2.6),(-1,-3.8),(1.2,-3.8),(3.2,-2.6)): b.ell(27+dx,12.6+dy,.95,.95,0xD08A48,0xB06A30,0)                  # Pfote im Buch
for y,l in ((17,7),(19,5)): b.lin([(23.4,y+.6),(23.4+l,y)],.8,0x9C8460)
b.poly([(20.4,22),(23,22),(23,30.6),(21.7,28.8),(20.4,30.6)],0xF0505A,0xA81828,.4)                                    # Lesezeichen
b.poly([(36,.8),(30.2,4.6),(28.4,9.8),(29.4,11.6),(33.4,8.6),(36.4,4)],0xF6FAFF,0x9FB4DC,.9); b.lin([(35,2.4),(28.4,12.6),(27.4,15.6)],.9,0x5A6C94)
M["pult"]=b.fertig()
b=B(34,24)                                                            # Teller mit Gurke und Scheiben
b.ell(17,17.6,15.6,5,0xFFFFFF,0xA8B2C8,1); b.ell(17,16.6,12,3.3,0xE4E9F2,0xC4CCDC,0)
b.rr(3.6,7.6,19,7.6,3.8,0x8AD266,0x1F6B2C,1.3)
for x,y in ((7,11),(11,10.4),(15,11.2),(19,10.6)): b.ell(x,y,.7,.7,0xD6F5B4,0xD6F5B4,0)
b.rr(6.6,8.3,9,1.2,.6,0xD6F5B4,0xD6F5B4,0); b.rr(2.6,10,2,2.6,.8,0x9A7430,0x6A4A14,0)
for x,y in ((25.4,10.6),(22,15.4),(28.4,15.8)):
    b.ell(x,y,4,3.8,0x4FA046,0x1F6B2C,0); b.ell(x,y,3.1,2.9,0xE6F8BC,0xB4DC7E,0)
    for k in range(5): w=k*1.257; b.ell(x+1.5*math.cos(w),y+1.4*math.sin(w),.55,.55,0xFFFDE0,0xFFFDE0,0)
M["teller"]=b.fertig()
alle=[("fund%d"%i,f) for i,f in enumerate(F)]+list(M.items())
o=["// Eigene Zeichnungen fuer Kruemels Geheimraum, erzeugt von werkzeuge/fundstuecke.py. 0xF81F = durchsichtig.\n#pragma once\n#include <Arduino.h>\nstruct Kleinbild { uint8_t w, h; const uint16_t *px; };\n"]
for n,f in alle:
    p=[0xF81F if q[3]==0 else (q[0]>>3)<<11|(q[1]>>2)<<5|q[2]>>3 for q in np.array(f).reshape(-1,4).tolist()]
    o.append("static const uint16_t KB_%s[] PROGMEM = {%s};\n"%(n,",".join(map(hex,p))))
o.append("static const Kleinbild FUND_BILD[] = { %s };\n"%", ".join("{24,24,KB_fund%d}"%i for i in range(14)))
for n,f in M.items(): o.append("static const Kleinbild BILD_%s = { %d, %d, KB_%s };\n"%(n.upper(),f.width,f.height,n))
open(Path(__file__).resolve().parent.parent/"src/fund_bilder.h","w",encoding="utf-8").write("".join(o)); print(sum(f.width*f.height*2 for _,f in alle),"Byte")
