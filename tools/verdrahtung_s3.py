#!/usr/bin/env python3
"""Zeichnet docs/Verdrahtung_ESP32-S3.png (pip install cairosvg)."""
import os, cairosvg
W,H=1200,900
o=[]
def t(x,y,s,size=18,anchor="middle",w="normal",fill="#222"):
    o.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans" font-size="{size}" font-weight="{w}" text-anchor="{anchor}" fill="{fill}">{s}</text>')
def r(x,y,w,h,fill,stroke="#333",rx=8,sw=2):
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>')
def ln(x1,y1,x2,y2,col,sw=6):
    o.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{col}" stroke-width="{sw}" stroke-linecap="round"/>')
def dot(x,y,col,rr=11):
    o.append(f'<circle cx="{x}" cy="{y}" r="{rr}" fill="{col}" stroke="#444" stroke-width="2"/>')
t(W/2,48,"RetroRadio · Verdrahtung ESP32-S3 SuperMini",30,w="bold")
t(W/2,80,"Blick auf die Bauteilseite (Chip, Tasten), USB-C oben · Pins nach dem Aufdruck auf der Platine",17,fill="#555")
bx,by,bw,bh=470,160,260,600
r(bx+bw/2-60,by-30,120,62,"#b8bcc4",rx=10); t(bx+bw/2,by+8,"USB-C",17,w="bold")
r(bx,by+20,bw,bh,"#2a5bb8",rx=16)
r(bx+80,by+270,100,100,"#1b1b1b",rx=4); t(bx+130,by+326,"ESP32-S3",13,fill="#ddd")
t(bx+bw/2,by+bh,"ESP32-S3 SuperMini",17,w="bold",fill="#fff")
L=["5V","GND","3V3","1","2","3","4","5","6"]; R=["TX","RX","13","12","11","10","9","8","7"]
py=[by+90+i*56 for i in range(9)]
OL,AM,GN="#1565c0","#7b1fa2","#111"
left={"5V":("Verstärker VIN",AM),"GND":("GND: OLED + Verstärker (Y-Kabel)",GN),"3V3":("OLED VCC",OL),
      "5":("Verstärker LRC",AM),"6":("Verstärker BCLK",AM)}
right={"13":("OLED SCL",OL),"12":("OLED SDA",OL),"11":("K1  ≡ Menü (unterste Taste)",OL),"10":("K2  OK",OL),
       "9":("K3  ▼",OL),"8":("K4  ▲ (oberste Taste)",OL),"7":("Verstärker DIN",AM)}
for i in range(9):
    xl,xr=bx+30,bx+bw-30
    a=left.get(L[i]); b=right.get(R[i])
    dot(xl,py[i],"#d4af37" if a else "#8a8f99"); t(xl+24,py[i]+6,L[i],18,"start","bold","#fff")
    dot(xr,py[i],"#d4af37" if b else "#8a8f99"); t(xr-24,py[i]+6,R[i],18,"end","bold","#fff")
    if a:
        txt,c=a; ln(xl,py[i],bx-30,py[i],c)
        r(50,py[i]-22,390,44,c,stroke=c,rx=22); t(245,py[i]+7,txt,17,w="bold",fill="#fff")
    else: t(bx-30,py[i]+6,"frei",15,"end",fill="#999")
    if b:
        txt,c=b; ln(xr,py[i],bx+bw+30,py[i],c)
        r(bx+bw+30,py[i]-22,390,44,c,stroke=c,rx=22); t(bx+bw+225,py[i]+7,txt,17,w="bold",fill="#fff")
    else: t(bx+bw+30,py[i]+6,"frei",15,"start",fill="#999")
ly=820
r(50,ly-28,22,22,OL,stroke=OL,rx=11); t(82,ly-10,"OLED-Modul mit 4 Tasten (Header: GND VCC SCL SDA K1 K2 K3 K4)",16,"start")
r(50,ly+6,22,22,AM,stroke=AM,rx=11); t(82,ly+24,"MAX98357A: GAIN und SD frei lassen · Lautsprecher an + / –",16,"start")
t(50,ly+60,"Gilt ab Firmware 2.0.0. Bei Boards mit anderer Leistenreihenfolge einfach nach den Nummern stecken.",15,"start",fill="#555")
svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}"><rect width="100%" height="100%" fill="#fff"/>'+"".join(o)+"</svg>"
out=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","docs","Verdrahtung_ESP32-S3.png")
cairosvg.svg2png(bytestring=svg.encode(), write_to=out, output_width=1800)
