#!/usr/bin/env python3
"""Locate first observable replay differences without fitting replay timing.

Compare host JSONL to instrumented Lix verifier JSONL. Lix positions are
projected with floor division by 2; terrain uses conservative 2x2 occupancy.
Raw job frames are intentionally not compared: packed port animation frames
are not Lix physics phases. A projection difference is evidence, not proof
that the port's state machine is wrong.
"""
import argparse
import json
from pathlib import Path

STATES = dict(walker=1,runner=1,faller=2,floater=2,lander=2,digger=3,
              basher=4,builder=5,miner=6,blocker=7,climber=8,jumper=9,
              tumbler=9,drowner=10,burner=11,platformer=12,cuber=13,
              batter=14,ascender=15,shrugger=1,shrugger2=1,stunner=1)

def load(path, expected):
    with path.open() as f:
        header = json.loads(next(f))
        if header.get('format') != expected:
            raise ValueError(f'{path}: expected {expected}')
        rows = {}
        for line in f:
            row = json.loads(line)
            if row['tick'] in rows:
                raise ValueError(f'{path}: duplicate tick')
            rows[row['tick']] = row
    return header, rows

def compare(port, reference):
    ph, p = load(port,'megalemmings-trace-v1')
    rh, r = load(reference,'lix-trace-v1')
    # Port tick = source tick + replay offset; keep original event timing.
    shift = ph['offset'] + rh['source_origin']
    first = {}; matched = 0
    for tick, a in sorted(p.items()):
        b = r.get(tick-shift)
        if b is None: continue
        matched += 1
        def record(category, detail):
            first.setdefault(category,dict(tick=tick,source_tick=b['source_tick'],detail=detail))
        if a['terrain'] != b['terrain']:
            record('terrain_projection',dict(port=a['terrain'],reference=b['terrain']))
        if a['saved'] != b['saved']:
            record('saved',dict(port=a['saved'],reference=b['saved']))
        aa = {x['id']:x for x in a['actors']}
        bb = {x['id']:x for x in b['actors']}
        if aa.keys() != bb.keys():
            record('active_actors',dict(port=sorted(aa),reference=sorted(bb)))
        for i in sorted(aa.keys() & bb.keys()):
            x,y = aa[i],bb[i]
            for field in ('x','y','dir','state'):
                val = y[field]
                if field in ('x','y'): val //= 2
                if field == 'state': val = STATES.get(val, 'unmapped:'+val)
                if x[field] != val:
                    record('actor_'+field,dict(id=i,port=x[field],reference=val,raw_reference=y))
    return dict(matched_ticks=matched,port_offset=ph['offset'],first_differences=first)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('port',type=Path); p.add_argument('reference',type=Path)
    a = p.parse_args()
    result = compare(a.port,a.reference)
    print(json.dumps(result,indent=2))
    return 0 if result['matched_ticks'] and not result['first_differences'] else 2

if __name__ == '__main__':
    raise SystemExit(main())
