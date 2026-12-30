#!/usr/bin/env python3
"""Extract all 12 built-in SWOS tactical position tables from swos/swos.asm."""
from pathlib import Path
import re,sys
if len(sys.argv)!=2:
    raise SystemExit("usage: build_tactics_assets.py /path/to/swos.asm")
lines=Path(sys.argv[1]).read_text(encoding="latin1").splitlines()
TACTICS=[
    ("tact_4_4_2","442"),("tact_5_4_1","541"),("tact_4_5_1","451"),
    ("tact_5_3_2","532"),("tact_3_5_2","352"),("tact_4_3_3","433"),
    ("tact_4_2_4","424"),("tact_3_4_3","343"),("tacticsSweep","SWEEP"),
    ("tact_5_2_3","523"),("tacticsAttack","ATTACK"),("tacticsDefend","DEFEND"),
]
starts=[]
for label,_ in TACTICS:
    starts.append(next(i for i,l in enumerate(lines) if l.startswith(label+" ")))

def values_between(start,end):
    out=[]
    for line in lines[start:end]:
        line=line.split(";",1)[0]
        m=re.search(r"\bdb\s+(.+)",line)
        if not m: continue
        for tok in m.group(1).split(','):
            tok=tok.strip()
            if not tok or 'dup' in tok.lower(): continue
            try: out.append(int(tok[:-1],16) if tok.lower().endswith('h') else int(tok,0))
            except ValueError: pass
    return out

tables=[]
for n,((label,name),start) in enumerate(zip(TACTICS,starts)):
    end=starts[n+1] if n+1<len(starts) else next(i for i,l in enumerate(lines[start+1:],start+1) if l.startswith("g_tacticsTable "))
    vals=values_between(start,end)
    pos=vals[9:359]
    if len(pos)!=350:
        raise SystemExit(f"{label}: expected 350 positions, got {len(pos)} from {len(vals)} bytes")
    tables.append(pos)

print("/* generated from the 12 built-in tactics in swos/swos.asm */")
print("const u8 swosTacticData[SWOS_TACTIC_COUNT*SWOS_TACTIC_BYTES] PROGMEM={")
for ti,((_,name),pos) in enumerate(zip(TACTICS,tables)):
    print(f"    /* {ti}: {name} */")
    for role in range(10):
        row=pos[role*35:(role+1)*35]
        print("    "+",".join(f"0x{x:02x}" for x in row)+",")
print("};")
