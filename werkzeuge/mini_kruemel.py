"""Erzeugt src/mini_kruemel.h: der kleine Kruemel fuer Menue und Musikplayer (24x17, 4 Schritte).
Aufruf im Projektordner:  python werkzeuge/mini_kruemel.py"""
K=["...............KKK......",".............KKBBSK.....","......KKKKKKKBBBBBWKK...","....KKHHHBBWWBSSBBBWWK..","...KHHHBBBWWWSPSSBBWWWK.","..KHHBBBBBWWWBSPSBBBWWK.",".KBBBBBBBWWWWBBSBBLEWWWK",".KBBBBBBBWWWWBBBBBEEWWPK","KBBBBBBBBWWWWWBBBBBWWWPK","KBBBBBBBBWWWWWWBBBWWWGK.","KSBBBBBBBWWWWWWWWWWWGK..","KSSBBBBBSWWWWWWWWWWGK...",".KSSSSSSSGWWWWWWWGGK....","..KSSSSSSSGGWWWGGKK....."]
B=[["..KSSKKKKKKWWKKSSK","..KPPK....KPPK.KPK","...KK......KK...K"],["...KSSKKKKWWKKKK","...KPPK..KPPK","....KK....KK"],["...KSSSKKKKKKWWSK","...KPPK.....KPPK","....KK.......KK"],["...KSSKKKKKWWKKK","...KPPK...KPPK","....KK.....KK"]]
F=dict(K=0x2C140A,H=0xDE8C48,B=0xB8622C,S=0x863E1A,W=0xFFFAF0,G=0xD6CCC6,P=0xF09696,E=0x120A08,L=0xFFFFFF)
N=".KHBSWGPEL"
for r in K: assert len(r)==24,r
c5=lambda h:(h>>19)<<11|(h>>10&63)<<5|(h>>3&31)
z=[K+[r.ljust(24,".") for r in b] for b in B]
o="// Kleiner Kruemel fuer Menue und Musikplayer: 24x17, 4 Schritte, blickt nach rechts. Aus werkzeuge/mini_kruemel.py\n#pragma once\n#include <stdint.h>\nstatic const uint16_t MINI_FARBEN[10] = { 0, "+", ".join("0x%04X"%c5(F[k]) for k in N[1:])+" };\nstatic const uint8_t MINI_BILD[4][17][12] = {   // zwei Pixel je Byte\n"
for b in z: o+="  { "+",\n    ".join("{ "+", ".join("0x%X%X"%(N.index(r[i]),N.index(r[i+1])) for i in range(0,24,2))+" }" for r in b)+" },\n"
open("src/mini_kruemel.h", "w", newline="\n").write(o+"};\n")
