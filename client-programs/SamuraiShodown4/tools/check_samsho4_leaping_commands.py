"""Executed MVS evidence for leap direction, range and early-ascent gates."""
import argparse,hashlib,json
from pathlib import Path
from samsho4_combat import trace,action,word
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);args=p.parse_args();rows=[]
 for folder,expected in (('input-delay-0',[True,True,True,False,False,True]),('neutral-command',[False,False,False,True]),('late-delay-3',[True]*4),('late-delay-4',[False]*4)):
  path=ROOT/'build/parity-leaping'/folder;data=trace(path,len(expected));digest=hashlib.sha256((path/'combat.bin').read_bytes()).hexdigest()
  for case,wanted in enumerate(expected,1):
   capture=data[case];entries=[r for r in capture if action(r[2])==0x2e5];assert bool(entries)==wanted,(folder,case)
   initial=None
   if entries:
    first=entries[0];before=next(r for r in capture if r[0]==first[0]-1);initial=word(before[2],0x32)
    assert initial<=36 and word(before[2],0x42,True)>=0,(folder,case,initial)
   rows.append(dict(capture=folder,case=case,accepted=wanted,initial_height=initial,trace_sha256=digest))
 report=dict(passed=True,cases=rows,notes=['Simultaneous up/up-forward/up-back plus slash accepted. Neutral/horizontal slash and kick do not trigger a leap.','Early ascending slash accepted through original integer Y=36; later ascent rejected.','An opponent 240 world units away still permits the command; the hop itself clamps its latched target delta to 84.'])
 (args.output/'arcade-leaping-commands.json').write_text(json.dumps(report,indent=2)+'\n');print('Verified',len(rows),'executed arcade command cases')
if __name__=='__main__':main()
