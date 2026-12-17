#!/usr/bin/env python3
"""Preserve the TAS through its first trade menu, then select hunting instead."""
import argparse,hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--armed',action='store_true');ap.add_argument('--moving',action='store_true');args=ap.parse_args()
 if args.moving:args.armed=True
 source=ROOT/'reference/adelikat-oregontrail.bk2';out=ROOT/('tests/build/tas-replay/hunt_moving.bk2' if args.moving else 'tests/build/tas-replay/hunt_armed.bk2' if args.armed else 'tests/build/tas-replay/hunt_branch.bk2')
 with zipfile.ZipFile(source) as z:
  lines=z.read('Input Log.txt').decode().splitlines();keys=lines[0].split('#')[1].strip('|').split('|')
  original=[s for s in lines if s.startswith('|')];prefix=9275
  blank='|'+'.'*len(keys)+'|'
  if args.armed:
   prefix=2286;frames=original[:prefix]+[blank]*240+original[prefix:4200]+[blank]*(12000-4200)
  else:frames=original[:prefix]+[blank]*(16000-prefix)
  def put(frame,key,duration=1):
   for i in range(frame,frame+duration):
    a=list(frames[i]);a[1+keys.index(key)]=key[0];frames[i]=''.join(a)
  if args.armed:
   # The first pulse wakes the store's USR(1); the second enters item4.
   for offset,key in [(0,'4'),(5,'Return'),(15,'4'),(20,'Return'),(120,'9'),(125,'Return')]:put(2286+offset,key)
   for frame,key in [(5000,'Space'),(5200,'1'),(5205,'Return'),(5400,'Space'),(5550,'Return'),(5750,'8'),(5755,'Return'),(5950,'Space'),(6200,'8'),(6205,'Return'),(6400,'Space')]:put(frame,key)
   for frame in range(6600,9600,45):put(frame,'Space')
   if args.moving:
    for frame,key in [(6440,'Return'),(6470,'P'),(6550,'P'),(6620,'P'),(6700,'O'),(6800,'Return'),(6810,'I'),(6900,'Return'),(6950,'K'),(7050,','),(7150,'.'),(7250,'/'),(7350,'Return'),(7400,'Left'),(7460,'Up'),(7520,'Right'),(7580,'Down'),(7640,'Return')]:put(frame,key)
  else:
   put(9275,'8');put(9277,'Return',13);put(9416,'Space',23)
   put(10200,'Space',1)
  text='\n'.join([lines[0],'[Input]']+frames+['[/Input]'])+'\n'
  with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED) as result:
   for entry in z.infolist():result.writestr(entry,text if entry.filename=='Input Log.txt' else z.read(entry.filename))
 report={'source_movie_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'movie_sha256':hashlib.sha256(out.read_bytes()).hexdigest(),
  'unchanged_prefix_frames':prefix,'frames':len(frames),'inputs':('Armed hunt with walking, expert targets and arrow turns' if args.moving else 'Buy nine ammo boxes, interrupt the first leg, hunt and fire every45frames' if args.armed else 'Choose Hunt instead of Trade; acknowledge instructions; one Space at frame 10200'),
  'ram_or_rom_patches':False}
 out.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
