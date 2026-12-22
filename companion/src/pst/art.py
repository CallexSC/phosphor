"""Cell rendering from the approved FT-01B study. No terminal image protocol."""
import ctypes
import os
from itertools import groupby

from rich.text import Text
from textual.theme import Theme
from .settings import THEMES, DEMO
from . import VERSION

PALETTES = ['061417 b7d9d8 68fff1 509e9e ffc778','190f06 ffe1b4 ffb343 c58846 fff0cd','05150b caf3cc 72ff8d 56ab70 eaff99','051367 f0f3ff 76ffff 91adff ffff78','121212 dddddd ffffff a0a0a0 ffffff','000000 ffffff ffff00 ffffff 00ffff']
COLORS = {name: ["#"+color for color in row.split()] for name,row in zip(THEMES,PALETTES)}


def theme(name):
    bg,fg,bright,edge,warn = COLORS[name]
    return Theme(name="pst"+str(THEMES.index(name)), primary=bright, secondary=edge,
                 foreground=fg, background=bg, surface=bg, panel=bg, accent=bright,
                 warning=warn, error=warn, success=bright)


def motion_allowed():
    if "NO_COLOR" in os.environ or os.environ.get("TERM") == "dumb":
        return False
    if os.name == "nt":
        value = ctypes.c_int()
        return bool(ctypes.windll.user32.SystemParametersInfoW(
            0x1042, 0, ctypes.byref(value), 0) and value.value)
    return True


def drawing(t, name):
    cells = [[(" ",0)]*120 for _ in range(36)]
    def mark(x,y,s,c=1):
        assert 0<=x<=120-len(s) and 0<=y<36,(x,y,s)
        cells[y][x:x+len(s)]=[(a,c) for a in s]
    for y in range(4,32,2):
        for x in range(4,117,4):
            if x<=(t+1)*20:mark(x,y,'·',2)
    def trace(x,y,s,at,c=1):
        mark(x,y,s[:max(0,(t-at+1)*9)],c)
    def outline(x,y,w,h,at,c):
        trace(x,y,'╭'+'─'*(w-2)+'╮',at,c)
        trace(x,y+h-1,'╰'+'─'*(w-2)+'╯',at+1,c)
        for j in range(1,h-1):
            if j<=(t-at+1)*3:mark(x,y+j,'│'+' '*(w-2)+'│',c)
    if 4<=t<22:
        for x in (16,95):
            for j in range(4,31):mark(x,j,'┊',2)
        for j in (11,25):trace(5,j,'┄'*108,4,2)
    if t>=7:
        trace(20,9,'╭'+'─'*78+'╮',7,2)
        trace(18,10,'╱'+'─'*77+'╲   │',8,2)
        for j in range(11,min(24,t+5)):mark(96,j,'   │',2)
        if t>=16:
            mark(96,24,'───╯',2)
            mark(96,25,'╱',2)
            mark(76,9,'▀▀▀  ▀▀▀  ▀▀▀',3)
            mark(60,9,'╷╷╷╷╷╷',2)
            outline(96,15,4,5,16,1)
            for j in range(16,19):mark(97,j,'▐',2)
        outline(16,11,80,15,8,1)
    if t>=13: outline(18,12,76,13,13,2)
    if t>=16: outline(21,13,70,11,16,1)
    if t>=20:
        trace(16,6,'├'+'─'*34+' 98.50 mm '+'─'*34+'┤',20,2)
        mark(51,6,' 98.50 mm ',3)
        for j in range(11,26):mark(11,j,'┬' if j==11 else '┴' if j==25 else '│',2)
        mark(3,18,'34.80 mm',3)
        mark(100,17,'─── USB-C',3)
        trace(21,27,'├'+'─'*68+'┤',20,2)
        mark(43,28,'84.00 × 22.58    640 × 172',3)
        mark(4,30,'A  /  18650',2)
        mark(92,30,'31.80 mm  DEPTH',2)
    if t>=25:
        font={'8':[31,17,31,17,31],'R':[30,17,30,18,17],'E':[31,16,30,16,31],'A':[14,17,31,17,17],'D':[30,17,17,17,30],'Y':[17,10,4,4,4]}
        for k,a in enumerate('88888' if t<30 else 'READY'):
            for j,row in enumerate(font[a]):
                for bit in range(5):
                    if row&(16>>bit) and k<=t-25:mark(27+12*k+bit*2,16+j,'██')
    if t>=30:trace(33,30,'P H O S P H O R    S E R V I C E    T E R M I N A L',30)
    mark(3,34,'Any key or click  Skip introduction                       ')

    mark(3,1,"P S T   /   DRAWING  /  349-A")
    mark(87,1,("SIMULATION  " if DEMO else "PST  ")+VERSION,3)
    mark(2,2,"═"*116,2)
    mark(2,33,"─"*116,2)
    mark(99,34,name.rjust(18),3)
    result = Text(no_wrap=True,overflow="crop")
    for y,line in enumerate(cells):
        if y:
            result.append("\n")
        for color,run in groupby(line,key=lambda z:z[1]):
            result.append("".join(c for c,_ in run),style=COLORS[name][color+1])
    return result


def wavy(phase, tick):
    face, packets, label = "o   o", "", "Standby"
    if phase.startswith("backup-") and phase!="backup-verified":
        packets,label = "<   "*3,"Reading from Wavy"
    elif phase.startswith("write"):
        packets,label = "   >"*3,"Writing to Wavy"
    elif phase=="error":
        face,label = "! _ !","Stopped • see instructions below"
    elif phase=="success":
        face,label = "^ v ^","Verified"
    elif "verif" in phase or "check" in phase:
        face,label = "> . <","Checking"
    elif tick%24==23:
        face = "-   -"
    if packets:
        n = tick%4 if "<" in packets else -tick%4
        packets = packets[n:]+packets[:n]
    return Text(f"                    +---------------+\n"
                f" HOST  {packets:12} |     {face}     |  {label}\n"
                f"                    +---------------+",no_wrap=True)
