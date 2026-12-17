#!/usr/bin/env python3
"""Input-only original movies for the outstanding river outcome branches."""
import argparse,hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SCENARIOS={
 'wet-ford':dict(prefix=5556,camps=5,choices=[(1,None)],message=6),
 'shallow-float':dict(prefix=5556,camps=17,choices=[(2,None)],message=9),
 'ferry-drowning':dict(prefix=17595,camps=38,choices=[(3,'Y')],message=13),
 'dry-ford':dict(prefix=5556,camps=7,choices=[(1,None)],message=0),
 'mud-safe':dict(prefix=7535,camps=4,choices=[(1,None)],message=1),
 'mud-stuck':dict(prefix=7535,camps=5,choices=[(1,None)],message=2),
 'shallow-rejections':dict(prefix=5556,camps=18,choices=[(2,None),(3,None),(1,None)],message=0),
 'ferry-declined':dict(prefix=5556,camps=0,choices=[(3,'N'),(2,None)],message=9),
 'ferry-break-loose':dict(prefix=17595,camps=20,choices=[(3,'Y')],message=13),
}
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--scenario',action='append',choices=SCENARIOS);args=ap.parse_args();folder=ROOT/'tests/build/tas-replay';source=ROOT/'reference/adelikat-oregontrail.bk2'
 with zipfile.ZipFile(source)as z:
  lines=z.read('Input Log.txt').decode().splitlines();keys=lines[0].split('#')[1].strip('|').split('|');original=[x for x in lines if x.startswith('|')]
  for name,spec in SCENARIOS.items():
   if args.scenario and name not in args.scenario:continue
   prefix=spec['prefix'];finish=prefix+180*spec['camps']+650*len(spec['choices'])+2400;frames=original[:prefix]+['|'+'.'*len(keys)+'|']*(finish-prefix)
   def put(f,key,duration=1):
    for i in range(f,f+duration):
     a=list(frames[i]);a[1+keys.index(key)]=key[0];frames[i]=''.join(a)
   for n in range(spec['camps']):
    at=prefix+180*n;put(at,'4'if prefix!=7535 else'3');put(at+2,'Return',6)
    for off in (35,90,140):put(at+off,'Space',5)
   start=prefix+180*spec['camps']
   for n,(method,answer)in enumerate(spec['choices']):
    at=start+650*n;put(at,str(method));put(at+2,'Return',6)
    if answer:put(at+120,answer);put(at+122,'Return',6)
    for f in range(at+180,at+620,60):put(f,'Space',5)
   for f in range(start+650*len(spec['choices']),finish-5,60):put(f,'Space',5)
   assert frames[:prefix]==original[:prefix];movie=folder/('river89-'+name+'.bk2');contents='\n'.join([lines[0]]+frames+['[/Input]'])+'\n'
   with zipfile.ZipFile(movie,'w')as target:
    for entry in z.infolist():target.writestr(entry.filename,contents if entry.filename=='Input Log.txt'else z.read(entry.filename))
   meta=dict(scenario=name,**spec,original_movie_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),movie_sha256=hashlib.sha256(movie.read_bytes()).hexdigest(),unchanged_prefix_frames=prefix,frames=finish,guest_ram_code_rng_or_core_patches=False,scope='Original boot with unchanged supplied TAS prefix; keyboard-only camp, crossing and answer choices. Requested outcome must be independently observed, not assumed from native prediction.')
   movie.with_suffix('.json').write_text(json.dumps(meta,indent=2)+'\n');print(name,finish,meta['movie_sha256'])
if __name__=='__main__':main()
