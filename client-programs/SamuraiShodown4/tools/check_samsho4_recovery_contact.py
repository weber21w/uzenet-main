"""Compare recovery contacts to original box masks for every arcade field."""
import argparse,hashlib,json,struct,subprocess
from pathlib import Path
import numpy as np
from build_samsho4 import ROOT,ROSTER
from samsho4_combat import action,trace,clip,long,word

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);args=p.parse_args();out=args.output.resolve();exe=out/'test-recovery-contact'
 subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_recovery_contact.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
 r=np.fromfile(ROOT/'assets/arcade-rom/222-p1.p1',dtype='<u2').byteswap().tobytes();bank=np.fromfile(ROOT/'assets/arcade-rom/222-p2.sp2',dtype='<u2').byteswap().tobytes()
 refs=json.loads((out/'recovery-reference.json').read_text());heal=json.loads((out/'healing-reference.json').read_text());cases=[];fields=0
 def masks(actor):
  offset=(2 if actor[78] else 1)*0x100000+(long(actor,126)&0xffffff)-0x200000;result=[]
  for i in range(actor[125]&7):
   kind=bank[offset+i*6];m=long(r,0x94530+kind*4)
   if m&0xc0000000==0xc0000000:m=long(r,long(r,0x952e0+word(actor,30)*4)+(m&65535))
   result.append(m)
  return result
 for identity,(name,_) in enumerate(ROSTER):
  vectors=[]
  for side,folder in enumerate(('normal','alternate')):
   data=trace(ROOT/'build/arcade-captures/recovery'/folder/name,4)
   for kind,proof in enumerate(refs[name][side]):
    rows=data[proof['case']];source=clip(rows,2,{proof['state'],0x61,0x1c}|({(0x69,0x6f)[side]} if kind==3 else set()),proof['start'])[:proof['fields']]
    vectors.append((side,kind,proof['clip'],source))
   rows=trace(ROOT/'build/arcade-captures/healing'/folder/name,1)[1];proof=heal[name][side]
   vectors.append((side,4,proof['clip'],clip(rows,2,{proof['state']},proof['start'])))
  # The separate turn comes from the original alternate forward-roll tail.
  old=trace(ROOT/'build/arcade-captures/recovery/alternate'/name,4)[3];turn=clip(old,2,{0x61},150)
  header=(out/'samsho4_combat_data.h').read_text();import re
  lookup=json.loads(re.search(r'ss4_heal_turn\[\] FLASH=(.*?);',header)[1].replace('{','[').replace('}',']'))
  vectors.append((2,5,lookup[identity],turn))
  for side,kind,animation,source in vectors:
   for port in range(2):
    for face in range(2):
     actual=json.loads(subprocess.check_output([str(exe),*map(str,(identity,port,face,animation,15 if kind==3 else 16))],text=True));normal=actual['attack_mask']&0xfffffff
     expected=[]
     for a in source:
      mm=masks(a);eligible=not(a[14]&64)
      expected.append([int(eligible and not(a[142]&2) and any(m&0x40000000 and m&normal for m in mm)),int(eligible and not(a[142]&1) and any(m&0x40000000 and m&0x00000100 for m in mm)),int(any(m&0x40000000 and m&512 for m in mm))])
     assert [f[1:] for f in actual['frames']]==expected,(name,side,kind,port,face,'ROM collision mismatch',[(i,a,e) for i,(a,e) in enumerate(zip([f[1:] for f in actual['frames']],expected)) if a!=e][:4],len(actual['frames']),len(expected))
     fields+=len(expected);cases.append(dict(fighter=name,side=side,kind=kind,port=port,face=face,fields=len(expected),normal_exposed=sum(e[0] for e in expected),projectile_exposed=sum(e[1] for e in expected),down_target_fields=sum(e[2] for e in expected)))
  print('Verified recovery contacts',name,flush=True)
 report=dict(passed=True,cases=cases,exact_rom_collision_fields=fields,rom_sha256=hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
 (out/'recovery-contact-checks.json').write_text(json.dumps(report,indent=2)+'\n');print('Verified',len(cases),'recovery streams and',fields,'ROM collision fields')
if __name__=='__main__':main()
