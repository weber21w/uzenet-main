"""Recover all14 ordinary jump initializers from pre-activation execution.

--check replays retained original vectors without ROM or capture files.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from capture_missing_mechanics import ROOT,OUT,ROSTER
FILE=ROOT/'assets/resources/combat/jump-seeds.json'
def validate(s):
 total=0
 for name,record in s['fighters'].items():
  for j in record['jumps']:
   start,first,vx,vy,ax,ay=j['initializer'];h=0
   for age,row in enumerate(j['vectors']):
    if age<start:continue
    h+=vy;vx+=ax;vy+=ay
    assert [h,vx,vy,ax,ay]==row,(name,age,[h,vx,vy,ax,ay],row)
    total+=1
 assert len(s['fighters'])==14
 return dict(passed=True,fighters=14,jump_initializers=42,original_integration_updates=total)
def recover():
 result=dict(schema=1,fighters={})
 for name,identity in ROSTER:
  folder=OUT/('custom-air-'+name);data=(folder/'frames.bin').read_bytes();eligible=(folder/'eligibility.bin').read_bytes();jumps=[]
  for direction in range(3):
   records=[]
   for t in range(108,126):
    index=direction*320+t;a=data[index*576+4:index*576+260]
    if not eligible[index*2]&1 or a[6]!=6:continue
    h=int.from_bytes(a[76:78],'little')*256-int.from_bytes(a[11:14],'little')
    records.append([h,*struct.unpack_from('<hhhh',a,50)])
   start=next(i for i,v in enumerate(records) if v[0]>0)
   vx,vy,ax,ay=records[start][1:];init=[start,records[start][0],vx-ax,vy-ay,ax,ay]
   assert init[1]==init[3],(name,direction,init)
   jumps.append(dict(initializer=init,vectors=records))
  result['fighters'][name]=dict(original_id=identity,jumps=jumps,source_sha256={
   str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (folder/'frames.bin',folder/'eligibility.bin')})
 validate(result);FILE.write_text(json.dumps(result,indent=2)+'\n');return result
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
 print(json.dumps(validate(json.loads(FILE.read_text()) if a.check else recover())))
