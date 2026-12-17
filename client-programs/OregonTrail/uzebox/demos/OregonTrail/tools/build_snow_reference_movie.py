#!/usr/bin/env python3
"""Original Fort Laramie provisioning/rest inputs followed by winter travel."""
import hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=ROOT/'reference/adelikat-oregontrail.bk2';prefix=13096;start=prefix+2500;travel=start+25*900;finish=travel+15000
 with zipfile.ZipFile(source)as z:
  lines=z.read('Input Log.txt').decode().splitlines();keys=lines[0].split('#')[1].strip('|').split('|');original=[s for s in lines if s.startswith('|')];frames=original[:prefix]+['|'+'.'*len(keys)+'|']*(finish-prefix)
  def put(f,key,n=1):
   for i in range(f,f+n):
    a=list(frames[i]);a[1+keys.index(key)]=key[0];frames[i]=''.join(a)
  def text(f,s):
   for i,ch in enumerate(s):put(f+i*2,'Return'if ch=='\r'else ch,6 if ch=='\r'else 1)
  text(prefix,'Y\r');put(prefix+250,'Space',5)
  for offset,words in ((450,'9\r'),(750,'7\r'),(880,'431\r'),(1100,'2\r'),(1230,'11\r'),(1450,'8\r'),(1680,'5\r'),(1850,'3\r'),(2080,'4\r'),(2250,'1\r')):text(prefix+offset,words)
  for b in range(25):
   at=start+900*b;text(at,'6\r');text(at+90,('9'if b<24 else'1')+'\r')
   for f in range(at+130,at+895,30):put(f,'Space',4)
  text(travel,'1\r')
  for f in range(travel+180,finish-5,30):put(f,'Space',4)
  assert frames[:prefix]==original[:prefix];out=ROOT/'tests/build/tas-replay/snow88-laramie.bk2';contents='\n'.join([lines[0]]+frames+['[/Input]'])+'\n'
  with zipfile.ZipFile(out,'w')as target:
   for entry in z.infolist():target.writestr(entry.filename,contents if entry.filename=='Input Log.txt'else z.read(entry.filename))
 metadata=dict(original_movie_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),movie_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),unchanged_prefix_frames=prefix,frames=finish,food_purchase=431,clothing_purchase=11,rations=3,pace=1,rest_days=217,guest_ram_code_rng_or_core_patches=False,scope='Original boot/TAS prefix, then Fort Laramie picture/store/ration/pace/rest choices and winter travel. Only keyboard inputs change; target outcome must be independently observed.')
 out.with_suffix('.json').write_text(json.dumps(metadata,indent=2)+'\n');print(json.dumps(metadata))
if __name__=='__main__':main()
