#!/usr/bin/env python3
import argparse, json, re, struct
from pathlib import Path

SKILLS={
 'CLIMBER':0,'FLOATER':1,'BOMBER':2,'EXPLODER':2,'EXPLODER2':2,
 'BLOCKER':3,'BUILDER':4,'BASHER':5,'MINER':6,'DIGGER':7,
 'WALKER':8,'JUMPER':9,'RUNNER':10,'PLATFORMER':11,'BATTER':12,'CUBER':13,
}
ASSIGN=0x00; LEFT=0x10; RIGHT=0x20; SPAWNINT=0x30; NUKE=0x31
LINE=re.compile(r'^!\s+(-?\d+)\s+\d+\s+(\S+)(?:\s+(-?\d+))?\s*$')

def parse_replay(path, offset):
    out=[]
    for raw in path.read_text(errors='replace').splitlines():
        m=LINE.match(raw)
        if not m: continue
        src=int(m.group(1)); action=m.group(2); arg=int(m.group(3) or 0)
        tick=src+offset
        if not 0 <= tick < 0xffff:
            raise ValueError(f'{path}: translated tick {tick} from {src}+{offset}')
        if action.startswith('ASSIGN_LEFT='):
            name=action.split('=',1)[1]; op=LEFT+SKILLS[name]
        elif action.startswith('ASSIGN_RIGHT='):
            name=action.split('=',1)[1]; op=RIGHT+SKILLS[name]
        elif action.startswith('ASSIGN='):
            name=action.split('=',1)[1]; op=ASSIGN+SKILLS[name]
        elif action=='SPAWNINT': op=SPAWNINT
        elif action=='NUKE': op=NUKE
        else: continue
        out.append((tick,op,arg&0xff))
    out.sort(key=lambda e:e[0])
    return out

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('dat',type=Path)
    ap.add_argument('manifest',type=Path)
    ap.add_argument('replay_root',type=Path)
    args=ap.parse_args()
    b=bytearray(args.dat.read_bytes())
    if b[:4]!=b'UZLP' or int.from_bytes(b[4:6],'little')!=15: raise SystemExit('not UZLP v15')
    hdr=int.from_bytes(b[6:8],'little'); ent=int.from_bytes(b[8:10],'little'); count=int.from_bytes(b[10:12],'little')
    if hdr!=32 or ent!=258 or count<2: raise SystemExit('unexpected pack layout')
    single=count-1
    # Remove any old UZRS tail and clear old flags/pointer.
    old=int.from_bytes(b[20:24],'little')
    if old and old<len(b): del b[old:]
    b[20:24]=b'\0\0\0\0'
    for i in range(single):
        pos=hdr+i*ent+256
        t=int.from_bytes(b[pos:pos+2],'little')&0x7fff
        b[pos:pos+2]=struct.pack('<H',t)
    manifest=json.loads(args.manifest.read_text())
    streams={}
    total_events=0
    for rec in manifest:
        level=int(rec['level'])
        if not 0 <= level < single: raise ValueError(f'bad level {level}')
        events=parse_replay(args.replay_root/rec['replay'],int(rec['offset']))
        if 'events' in rec and len(events)!=int(rec['events']):
            raise ValueError(f"level {level}: expected {rec['events']} events, parsed {len(events)}")
        payload=bytearray()
        for tick,op,arg in events: payload += struct.pack('<HBB',tick,op,arg)
        payload += struct.pack('<HBB',0xffff,0xff,0)
        streams[level]=bytes(payload); total_events+=len(events)
        pos=hdr+level*ent+256
        t=int.from_bytes(b[pos:pos+2],'little')&0x7fff
        b[pos:pos+2]=struct.pack('<H',t|0x8000)
    uzrs_off=len(b); data_off=16+single*4
    header=b'UZRS'+bytes([1,16,4,0])+struct.pack('<HHI',single,4,data_off)
    directory=bytearray(single*4); payload=bytearray()
    for i in range(single):
        st=streams.get(i,b'')
        if st:
            rel=len(payload); directory[i*4:i*4+4]=struct.pack('<HH',rel,len(st)); payload+=st
    b[20:24]=struct.pack('<I',uzrs_off)
    b += header+directory+payload
    args.dat.write_bytes(b)
    print(f'PASS: UZRS v1: {len(streams)} solutions, {total_events} events, payload={len(payload)} bytes, max={max(map(len,streams.values())) if streams else 0}, offset={uzrs_off}, final={len(b)}')

if __name__=='__main__': main()
