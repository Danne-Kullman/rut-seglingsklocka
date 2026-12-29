#!/usr/bin/env python3
"""RUT: schematic Gotland circuit, NMEA 0183 UDP and a local web dashboard."""
import argparse
import datetime as dt
import json
import math
import os
from pathlib import Path
import signal
import socket
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

# Guessed offshore points. Not race instructions, a chart or a safe passage plan.
ROUTE = [
    ("Sandhamn start",59.267,18.960), ("Offshore",59.245,19.070),
    ("Svenska Hogarna SO",59.415,19.640), ("Towards Salvorev",58.700,19.650),
    ("Salvorev ost",58.100,19.580), ("Faro ost",57.980,19.650),
    ("Gotland nordost",57.750,19.250), ("Ostergarn ost",57.450,19.180),
    ("Gotland sydost",57.150,18.850), ("Hoburgs rev ost",56.870,18.450),
    ("Hoburgs rev syd",56.830,18.120), ("Hoburgen vast",56.980,18.000),
    ("Karls oarna vast",57.250,17.800), ("Visby hav",57.640,18.200),
    ("Towards Almagrundet",58.450,18.650), ("Almagrundet ost",59.155,19.150),
    ("Sandhamn finish",59.267,18.960),
]
RADIUS_NM = 3440.065

def distance(a, b):
    p, q = math.radians(a[0]), math.radians(b[0])
    d = math.sin((q-p)/2)**2 + math.cos(p)*math.cos(q)*math.sin(math.radians(b[1]-a[1])/2)**2
    return 2*RADIUS_NM*math.asin(min(1, math.sqrt(d)))

def bearing(a,b):
    p,q = math.radians(a[0]),math.radians(b[0])
    d = math.radians(b[1]-a[1])
    return math.degrees(math.atan2(math.sin(d)*math.cos(q),math.cos(p)*math.sin(q)-math.sin(p)*math.cos(q)*math.cos(d)))%360

LEGS = [distance(a[1:],b[1:]) for a,b in zip(ROUTE,ROUTE[1:])]
TOTAL = sum(LEGS)

def locate(travelled):
    remaining = travelled % TOTAL
    for i, length in enumerate(LEGS):
        if remaining < length or i == len(LEGS)-1:
            # Great circle interpolation, consistent with the leg lengths.
            a,b = ROUTE[i][1:],ROUTE[i+1][1:]
            f,angle = remaining/length,length/RADIUS_NM
            v=[]
            for lat,lon in (a,b):
                p,l=math.radians(lat),math.radians(lon)
                v.append((math.cos(p)*math.cos(l),math.cos(p)*math.sin(l),math.sin(p)))
            u,w=math.sin((1-f)*angle)/math.sin(angle),math.sin(f*angle)/math.sin(angle)
            x,y,z=[u*v[0][j]+w*v[1][j] for j in range(3)]
            pos=(math.degrees(math.atan2(z,math.hypot(x,y))),math.degrees(math.atan2(y,x)))
            return pos,bearing(pos,b),ROUTE[i+1][0],i
        remaining-=length

def sentence(body):
    checksum=0
    for char in body: checksum ^= ord(char)
    return f"${body}*{checksum:02X}\r\n"

def coordinate(value,latitude):
    # Integer minute units prevent formatting a rounded minute value of 60.
    units=round(abs(value)*60*10000)
    deg,minute_units=divmod(units,60*10000)
    width=2 if latitude else 3
    hemi=('N' if value>=0 else 'S') if latitude else ('E' if value>=0 else 'W')
    return f"{deg:0{width}d}{minute_units/10000:07.4f}",hemi

def sample(travelled,elapsed):
    pos,cog,target,leg=locate(travelled)
    sog=7.0+0.8*math.sin(elapsed/160)+0.3*math.sin(elapsed/27)
    # No current/leeway model: heading equals COG, STW equals SOG.
    tws=15+3*math.sin(elapsed/210)+0.7*math.sin(elapsed/17)
    twd=(110+18*math.sin(elapsed/500))%360
    twa=(twd-cog)%360
    # Apparent airflow is true airflow minus boat velocity; output wind FROM.
    ar=math.radians(twa)
    forward=tws*math.cos(ar)+sog
    starboard=tws*math.sin(ar)
    awa=math.degrees(math.atan2(starboard,forward))%360
    aws=math.hypot(forward,starboard)
    return dict(lat=pos[0],lon=pos[1],cog=cog,sog=sog,tws=tws,twd=twd,twa=twa,
                aws=aws,awa=awa,depth=55+20*math.sin(elapsed/300),target=target,
                leg=leg,progress=travelled%TOTAL/ TOTAL*100,lap=int(travelled/TOTAL)+1)

def nmea(s,now=None):
    now=now or dt.datetime.now(dt.timezone.utc)
    t=now.strftime('%H%M%S')+f'.{now.microsecond//10000:02d}'
    la,ns=coordinate(s['lat'],True);lo,ew=coordinate(s['lon'],False)
    bodies=[
        f"GPRMC,{t},A,{la},{ns},{lo},{ew},{s['sog']:.2f},{s['cog']:.2f},{now:%d%m%y},,,A",
        f"GPGGA,{t},{la},{ns},{lo},{ew},1,12,0.9,0.0,M,0.0,M,,",
        f"GPVTG,{s['cog']:.2f},T,,M,{s['sog']:.2f},N,{s['sog']*1.852:.2f},K,A",
        f"IIHDT,{s['cog']:.2f},T",
        f"IIVHW,{s['cog']:.2f},T,,M,{s['sog']:.2f},N,{s['sog']*1.852:.2f},K",
        f"IIMWV,{s['awa']:.2f},R,{s['aws']:.2f},N,A",
        f"IIMWV,{s['twa']:.2f},T,{s['tws']:.2f},N,A",
        f"IIMWD,{s['twd']:.2f},T,,M,{s['tws']:.2f},N,{s['tws']*1852/3600:.2f},M",
        f"IIDPT,{s['depth']:.2f},0.0", "IIMTW,15.0,C",
    ]
    return [sentence(x) for x in bodies]


import glob, tty, termios, sys, select

def energy(t):
    pv=round(135+90*math.sin(t/20))
    amps=round(pv*0.94/13.2,1)
    net=amps-12
    v=round(1300+net*2)
    soc=round(820+10*math.cos(t/60))
    solar=3|(v<<16)|(round(amps*10)<<32)|((80+int(t/300))<<48)|(pv<<64)|(511<<80)
    bmv=65535|(v<<16)|(3<<64)|((round(net*1000)&0x3fffff)<<66)|((1000-soc)<<88)|(soc<<108)
    return [sentence("PRUTV,%d,%s"%(kind,x.to_bytes(n,'little').hex())) for kind,x,n in [(2,bmv,15),(1,solar,12)]]

def main():
    parser=argparse.ArgumentParser(description="RUT USB simulator for macOS")
    parser.add_argument("port", nargs="?")
    parser.add_argument("--preview",action="store_true")
    parser.add_argument("--victron",action="store_true",help="Simulate BMV and MPPT via USB")
    args=parser.parse_args()
    if args.preview:
        sys.stdout.write("".join(nmea(sample(0,0))+(energy(0) if args.victron else [])))
        return
    ports=sorted(glob.glob("/dev/cu.usbmodem*"))
    if not args.port and len(ports)!=1:
        sys.exit("Select a port using python3 rut_usb.py /dev/cu.usbmodem...  Found "+str(ports))
    port=args.port or ports[0]
    fd=os.open(port,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
    try:
        tty.setraw(fd)
        attr=termios.tcgetattr(fd)
        attr[4]=attr[5]=termios.B115200
        termios.tcsetattr(fd,termios.TCSANOW,attr)
        print("SIMULATION",port,"115200. Stop with Ctrl+C.",flush=True)
        start=time.monotonic()
        distance_nm=0
        while True:
            state=sample(distance_nm,time.monotonic()-start)
            lines=nmea(state)+(energy(time.monotonic()-start) if args.victron else [])
            for line in lines:
                data=line.encode("ascii")
                while data:
                    if not select.select([],[fd],[],2)[1]: raise TimeoutError("USB timed out")
                    data=data[os.write(fd,data):]
                until=time.monotonic()+1/len(lines)
                while time.monotonic()<until:
                    if select.select([fd],[],[],max(0,until-time.monotonic()))[0]:
                        reply=os.read(fd,4096)
                        if not reply: raise OSError("USB disconnected")
                        print(reply.decode(errors="replace"),end="",flush=True)
            distance_nm+=state["sog"]/3600
    finally:
        os.close(fd)

if __name__=="__main__":
    try: main()
    except KeyboardInterrupt: print("Stopped")
    except OSError as e: sys.exit(str(e))
