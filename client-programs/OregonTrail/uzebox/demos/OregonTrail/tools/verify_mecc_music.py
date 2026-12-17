#!/usr/bin/env python3
"""Verify the original MECC Oregon Trail monophonic MS*.BIN music format."""
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
DISK=ROOT/'reference/disks/Oregon_Trail_Disk_1_of_2.dsk'

def fail(msg): raise SystemExit('MECC MUSIC PRECHECK FAIL: '+msg)

def parse_track(path):
    d=path.read_bytes()
    if len(d)<5: fail(f'{path.name}: too short')
    if d[0] < 1: fail(f'{path.name}: no tracks')
    off=d[2] | (d[3]<<8)
    if off>=len(d): fail(f'{path.name}: bad track offset {off}')
    out=[]; i=off; term=False
    while i<len(d):
        p=d[i]; i+=1
        if p&0x80:
            term=True; break
        if i>=len(d): fail(f'{path.name}: truncated duration')
        dur=d[i]; i+=1
        if p and not (0x11 <= p <= 0x22): fail(f'{path.name}: unexpected pitch ${p:02X}')
        if dur==0: fail(f'{path.name}: zero duration')
        out.append((p,dur))
    if not term: fail(f'{path.name}: missing high-bit terminator')
    return out

def main():
    disk=DISK.read_bytes()
    if len(disk)!=143360: fail('Disk 1 size mismatch')
    # Hidden MECC runtime is mapped raw-offset + $3400 in this disk image.
    if disk[0x4B71:0x4B74] != bytes.fromhex('ad 30 c0'): fail('first $C030 speaker toggle signature missing')
    if disk[0x4B8D:0x4B90] != bytes.fromhex('ad 30 c0'): fail('second $C030 speaker toggle signature missing')
    if disk[0x5789:0x579A] != bytes.fromhex('ad ca 8b 85 3c ad cb 8b 20 ed 7b 85 3d a0 00 b1 3c'):
        fail('$8B89 pitch/duration player signature mismatch')
    # The pitch-delay table is a chromatic descending-period table.
    table=disk[0x4BC8:0x4C48]
    if len(table)!=128: fail('speaker delay table truncated')
    for p in range(0x11,0x22):
        a,b=table[p*2:p*2+2]; c,d=table[(p+1)*2:(p+1)*2+2]
        if a+b <= c+d: fail('speaker delay table is not chromatic/monotonic')

    tracks=[]
    for i in range(18):
        root=ROOT/'reference/extracted'/('side1' if i<=4 else 'side2')
        path=root/f'MS{i}.BIN'
        if not path.exists(): fail(f'missing {path}')
        notes=parse_track(path); tracks.append(notes)
    # MS0 starts with the familiar Yankee Doodle contour C C D E C E D ...
    if [p for p,_ in tracks[0][:7]] != [0x1b,0x1b,0x1d,0x1f,0x1b,0x1f,0x1d]:
        fail('MS0 opening melody signature changed')
    pitches=sorted({p for tr in tracks for p,_ in tr if p})
    print('MECC landmark music format: PASS')
    print('  player: $8B89 pitch/duration pairs -> $7F2B Apple speaker toggle')
    print('  hardware: direct $C030 one-bit speaker, monophonic square-wave tone')
    print(f'  tracks: MS0..MS17 ({len(tracks)})')
    print(f'  pitches used: ${pitches[0]:02X}..${pitches[-1]:02X} ({len(pitches)} chromatic codes)')
    print('  MS0 opening contour matches Yankee Doodle')

if __name__=='__main__': main()
