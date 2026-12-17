#!/usr/bin/env python3
"""Original TAS prefix followed by keyboard-only long-rest survival variants."""
import argparse,hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SCENARIOS={'starvation':(False,20),'winter':(True,48)}
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--scenario',choices=SCENARIOS,action='append');args=ap.parse_args();source=ROOT/'reference/adelikat-oregontrail.bk2';folder=ROOT/'tests/build/tas-replay';prefix=9275
 with zipfile.ZipFile(source)as z:
  lines=z.read('Input Log.txt').decode().splitlines();keys=lines[0].split('#')[1].strip('|').split('|');original=[x for x in lines if x.startswith('|')]
  for name,(bare,blocks)in SCENARIOS.items():
   if args.scenario and name not in args.scenario:continue
   start=prefix+(260 if bare else 0);finish=start+blocks*900;frames=original[:prefix]+['|'+'.'*len(keys)+'|']*(finish-prefix)
   def put(f,key,n=1):
    for i in range(f,f+n):
     a=list(frames[i]);a[1+keys.index(key)]=key[0];frames[i]=''.join(a)
   if bare:put(prefix,'5');put(prefix+2,'Return',6);put(prefix+140,'3');put(prefix+142,'Return',6)
   for i in range(blocks):
    at=start+900*i;put(at,'6');put(at+2,'Return',6);put(at+90,'9');put(at+92,'Return',6)
    for f in range(at+130,at+895,30):put(f,'Space',4)
   assert frames[:prefix]==original[:prefix];out=folder/('survival87-'+name+'.bk2');contents='\n'.join([lines[0]]+frames+['[/Input]'])+'\n'
   with zipfile.ZipFile(out,'w')as target:
    for entry in z.infolist():target.writestr(entry.filename,contents if entry.filename=='Input Log.txt'else z.read(entry.filename))
   meta=dict(scenario=name,original_movie_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),movie_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),unchanged_prefix_frames=prefix,rations='bare bones'if bare else'filling',requested_nine_day_rest_blocks=blocks,frames=finish,guest_ram_code_rng_or_core_patches=False,scope='Original boot/TAS prefix, then ration/rest choices and SPACE acknowledgments only. Movies may continue sending keys after terminal death; only the original terminal boundary is compared.')
   out.with_suffix('.json').write_text(json.dumps(meta,indent=2)+'\n');print(json.dumps(meta),flush=True)
if __name__=='__main__':main()
