#!/usr/bin/env python3
"""Inspect/convert an original SWOS TEAM.xxx file.

TEAM files start with a big-endian 16-bit team count followed by 684-byte team
records (76-byte header + 16 x 38-byte PlayerFile). This tool intentionally
extracts the compact fields UzeSWOS currently needs while preserving the exact
SWOS byte/nibble encoding for tactics and player skills.
"""
from pathlib import Path
import argparse,sys
HEADER=76; PLAYER=38; TEAM=684

def cstr(b): return b.split(b'\0',1)[0].decode('latin1','replace').strip()
def parse_team(rec):
    if len(rec)!=TEAM: raise ValueError('short team record')
    players=[]
    for i in range(16):
        p=rec[HEADER+i*PLAYER:HEADER+(i+1)*PLAYER]
        players.append({
            'name':cstr(p[3:26]), 'shirt':p[2], 'position_face':p[26],
            'skills':bytes(p[28:32]), 'price':p[32]
        })
    return {'name':cstr(rec[5:22]),'tactic':rec[24], 'order':bytes(rec[60:76]),'players':players}

def main():
    ap=argparse.ArgumentParser();ap.add_argument('file');ap.add_argument('--team',type=int,default=0,help='zero-based record index');ap.add_argument('--emit-c',action='store_true')
    a=ap.parse_args();data=Path(a.file).read_bytes()
    if len(data)<2: raise SystemExit('file too short')
    count=int.from_bytes(data[:2],'big')
    if a.team<0 or a.team>=count: raise SystemExit(f'team index {a.team} outside 0..{count-1}')
    off=2+a.team*TEAM;rec=data[off:off+TEAM]
    if len(rec)!=TEAM: raise SystemExit('truncated team file')
    t=parse_team(rec)
    print(f"teams={count} selected={a.team} name={t['name']!r} tactic={t['tactic']}")
    for i,p in enumerate(t['players']):
        b=p['skills']; print(f"{i:2d} #{p['shirt']:2d} {p['name'][:20]:20s} posface={p['position_face']:02x} skills="+''.join(f'{x:02x}' for x in b))
    if a.emit_c:
        print('\n/* UzeSWOS compact cache: exact PlayerFile bytes 28..31 */')
        print('{')
        for p in t['players']: print('    {'+','.join(f'0x{x:02x}' for x in p['skills'])+'},')
        print('}')
if __name__=='__main__': main()
