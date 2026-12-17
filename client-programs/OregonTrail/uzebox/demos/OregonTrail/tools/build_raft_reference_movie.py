#!/usr/bin/env python3
"""Keep the TAS prefix, then choose FLOAT and acknowledge loss/instruction pages."""
import argparse,hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--stationary',action='store_true');ap.add_argument('--landing',action='store_true');args=ap.parse_args();args.stationary|=args.landing
 source=ROOT/'reference/adelikat-oregontrail.bk2';out=ROOT/('tests/build/tas-replay/raft_landing.bk2' if args.landing else 'tests/build/tas-replay/raft_stationary.bk2' if args.stationary else 'tests/build/tas-replay/raft_branch.bk2')
 with zipfile.ZipFile(source) as z:
  lines=z.read('Input Log.txt').decode().splitlines();keys=lines[0].split('#')[1].strip('|').split('|')
  original=[x for x in lines if x.startswith('|')];prefix=28693
  frames=original[:prefix]+['|'+'.'*len(keys)+'|']*(40000-prefix)
  def put(f,key,duration=1):
   for i in range(f,f+duration):
    a=list(frames[i]);a[1+keys.index(key)]=key[0];frames[i]=''.join(a)
  put(prefix,'1');put(prefix+1,'Return',6)
  for f in range(28720,len(frames)-5,60):put(f,'Space',5)
  if args.stationary:put(29435,'Down',10)
  if args.landing:put(34696,'Down',5);frames=frames[:35000]
  assert frames[:prefix]==original[:prefix]
  contents='\n'.join([lines[0]]+frames+['[/Input]'])+'\n'
  with zipfile.ZipFile(out,'w') as target:
   for e in z.infolist():target.writestr(e,contents if e.filename=='Input Log.txt' else z.read(e.filename))
  metadata={'original_movie_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
   'variant_sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'unchanged_prefix_frames':prefix,
   'scenario':('FLOAT, cancel initial drift and steer DOWN after205 for a normal landing' if args.landing else 'FLOAT, cancel initial drift then no steering' if args.stationary else 'FLOAT, no directions')+'; periodic Space acknowledges original dialogs',
   'frames':len(frames),'emulated_ram_or_rom_patches':False}
  out.with_suffix('.json').write_text(json.dumps(metadata,indent=2)+'\n');print(json.dumps(metadata))
if __name__=='__main__':main()
