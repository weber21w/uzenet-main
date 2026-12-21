"""ROM-backed leap poses/ballistics, real inputs, mixed contacts and misses."""
import argparse,hashlib,json,subprocess
from pathlib import Path
from samsho4_cpu_recovery import ROOT,ROSTER,Program
from samsho4_combat import trace,action,long,word

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve();exe=out/'test-leaping'
 subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_leaping.c'),'-Wl,--gc-sections','-o',str(exe)+'.new'],check=True);Path(str(exe)+'.new').replace(exe)
 ref=json.loads((out/'leaping-reference.json').read_text());recovery=json.loads((out/'recovery-reference.json').read_text());rom=Program();cases=[];sources=[]
 def run(a,b,side=0,face=0,button=0,gap=48,age=0,delay=1,hp=252,mode=0):return json.loads(subprocess.check_output([str(exe),*map(str,(a,b,side,face,button,gap,age,delay,hp,mode))],text=True))
 def scale(v,p):return max(1,((v*256//100)*p)>>8)
 def damage(a,b,hp,rage=False):
  fid,vid=ROSTER[a][1],ROSTER[b][1]
  offense=word(rom.parts[0],0x5c83c+fid*4)+(word(rom.parts[0],0x5c914+fid*4) if rage else 0)
  defense=word(rom.parts[0],0x5c8cc+vid*4)+word(rom.parts[0],0x5cc18+(hp>>2)*2,True)
  return min(hp,scale(scale(ref[ROSTER[a][0]]['raw'],offense),defense))
 for a,(name,fid) in enumerate(ROSTER):
  proof=ref[name];source=trace(ROOT/'build/arcade-captures/leaping'/name,4)
  assert proof['maximum_target_delta']==word(rom.parts[0],0x5adbc)==84
  assert proof['miss_wait']==21 and proof['damage']==damage(a,a,252)
  before=next(r for r in source[1] if r[0]==proof['start']-1)
  captured_gap=word(before[3],0x2e)-word(before[2],0x2e)
  for face in range(2):
   rows=run(a,a,face=face,gap=captured_gap,delay=proof['initial_y']>>16,mode=9);active=[r for r in rows if r[1]==30]
   poses=[pose for c in proof['clips'] for d,pose in zip(c['durations'],c['poses']) for _ in range(d)]
   assert [r[6] for r in active]==poses,(name,'Whiff animation')
   original=[r for r in source[1] if action(r[2])==0x2e5]
   assert [r[8] for r in active]==[word(r[2],0x32) for r in original],(name,'Arcade height curve')
   # Screen/world pushes are separate from the actor's 16.16 velocity.
   velocity=long(original[0][2],0x3e);fixed=0
   for row,arcade in zip(active,original):
    if arcade[0]>=proof['land']:break
    fixed+=velocity;delta=(-fixed if face else fixed)>>16
    assert row[9]==320+delta,(name,'Latched target X',row,delta)
   cases.append(dict(kind='exact-whiff-stream',fighter=name,face=face,fields=len(active)))
  for height in range(37):
   for face in range(2):
    rows=run(a,a,face=face,gap=37,delay=height,mode=9);active=[r for r in rows if r[1]==30]
    flight=next(r[0] for r in active if r[12]==1)
    assert [r[8] for r in active[:flight+1]]==[max(0,height+y) for y in proof['relative_heights'][:flight+1]],(name,height,'Banked start height')
    velocity=(37<<8)//proof['flight_lengths'][height];fixed=0
    for row in active[:flight+1]:
     fixed+=velocity;expected=320+((-fixed if face else fixed)>>8)
     assert row[9]==expected,(name,height,face,'Target division/fraction',row[9],expected)
    cases.append(dict(kind='start-height',fighter=name,height=height,face=face,airborne_fields=flight+1))
  for side in range(2):
   data=source[2+side];hits=[r for prev,r in zip(data,data[1:]) if prev[1]>r[1]];assert len(hits)==1
   assert 252-hits[0][1]==damage(a,a,252),(name,'Executed damage')
   sources.append(dict(fighter=name,side=side,damage=252-hits[0][1],trace_sha256=proof['trace_sha256']))
  for b,(victim,_) in enumerate(ROSTER):
   for side in range(2):
    for face in range(2):
     for button in range(3):
      rows=run(a,b,side,face,button);changes=[r for old,r in zip(rows,rows[1:]) if old[3]!=r[3]]
      assert len(changes)==1 and changes[0][3]==252-damage(a,b,252),(name,victim,side,face,button,'Damage',changes)
      assert changes[0][16]==193+side,(name,victim,'Victim audio')
      assert rows[-1][1:3]==[0,0],(name,victim,'Recovery')
      rise=next(r[0] for r in rows if r[2]==16)
      assert rise==recovery[victim][side][0]['early_check_age']+63-1+41,(name,victim,'Existing down timer')
      cases.append(dict(kind='mixed-contact',fighter=name,victim=victim,side=side,face=face,button=button,damage=252-changes[0][3]))
  for side in range(2):
   for button in range(3):
    for delay in (0,1,2,3,4,5,6,20,40,60,62):
     rows=run(a,a,side=side,button=button,delay=delay)
     # The original conditional tests the prior jump Y, ascending, <=36.
     previous=rows[delay-1][8] if delay else 0
     accepted=any(r[1]==30 for r in rows)
     assert accepted==(delay<6 and previous<=36),(name,side,delay,previous,'Input gate',accepted)
     cases.append(dict(kind='input-gate',fighter=name,side=side,button=button,delay=delay,accepted=accepted))
   for mode in (0,8):
    for hp in (1,40,128,251):
     rows=run(a,a,side=side,hp=hp,mode=mode)
     assert min(r[3] for r in rows)==hp-damage(a,a,hp,mode==8),(name,side,mode,hp,'Damage scaling')
     cases.append(dict(kind='hp-rage',fighter=name,side=side,hp=hp,rage=mode==8))
  for mode,button in ((3,0),(0,3)):
   rows=run(a,a,mode=mode,button=button);assert not any(r[1]==30 for r in rows),(name,'Invalid target/kick')
  for face in range(2):
   for gap in (48,84,114,148,200):
    rows=run(a,a,face=face,gap=gap,mode=6);assert any(r[1]==30 for r in rows)
    assert min(r[3] for r in rows)==252,(name,face,gap,'Retargeted a displaced defender')
    assert rows[-1][1:3]==[0,0]
    cases.append(dict(kind='latched-whiff',fighter=name,face=face,gap=gap))
  print('Verified leaping pursuit',name,flush=True)
 digest=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest()
 report=dict(passed=True,cases=cases,arcade_cases=sources,rom_sha256=digest,original_y_quantization=ref['haohmaru']['position_quantization'])
 (out/('leaping-native-preview.json' if args.preview else 'leaping-native-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print('Verified',len(cases),'leap cases and',len(sources),'executed impacts',flush=True)
if __name__=='__main__':main()
