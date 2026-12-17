#!/usr/bin/env python3
"""Keep actual TAS prefixes, then choose alternate rivers using only key inputs."""
import argparse,hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SCENARIOS={'kansas-ford':(5556,0,1),'kansas-ferry':(5556,0,3),'green-ford':(17595,0,1),'green-float-loss':(17595,9,2)}

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--scenario',action='append',choices=SCENARIOS);args=ap.parse_args()
 source=ROOT/'reference/adelikat-oregontrail.bk2';folder=ROOT/'tests/build/tas-replay';folder.mkdir(exist_ok=True)
 with zipfile.ZipFile(source)as z:
  lines=z.read('Input Log.txt').decode().splitlines();keys=lines[0].split('#')[1].strip('|').split('|');original=[x for x in lines if x.startswith('|')]
  for name,(prefix,camps,method)in SCENARIOS.items():
   if args.scenario and name not in args.scenario:continue
   finish=prefix+180*camps+2200;frames=original[:prefix]+['|'+'.'*len(keys)+'|']*(finish-prefix)
   def put(frame,key,duration=1):
    for i in range(frame,frame+duration):
     a=list(frames[i]);a[1+keys.index(key)]=key[0];frames[i]=''.join(a)
   for n in range(camps):
    at=prefix+180*n;put(at,'4');put(at+2,'Return',6)
    for offset in (35,90,140):put(at+offset,'Space',5)
   at=prefix+180*camps;put(at,str(method));put(at+2,'Return',6)
   if method==3:put(at+120,'Y');put(at+122,'Return',6)
   for frame in range(at+180,finish-5,60):put(frame,'Space',5)
   assert frames[:prefix]==original[:prefix]
   out=folder/('river86-'+name+'.bk2');contents='\n'.join([lines[0]]+frames+['[/Input]'])+'\n'
   with zipfile.ZipFile(out,'w')as target:
    for entry in z.infolist():target.writestr(entry.filename,contents if entry.filename=='Input Log.txt'else z.read(entry.filename))
   metadata=dict(scenario=name,original_movie_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),movie_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),unchanged_prefix_frames=prefix,camp_days_requested=camps,crossing_method=method,frames=len(frames),guest_ram_rom_or_core_patches=False,scope='Original boot/TAS route prefix, then keyboard-only choices and SPACE acknowledgments. No savestate or guest-state writes.')
   out.with_suffix('.json').write_text(json.dumps(metadata,indent=2)+'\n');print(json.dumps(metadata),flush=True)
if __name__=='__main__':main()
