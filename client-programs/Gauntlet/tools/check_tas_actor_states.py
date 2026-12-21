"""Compare supported native monsters/generators with the original TAS RAM.

This checks spatial multisets (x, y, kind, HP), not slot IDs, cooldowns,
unsupported actor families or full game-state equivalence.
"""
import argparse,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def compare(trace,ram,start_update=1):
 kinds={3,18,19,20,21,22,23,24,25,26,*range(28,46)}
 differences=[];checked=0
 for sample in trace:
  update=sample['tick']+1
  if update<start_update:continue
  reference=ram[update*2048:(update+1)*2048]
  assert len(reference)==2048,('missing reference',update)
  native=sorted((a[0],a[1],a[2],a[4]) for a in sample['actors'] if a[2] in kinds)
  original=sorted((reference[0x480+i]//4,reference[0x500+i]//4,reference[0x400+i],reference[0x580+i]) for i in range(2,128) if reference[0x400+i] in kinds)
  checked+=1
  if native!=original:
   from collections import Counter
   n,o=Counter(native),Counter(original)
   differences.append(dict(update=update,native_only=list((n-o).elements()),nes_only=list((o-n).elements())))
 return dict(passed=checked>0 and not differences,checked_updates=checked,matching_through_update=differences[0]['update']-1 if differences else trace[-1]['tick']+1 if trace else None,start_update=start_update,end_update=trace[-1]['tick']+1 if trace else None,differing_updates=len(differences),first_difference=next(iter(differences),None),differences=differences,scope='Supported monster/generator spatial multisets (tile x/y, kind, HP); not full actor RAM equivalence.')

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--start-update',type=int,default=1);p.add_argument('--out',default='build/tas/actor-comparison.json');args=p.parse_args()
 result=compare(json.loads((ROOT/'build/tas/actor-trace.json').read_text()),(ROOT/'build/tas/reference.ram').read_bytes(),args.start_update)
 result['binary_sha256']=json.loads((ROOT/'build/tas/comparison.json').read_text())['binary_sha256']
 (ROOT/args.out).write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps({k:v for k,v in result.items() if k!='differences'},indent=2))
 raise SystemExit(0 if result['passed'] else 1)
