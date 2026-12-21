"""Audit full-overworld export constraints before enabling traversal."""
import json
from pathlib import Path
from collections import Counter
from room_pack import read_pack,render_pack
from export_ladx import dac

ROOT=Path(__file__).resolve().parents[1]

def groups_for(cells):
    groups=[]
    for v in sorted(cells,key=lambda v:-len(set(v))):
        c=set(v)
        if any(c<=g for g in groups):continue
        candidates=[g for g in groups if len(g|c)<=8]
        if candidates:min(candidates,key=lambda g:len(c-g)).update(c)
        else:groups.append(c)
    return groups

def main():
    rooms=[];kinds=Counter();entities=Counter()
    for room in range(256):
        p=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())
        im=render_pack(p);cells=[]
        for y in range(0,128,8):
            for x in range(0,160,8):cells.append([dac(c) for c in im.crop((x,y,x+8,y+8)).getdata()])
        es=list(zip(*[iter(p['parts']['entities'])]*3));ws=list(zip(*[iter(p['parts']['warps'])]*5))
        entities.update(t for y,x,t in es);kinds.update(w[0]&3 for w in ws)
        rooms.append(dict(room=room,palettes=len(groups_for(cells)),native_entities=sum(t in (9,11,27,197) for y,x,t in es),warps=ws))
    report=dict(rooms=rooms,max_palettes=max(r['palettes'] for r in rooms),overfull_entities=[r['room'] for r in rooms if r['native_entities']>4],warp_categories=dict(kinds),entity_types=dict(entities))
    (ROOT/'default/overworld-audit.json').write_text(json.dumps(report,indent=2))
    print(json.dumps({k:v for k,v in report.items() if k not in ('rooms','entity_types')}))

if __name__=='__main__':main()
