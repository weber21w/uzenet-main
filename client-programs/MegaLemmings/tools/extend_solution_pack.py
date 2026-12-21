#!/usr/bin/env python3
"""Preserve an existing UZRS solution pack and add/replace verified streams.

Pass 61 uses this when new source proofs are discovered after the original
replay corpus has been reduced to the compact on-device UZRS tail.  Additions
are explicit source-tick/action/argument triples with provenance in JSON.
"""
import argparse, json, struct
from pathlib import Path

SKILLS={
 'CLIMBER':0,'FLOATER':1,'BOMBER':2,'EXPLODER':2,'EXPLODER2':2,
 'BLOCKER':3,'BUILDER':4,'BASHER':5,'MINER':6,'DIGGER':7,
 'WALKER':8,'JUMPER':9,'RUNNER':10,'PLATFORMER':11,'BATTER':12,'CUBER':13,
}
LEFT=0x10; RIGHT=0x20; SPAWNINT=0x30; NUKE=0x31

def encode_action(action):
    if action.startswith('ASSIGN_LEFT='):
        return LEFT+SKILLS[action.split('=',1)[1]]
    if action.startswith('ASSIGN_RIGHT='):
        return RIGHT+SKILLS[action.split('=',1)[1]]
    if action.startswith('ASSIGN='):
        return SKILLS[action.split('=',1)[1]]
    if action=='SPAWNINT': return SPAWNINT
    if action=='NUKE': return NUKE
    raise ValueError(f'unsupported replay action {action!r}')

def read_existing(b,hdr,ent,single,off):
    if not off or off+16>len(b) or b[off:off+4]!=b'UZRS':
        raise ValueError('existing UZRS tail missing')
    ver,hsize,esize,_=struct.unpack_from('<BBBB',b,off+4)
    sc,desize,dataoff=struct.unpack_from('<HHI',b,off+8)
    if (ver,hsize,esize,sc,desize)!=(1,16,4,single,4):
        raise ValueError('unexpected UZRS layout')
    streams={}
    for i in range(single):
        rel,n=struct.unpack_from('<HH',b,off+16+i*4)
        if not n: continue
        st=off+dataoff+rel
        if n%4 or st+n>len(b): raise ValueError(f'bad old stream {i}')
        streams[i]=bytes(b[st:st+n])
    return streams

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('dat',type=Path)
    ap.add_argument('additions',type=Path)
    args=ap.parse_args()
    b=bytearray(args.dat.read_bytes())
    if b[:4]!=b'UZLP' or struct.unpack_from('<H',b,4)[0]!=15:
        raise SystemExit('not UZLP v15')
    hdr,ent,count=struct.unpack_from('<HHH',b,6)
    if (hdr,ent)!=(32,258) or count<2: raise SystemExit('unexpected pack layout')
    single=count-1
    oldoff=struct.unpack_from('<I',b,20)[0]
    streams=read_existing(b,hdr,ent,single,oldoff)
    old_count=len(streams)
    additions=json.loads(args.additions.read_text())
    for rec in additions:
        level=int(rec['level']); offset=int(rec['offset'])
        if not 0<=level<single: raise ValueError(f'bad level {level}')
        payload=bytearray()
        for ev in rec['source_events']:
            src=int(ev[0]); action=str(ev[1]); arg=int(ev[2])
            tick=src+offset
            if not 0<=tick<0xffff: raise ValueError(f'bad translated tick {tick}')
            payload+=struct.pack('<HBB',tick,encode_action(action),arg&0xff)
        if 'events' in rec and len(rec['source_events'])!=int(rec['events']):
            raise ValueError(f"level {level}: event count mismatch")
        payload+=struct.pack('<HBB',0xffff,0xff,0)
        streams[level]=bytes(payload)

    # Preserve the complete pack before the old UZRS tail, then regenerate the
    # directory/payload and synchronize the WATCH flag in each level timer.
    del b[oldoff:]
    for i in range(single):
        pos=hdr+i*ent+256
        timer=struct.unpack_from('<H',b,pos)[0]&0x7fff
        if i in streams: timer|=0x8000
        b[pos:pos+2]=struct.pack('<H',timer)
    newoff=len(b); dataoff=16+single*4
    directory=bytearray(single*4); payload=bytearray()
    for i in range(single):
        st=streams.get(i,b'')
        if st:
            if len(st)>0xffff: raise ValueError(f'stream too large {i}')
            rel=len(payload)
            if rel>0xffff: raise ValueError('UZRS payload exceeds v1 relative-offset range')
            directory[i*4:i*4+4]=struct.pack('<HH',rel,len(st))
            payload+=st
    b[20:24]=struct.pack('<I',newoff)
    b+=b'UZRS'+bytes([1,16,4,0])+struct.pack('<HHI',single,4,dataoff)+directory+payload
    args.dat.write_bytes(b)
    print(f'PASS: extended UZRS {old_count} -> {len(streams)} proofs; payload={len(payload)} bytes; offset={newoff}; final={len(b)}')

if __name__=='__main__': main()
