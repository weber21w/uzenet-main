"""Attribute a validated render trace using linked extents, not debug labels.

This is a performance diagnostic, not a gameplay or completion gate. Fixed
assembly regions include interrupt/video/audio work; C entries are exclusive
instruction costs, not inclusive call timings.
"""
import argparse,hashlib,json,re
from pathlib import Path
from fixed_asm import Elf

def main():
    p=argparse.ArgumentParser();p.add_argument('--artifacts',type=Path,default=Path('build/actors'));a=p.parse_args();out=a.artifacts
    rom=(out/'MK.bin').read_bytes();uze=(out/'UMK3.UZE').read_bytes();sha=hashlib.sha256(uze).hexdigest()
    assert uze[512:512+len(rom)]==rom
    check=json.loads((out/'render-checks.json').read_text());assert check['passed'] and check['uze_sha256']==sha
    trace=json.loads((out/'render-checks-profile.json').read_text())['samples']
    elf=Elf(out/'MK.elf')
    for s in elf.sections:
        if s['name']=='.text':assert elf.content(s)==rom[s['address']:s['address']+s['size']]
    guard=json.loads((out/'fixed-asm-checks.json').read_text());assert guard['passed']
    regions=[]
    for s in guard['sections']:
        start=s['addresses'][-1];regions.append((start,start+s['bytes'],'assembly:'+s['object']+s['section']))
    # Sized text symbols give complete C extents. Unsized .Loc/L0 labels
    # describe debug locations and must not become synthetic functions.
    functions=[]
    for line in (out/'MK.sym').read_text().splitlines():
        v=line.split()
        if len(v)!=4 or v[2].lower()!='t':continue
        address,size=int(v[0],16),int(v[1],16);name=v[3]
        if not size or name.startswith('.') or re.match(r'^L\d',name):continue
        functions.append((address,address+size,'function:'+name))
    totals={};cycles=0
    for sample in trace:
        address=sample['pc']*2;cost=sample['cycles'];cycles+=cost
        assert address<len(rom) and cost>0
        matches=[r for r in regions if r[0]<=address<r[1]];assert len(matches)<=1
        if not matches:matches=[r for r in functions if r[0]<=address<r[1]]
        # Aliases at the same linked extent are one region.
        if matches:label=min(matches,key=lambda r:(r[1]-r[0],r[2]))[2]
        else:label='unattributed'
        totals[label]=totals.get(label,0)+cost
    assert cycles>0 and sum(totals.values())==cycles
    rows=[dict(region=n,cycles=c,percent=100*c/cycles) for n,c in sorted(totals.items(),key=lambda v:-v[1])]
    report=dict(passed=True,uze_sha256=sha,total_profile_cycles=cycles,regions=rows,
        scope='Diagnostic attribution of the passed render trace; fixed linked assembly extents and exclusive sized C text. Unmapped instructions remain explicit. Not evidence of full gameplay parity or hardware performance.')
    (out/'render-regions-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(uze_sha256=sha,total_profile_cycles=cycles,top_regions=rows[:15]),indent=2))

if __name__=='__main__':main()
