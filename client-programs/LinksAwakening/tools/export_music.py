"""Offline ROM music-driver execution -> ordered raw GB register writes.

No music interpreter, original bytecode, or GB CPU is linked into AVR flash.
Each stream has a 32-byte GBR1 header and one count byte per source video frame,
followed by count (register low byte, value) pairs. Empty frames cost one byte.
Loops are accepted only when the complete driver state repeats.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
from gb_offline import GB

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/music'
RATE=(4194304,70224)

def call(g,pc,bank=None):
    if bank is not None:g.bank=bank
    g.push(0xFFFF);g.run(pc)
    assert g.sp==0xD000

def extract(rom,track,limit=36000):
    g=GB(rom);call(g,0x4000,0x1B)
    g.mem[0xFFBF]=0xFF;g.mem[0xFFFE]=1
    initial=[(a&255,v) for _,a,v in g.audio_writes]
    g.mem[0xD368]=track
    seen={};frames=[];loop=None
    for frame in range(limit):
        # Driver has no timer/PPU/APU-status reads. All music state is D300-D3FF;
        # include register shadow and CPU scratch registers to avoid false loops.
        state=bytes(g.mem[0xD300:0xD400])+bytes(g.mem[0xFF10:0xFF40])+bytes(g.r)+bytes([g.f])
        if state in seen:
            loop=seen[state];break
        seen[state]=frame
        g.audio_writes=[]
        call(g,0x08C6)
        writes=[(a&255,v) for _,a,v in g.audio_writes]
        if frame==0:writes=initial+writes
        assert len(writes)<256
        frames.append(writes)
    if loop is None:raise RuntimeError(f'track {track:02X}: no complete-state loop in {limit} frames')
    # Re-execute a full repeated period and verify ordered writes, not just hashes.
    for writes in frames[loop:]:
        g.audio_writes=[];call(g,0x08C6)
        assert [(a&255,v) for _,a,v in g.audio_writes]==writes
    return frames,loop,g.steps

def extract_native(rom,track,limit=2000000):
    exe=OUT/'gb_offline_native.exe'
    proc=subprocess.Popen([str(exe),str(ROOT/'assets/linksawakening.gbc'),str(track),str(limit*2)],
                          stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    g=GB(rom);call(g,0x4000,0x1B)
    g.mem[0xFFBF]=0xFF;g.mem[0xFFFE]=1
    initial=[(a&255,v) for _,a,v in g.audio_writes];g.mem[0xD368]=track
    def next_frame():
        state=proc.stdout.read(313)
        if len(state)!=313:raise RuntimeError('Native driver ended: '+proc.stderr.read().decode(errors='replace'))
        n=struct.unpack('<H',proc.stdout.read(2))[0];raw=proc.stdout.read(n)
        assert n%2==0 and len(raw)==n
        return state,[tuple(raw[i:i+2]) for i in range(0,n,2)]
    seen={};frames=[];loop=None
    try:
        for frame in range(limit):
            state,writes=next_frame()
            if frame<64:
                expected=bytes(g.mem[0xD300:0xD400])+bytes(g.mem[0xFF10:0xFF40])+bytes(g.r)+bytes([g.f])
                assert state==expected,('native state mismatch',track,frame)
                g.audio_writes=[];call(g,0x08C6)
                expected=[(a&255,v) for _,a,v in g.audio_writes]
                if frame==0:expected=initial+expected
                assert writes==expected,('native write mismatch',track,frame)
            if state in seen:
                loop=seen[state]
                assert writes==frames[loop]
                break
            seen[state]=frame;frames.append(writes)
        if loop is None:raise RuntimeError(f'No complete-state loop in {limit} frames')
        for expected in frames[loop+1:]:
            _,writes=next_frame();assert writes==expected
        return frames,loop,None
    finally:
        proc.terminate();proc.wait();proc.stdout.close();proc.stderr.close()

def shortest_audible_loop(frames,loop):
    """Remove repetitions caused by irrelevant driver counters. No guessing:
    the complete verified state-period's ordered writes must repeat exactly."""
    values=frames[loop:];prefix=[0]*len(values)
    for i in range(1,len(values)):
        j=prefix[i-1]
        while j and values[i]!=values[j]:j=prefix[j-1]
        if values[i]==values[j]:j+=1
        prefix[i]=j
    period=len(values)-prefix[-1]
    if len(values)%period:period=len(values)
    assert all(v==values[i%period] for i,v in enumerate(values))
    return frames[:loop+period]

def encode(frames,loop):
    data=bytearray();offsets=[]
    for writes in frames:
        offsets.append(32+len(data));data.append(len(writes))
        for addr,value in writes:data.extend((addr,value))
    return struct.pack('<4sIIIIII4x',b'GBR1',32+len(data),len(frames),loop,offsets[loop],*RATE)+data

def decode(data):
    magic,total,count,loop,offset,num,den=struct.unpack('<4sIIIIII4x',data[:32])
    assert magic==b'GBR1' and total==len(data) and (num,den)==RATE
    frames=[];position=32;offsets=[]
    for _ in range(count):
        offsets.append(position);n=data[position];position+=1
        frames.append([tuple(data[i:i+2]) for i in range(position,position+n*2,2)])
        position+=n*2
    assert position==len(data) and offsets[loop]==offset
    return frames,loop

def export(ids=None):
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    assert hashlib.md5(rom).hexdigest()=='07c211479386825042efb4ad31bb525f'
    names={int(v,16):name for name,v in re.findall(r'DEF\s+(MUSIC_\w+)\s+EQU\s+\$([0-9A-F]+)',
             (ROOT/'disassembly/src/constants/sfx.asm').read_text(encoding='utf-8').split('DEF MUSIC_SILENCE')[0])}
    OUT.mkdir(parents=True,exist_ok=True);records=[];errors=[]
    for track in ids if ids is not None else range(1,0x62):
        try:
            runner=extract_native if (OUT/'gb_offline_native.exe').exists() else extract
            frames,loop,steps=runner(rom,track);verified_frames=len(frames)
            frames=shortest_audible_loop(frames,loop);data=encode(frames,loop)
            assert decode(data)==(frames,loop)
            name=f'{track:02X}.GBR';(OUT/name).write_bytes(data)
            record=dict(id=track,name=names[track],file=name,bytes=len(data),frames=len(frames),
                        loop_frame=loop,loop_offset=struct.unpack_from('<I',data,16)[0],
                        writes=sum(map(len,frames)),max_writes_per_frame=max(map(len,frames)),
                        sha256=hashlib.sha256(data).hexdigest(),cpu_steps=steps,verified_driver_frames=verified_frames)
            records.append(record);print(f'{track:02X} {names[track]}: {len(data)} bytes, {len(frames)} frames, loop {loop}',flush=True)
        except Exception as exc:
            errors.append(dict(id=track,name=names[track],error=str(exc)));print(errors[-1],flush=True)
    manifest=dict(version=1,rom_sha256=hashlib.sha256(rom).hexdigest(),rate=dict(numerator=RATE[0],denominator=RATE[1]),
        scope='Standalone normal-tempo music requests 01..61, CGB, fanfares return to silence (hNextDefaultMusicTrack=FF); original driver, no live SFX/gameplay transitions.',
        tracks=records,errors=errors,total_bytes=sum(r['bytes'] for r in records),
        largest_bytes=max((r['bytes'] for r in records),default=0))
    (OUT/('manifest.json' if ids is None else 'selected.json')).write_text(json.dumps(manifest,indent=2)+'\n')
    if errors:raise RuntimeError('Incomplete music export; see manifest')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--ids',nargs='+',type=lambda x:int(x,16));a=p.parse_args();export(a.ids)
