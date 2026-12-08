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
    ("Sandhamn start",59.267,18.960), ("Ut mot havet",59.245,19.070),
    ("Svenska Hogarna SO",59.415,19.640), ("Mot Salvorev",58.700,19.650),
    ("Salvorev ost",58.100,19.580), ("Faro ost",57.980,19.650),
    ("Gotland nordost",57.750,19.250), ("Ostergarn ost",57.450,19.180),
    ("Gotland sydost",57.150,18.850), ("Hoburgs rev ost",56.870,18.450),
    ("Hoburgs rev syd",56.830,18.120), ("Hoburgen vast",56.980,18.000),
    ("Karls oarna vast",57.250,17.800), ("Visby hav",57.640,18.200),
    ("Mot Almagrundet",58.450,18.650), ("Almagrundet ost",59.155,19.150),
    ("Sandhamn mal",59.267,18.960),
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

HTML='''<!doctype html><html lang="sv"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>RUT · Gotland runt</title><style>
*{box-sizing:border-box}body{margin:0;background:#081923;color:#e7f1ee;font:16px system-ui}main{max-width:1080px;margin:auto;padding:28px}h1{font-size:32px;margin:4px 0}p{color:#a9bfc4;line-height:1.5}.layout{display:grid;grid-template-columns:1.6fr 1fr;gap:24px}svg{background:#102e3b;border-radius:18px;width:100%;max-height:78vh}.stats{display:grid;grid-template-columns:1fr 1fr;gap:12px}.card{padding:18px;background:#15303a;border-radius:12px}.card small{color:#aac2c5;display:block}.card b{font-size:26px;display:block;margin-top:7px}.wide{grid-column:span 2}a{color:#61dec1}text{fill:#c8d9d5;font-size:14px}.land{fill:#335954;stroke:#6a8e7e;stroke-width:1.5}@media(max-width:700px){.layout{grid-template-columns:1fr}main{padding:16px}}
</style><main><p>RUT / INSTRUMENTTEST</p><h1>En tur runt Gotland</h1><p>Schematisk testbana · simulerade värden · inte för navigation</p><div class="layout"><svg viewBox="0 0 620 760" id="map" aria-label="Schematisk karta med båt och testbana">
<g id="land"></g><polyline id="route" fill="none" stroke="#69d8bc" stroke-width="2" stroke-dasharray="5 6"/><g id="labels"></g><g id="boat"><path d="M0,-15 L9,11 L0,6 L-9,11 Z" fill="#fff1b4" stroke="#081923" stroke-width="2"/></g></svg><section><div class="stats" id="stats"></div><p id="connection">Ansluter …</p><p><a id="sk" href="#">Öppna Signal K</a></p><p>Position och väder uppdateras varje sekund. Banan upprepas, och senaste läget sparas automatiskt.</p></section></div></main><script>
const $=s=>document.querySelector(s),pt=(lat,lon)=>[80+(lon-17.4)*200,40+(59.6-lat)*245];
function poly(coords){return coords.map(p=>pt(...p).join(',')).join(' ')}
const gotland=[[57.93,18.82],[57.85,19.02],[57.72,18.94],[57.57,18.78],[57.42,18.93],[57.27,18.70],[57.10,18.40],[56.92,18.15],[57.12,18.20],[57.30,18.10],[57.48,18.12],[57.65,18.30],[57.78,18.42],[57.90,18.65]];
const faro=[[58.00,19.12],[57.97,19.34],[57.86,19.24],[57.88,19.03]];
$('#land').innerHTML=[gotland,faro].map(c=>`<polygon class="land" points="${poly(c)}"/>`).join('');
$('#sk').href=`http://${location.hostname}:3000`;
function label(text,lat,lon){let [x,y]=pt(lat,lon);return `<text x="${x+8}" y="${y-8}">${text}</text>`}
$('#labels').innerHTML=label('GOTLAND',57.50,18.30)+label('Fårö',58.02,19.02)+label('Sandhamn',59.267,18.96)+label('Visby',57.64,18.20)+label('Hoburgen',56.91,18.10);
function card(name,value,wide=false){return `<div class="card ${wide?'wide':''}"><small>${name}</small><b>${value}</b></div>`}
async function update(){try{const r=await fetch('/api',{cache:'no-store'});if(!r.ok)throw Error(r.status);const s=await r.json();if(!s.route){setTimeout(update,1000);return}$('#route').setAttribute('points',poly(s.route.map(p=>p.slice(1))));let [x,y]=pt(s.lat,s.lon);$('#boat').setAttribute('transform',`translate(${x} ${y}) rotate(${s.cog})`);$('#stats').innerHTML=card('Fart',s.sog.toFixed(1)+' kn')+card('Kurs',s.cog.toFixed(0)+'°')+card('Sann vind',s.tws.toFixed(1)+' kn')+card('Vind från',s.twd.toFixed(0)+'°')+card('Skenbar vind',s.aws.toFixed(1)+' kn')+card('Vindvinkel, skenbar',((s.awa+180)%360-180).toFixed(0)+'°')+card('Nästa punkt',s.target,true)+card('Varv '+s.lap,s.progress.toFixed(1)+' %')+card('Tidsfaktor',s.time_scale+'×');$('#connection').textContent=`Uppdaterad ${new Date().toLocaleTimeString('sv-SE')} · ${s.lat.toFixed(5)} N, ${s.lon.toFixed(5)} E`;}catch(e){$('#connection').textContent='Ingen kontakt med simulatorn – försöker igen.'}setTimeout(update,1000)}update();
</script></html>'''

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--time-scale',type=float,default=float(os.getenv('TIME_SCALE','120')))
    p.add_argument('--udp-host',default='127.0.0.1');p.add_argument('--udp-port',type=int,default=10111)
    p.add_argument('--web-port',type=int,default=8088)
    p.add_argument('--state',type=Path,default=Path('/var/lib/signalk-simulator/gotland-state.json'))
    p.add_argument('--preview',action='store_true',help='Print one NMEA sample without networking')
    args=p.parse_args()
    if not math.isfinite(args.time_scale) or not 0<args.time_scale<=10000:p.error('time-scale must be >0 and <=10000')
    if args.preview:
        print(''.join(nmea(sample(0,0))),end='');return
    travelled=elapsed=0.0
    try:
        data=json.loads(args.state.read_text());travelled=float(data['nm']);elapsed=float(data['elapsed'])
        if not all(math.isfinite(x) and x>=0 for x in (travelled,elapsed)):raise ValueError('Invalid state')
    except FileNotFoundError:pass
    except (ValueError,KeyError,TypeError) as e:print(f'State ignored: {e}',flush=True);travelled=elapsed=0.0
    snapshot={}
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path=='/api':body=json.dumps(snapshot).encode();mime='application/json'
            elif self.path in ('/','/index.html'):body=HTML.encode();mime='text/html; charset=utf-8'
            else:self.send_error(404);return
            self.send_response(200);self.send_header('Content-Type',mime);self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
        def log_message(self,*args):pass
    web=ThreadingHTTPServer(('0.0.0.0',args.web_port),Handler)
    threading.Thread(target=web.serve_forever,daemon=True).start()
    stop=threading.Event()
    for sig in (signal.SIGTERM,signal.SIGINT):signal.signal(sig,lambda *_:stop.set())
    def save():
        args.state.parent.mkdir(parents=True,exist_ok=True)
        tmp=args.state.with_suffix('.tmp');tmp.write_text(json.dumps(dict(nm=travelled,elapsed=elapsed)));tmp.replace(args.state)
    sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
    print(f'Gotland test route {TOTAL:.1f} NM; time-scale {args.time_scale:g}; UDP {args.udp_host}:{args.udp_port}; map :{args.web_port}',flush=True)
    last=time.monotonic();saved=last;logged=last-30
    try:
        while not stop.is_set():
            now=time.monotonic();delta=min(now-last,5)*args.time_scale;last=now
            old=sample(travelled,elapsed);travelled+=old['sog']*delta/3600;elapsed+=delta
            s=sample(travelled,elapsed)
            for msg in nmea(s):sock.sendto(msg.encode('ascii'),(args.udp_host,args.udp_port))
            snapshot={**s,'route':ROUTE,'time_scale':args.time_scale,'route_nm':TOTAL}
            if now-saved>=15:save();saved=now
            if now-logged>=30:print(f"Lap {s['lap']} {s['progress']:.1f}% | {s['lat']:.5f},{s['lon']:.5f} | {s['sog']:.1f} kn | toward {s['target']}",flush=True);logged=now
            stop.wait(max(0,1-(time.monotonic()-now)))
    finally:save();sock.close();web.shutdown();web.server_close()

if __name__=='__main__':main()
