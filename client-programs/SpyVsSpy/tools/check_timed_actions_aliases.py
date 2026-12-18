#!/usr/bin/env python3
"""Check raw-X carry/wrap, action gates and the pending HUD-request wait.

Use the immutable combined image and unchanged comparison harness. Only this
explicit alternate input factory differs from the regular corpora.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
import check_timed_actions as harness
from rom import ROOT,Rom,source_rom,write_if_changed
from timed_actions_vectors import cases as original_cases


def vectors(rom):
    base=next(row for row in original_cases(rom,'players') if row['entry']==0x8e68)
    rows=[]
    for remaining in (0,1,2,255):
        state=bytearray(base['before'])
        state[0x525:0x529]=bytes([1,0,1,remaining])
        rows.append({**base,'name':f'script-index-ff-{remaining}','x':255,'y':0,'before':bytes(state)})
    base=next(row for row in original_cases(rom,'actions') if row['entry']==0x87c1)
    state=bytearray(base['before']);state[0x33]=0;state[0x29]=9
    rows.append({**base,'name':'item-cycle-zero-page-wrap','x':255,'before':bytes(state)})
    actions=original_cases(rom,'actions')
    for actor in (0,32):
        base=next(row for row in actions if row['entry']==0x8744)
        state=bytearray(base['before']);state[actor+0x25]=0;state[actor+0x422]=255
        rows.append({**base,'name':f'secondary-inactive-{actor}','x':actor,'before':bytes(state)})
        base=next(row for row in actions if row['entry']==0x8792)
        state=bytearray(base['before']);state[0x8b]=1;state[actor+0x26]=1;state[actor+0x422]=0
        rows.append({**base,'name':f'shared-selection-drop-pending-{actor}','x':actor,'before':bytes(state)})
    base=next(row for row in actions if row['entry']==0xdd71)
    state=bytearray(base['before']);state[7]=1
    rows.append({**base,'name':'hud-clear-pending-request','before':bytes(state),'phase':(0,0,3)})
    return rows


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    d=ROOT/'data/tests/timed-actions';manifest=d/'fixture.json'
    witness=sha256(manifest.read_bytes()).hexdigest();wrapper_hash=sha256(Path(__file__).read_bytes()).hexdigest()
    rows=vectors(Rom.read(source_rom()));payload=b''.join(row['name'].encode()+b'\0'+bytes([row['a'],row['x'],row['y'],row['carry']])+row['before'] for row in rows)
    harness.cases=lambda rom,suite:rows
    args.suite='aliases';args.limit=None;args.match=None;harness.main(args)
    assert sha256(manifest.read_bytes()).hexdigest()==witness,'Do not replace the shared image'
    assert sha256(Path(__file__).read_bytes()).hexdigest()==wrapper_hash
    report=json.loads((d/'aliases.json').read_text());assert report['passed'] and report['cases']==10
    report['sources'][str(Path(__file__).resolve())]=wrapper_hash
    report['vector_factory_sha256']=wrapper_hash;report['vector_payload_sha256']=sha256(payload).hexdigest()
    report['supplemental_scope']=__doc__
    write_if_changed(d/'aliases.json',json.dumps(report,indent=2)+'\n')
    print('PASS: index carry/wrap, action gates and pending HUD wait with the shared native image',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('emulator','kernel','packrom'):p.add_argument('--'+name,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
