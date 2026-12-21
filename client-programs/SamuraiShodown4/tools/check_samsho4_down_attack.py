"""Ground pursuit ROM clips, damage, input edges and live prone timer checks."""
import argparse,hashlib,json,struct,subprocess
from pathlib import Path
from samsho4_combat import trace,action,long,word
from samsho4_cpu_recovery import ROOT,ROSTER,Program

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);args=p.parse_args();out=args.output.resolve();exe=out/'test-down-attack'
 subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_down_attack.c'),'-Wl,--gc-sections','-o',str(exe)+'.new'],check=True);Path(str(exe)+'.new').replace(exe)
 rom=Program();ref=json.loads((out/'down-attack-reference.json').read_text());recover=json.loads((out/'recovery-reference.json').read_text());cases=[];sources=[]
 def scale(value,percent):return max(1,((value*256//100)*percent)>>8)
 def damage(a,b,hp,rage=False):
  fid,vid=ROSTER[a][1],ROSTER[b][1]
  raw=9;offense=word(rom.parts[0],0x5c83c+fid*4)+(word(rom.parts[0],0x5c914+fid*4) if rage else 0)
  defense=word(rom.parts[0],0x5c8cc+vid*4)+word(rom.parts[0],0x5cc18+(hp>>2)*2,True)
  return min(hp,scale(scale(raw,offense),defense))
 def run(a,b,side=0,face=0,button=0,gap=48,age=0,delay=1,hp=252,mode=0):
  return json.loads(subprocess.check_output([str(exe),*map(str,(a,b,side,face,button,gap,age,delay,hp,mode))],text=True))
 for a,(name,fid) in enumerate(ROSTER):
  rows=trace(ROOT/'build/arcade-captures/down-attacks'/name,4)
  proof=ref[name];assert proof['raw']==9 and proof['maximum_distance']==word(rom.parts[0],0x5ad46)==114
  assert proof['damage']==damage(a,a,252)
  # Compare the executable's complete body pose and intrinsic movement stream
  # to exported records independently backed by the executed whiff capture.
  # Use the actor player alone here: match pushboxes alter world positions.
  poses=[v for n,v in zip(proof['durations'],proof['poses']) for _ in range(n)]
  dx=[v for n,v in zip(proof['durations'],proof['dx']) for _ in range(n)]
  for face in range(2):
   actual=run(a,a,face=face,mode=9);active=[r for r in actual if r[1]==29]
   assert [r[6] for r in active]==poses,(name,'Attack animation')
   x=320;expected=[]
   for d in dx:x+= -d if face else d;expected.append(x)
   assert [r[13] for r in active]==expected,(name,'Intrinsic movement')
   if name=='gaira':
    miss=[r for r in active if r[15] and (r[16]&127)==67];assert miss and miss[0][0]-active[0][0]==21,(name,'Miss-only thud')
   cases.append(dict(kind='whiff-stream',fighter=name,face=face,fields=len(active)))
  for side,case in enumerate((2,3)):
   data=rows[case];hit=next(r for prev,r in zip(data,data[1:]) if r[1]<prev[1]);assert 252-hit[1]==damage(a,a,252)
   source_rise=next(t for t,h,x,y in data if t>hit[0] and action(y) in (0x69,0x6f))
   down=next(t for t,h,x,y in data if action(y)==(0x67 if side else 0x65))
   baseline=recover[name][side][0]['early_check_age']+63
   assert source_rise-down-baseline==41,(name,side,'ROM down timer pause')
   sources.append(dict(fighter=name,side=side,start=down,hit=hit[0],rise=source_rise,damage=252-hit[1],timer_pause=41,trace_sha256=hashlib.sha256((ROOT/'build/arcade-captures/down-attacks'/name/'combat.bin').read_bytes()).hexdigest()))
  for b,(target,_) in enumerate(ROSTER):
   for side in range(2):
    for face in range(2):
     for button in range(3):
      r=run(a,b,side,face,button);actual=[(v[0],v[3]) for old,v in zip(r,r[1:]) if old[3]!=v[3]]
      assert len(actual)==1 and actual[0][1]==252-damage(a,b,252),(name,target,side,face,button,'damage',actual)
      rise=next(v[0] for v in r if v[2]==16);expected_rise=recover[target][side][0]['early_check_age']+63-1+41
      assert rise==expected_rise,(name,target,side,face,'Existing down timer',rise,expected_rise)
      hit=next(v for v in r if v[3]<252)
      assert hit[12]==128+64+side+1,(name,target,'Wrong victim/side sound request',hit[12])
      assert r[-1][1:3]==[0,0],(name,target,'Did not finish recovery')
      cases.append(dict(kind='mixed-contact',attacker=name,victim=target,side=side,face=face,button=button,damage=damage(a,b,252),rise=rise))
  for side in range(2):
   for delay in (0,1,2,10,20,21,22,24):
    r=run(a,a,side=side,delay=delay);entered=any(v[1]==29 for v in r)
    assert entered==(1<=delay<=21),(name,side,'Input buffer',delay,entered)
    cases.append(dict(kind='input-buffer',fighter=name,side=side,delay=delay,accepted=entered))
   for gap in (48,113,114,115,140):
    r=run(a,a,side=side,gap=gap);entered=any(v[1]==29 for v in r)
    live_gap=abs(r[0][14]-r[0][13])
    assert entered==(live_gap<=114),(name,side,'Command range',gap,live_gap,entered)
    cases.append(dict(kind='command-range',fighter=name,side=side,gap=gap,live_gap=live_gap,accepted=entered))
   for age in (10,20,40,60):
    r=run(a,a,side=side,age=age);hit=min(v[3] for v in r)<252
    rise=next(v[0] for v in r if v[2]==16)
    wanted=recover[name][side][0]['early_check_age']+63-1-age+(41 if hit else 0)
    assert rise==wanted,(name,side,age,'Timer carry',rise,wanted)
    cases.append(dict(kind='live-down-timer',fighter=name,side=side,age=age,hit=hit,rise=rise))
   for mode in (0,8):
    for hp in (1,40,128,251):
     r=run(a,a,side=side,hp=hp,mode=mode);assert min(v[3] for v in r)==hp-damage(a,a,hp,mode==8),(name,side,hp,mode,'HP/rage scale')
     cases.append(dict(kind='damage-modifier',fighter=name,side=side,hp=hp,rage=mode==8))
  for button,mode in ((3,0),(0,3)):
   r=run(a,a,button=button,mode=mode);assert not any(v[1]==29 for v in r),(name,'Kick or standing target triggered a pursuit')
  print('Verified grounded pursuit',name,flush=True)
 # A heal queued on the contact field must survive the hurt transition.
 for side in range(2):
  r=run(0,0,side=side,mode=5);changes=[(v[0],v[3]) for old,v in zip(r,r[1:]) if old[3]!=v[3]]
  assert changes[:2]==[(7,244),(8,245)],('Queued heal lost',side,changes)
  cases.append(dict(kind='queued-healing',side=side,changes=changes))
 digest=hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest()
 (out/'down-attack-native-checks.json').write_text(json.dumps(dict(passed=True,cases=cases,arcade_cases=sources,rom_sha256=digest),indent=2)+'\n');print('Verified',len(cases),'ground pursuit cases and 26 executed prone timers',flush=True)
if __name__=='__main__':main()
