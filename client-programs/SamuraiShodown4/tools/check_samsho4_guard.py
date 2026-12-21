"""Replay guard-break inputs, paired source fields, ranges and escape windows."""
import argparse,hashlib,json,subprocess
from pathlib import Path
from build_samsho4 import ROSTER
ROOT=Path(__file__).resolve().parents[1]

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
 exe=out/'test-guard'
 subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_guard.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
 ref=json.loads((out/'guard-break-reference.json').read_text());ranges=json.loads((ROOT/'tools/samsho4_guard_ranges.json').read_text())['ranges'];cases=[];fields=0
 def run(a,b,port,face,pull,escape=0,turn=0,gap=10,back=0):
  values=(a,b,port,face,pull,escape,turn,gap,back)
  r=json.loads(subprocess.check_output([str(exe),*map(str,values)],text=True));r['input']=list(values)
  if r['started']:assert r['hp']==[252,252],{k:v for k,v in r.items() if k!='trace'}
  return r
 def summary(r):return {k:v for k,v in r.items() if k!='trace'}
 def expand(proof):return [(pose,dx,flag) for duration,pose,dx,flag in zip(proof['durations'],proof['poses'],proof['dx'],proof['flags']) for _ in range(duration)]
 for a,(name,_) in enumerate(ROSTER):
  timing=2 if name=='amakusa' else 3
  for b,(victim,_) in enumerate(ROSTER):
   for port in range(2):
    for face in range(2):
     for pull in range(2):
      r=run(a,b,port,face,pull);rows=r['trace'];ap=ref[name][pull+1];bp=ref[victim][pull+3]
      assert r['started'] and r['contact']==timing,(summary(r),'contact')
      assert r['attacker_end']==timing+ap['fields'] and r['defender_end']==timing+bp['fields'],(summary(r),ap['fields'],bp['fields'])
      ae,be=expand(ap),expand(bp)
      assert [v[3] for v in rows[timing:r['attacker_end']]]==[v[0] for v in ae],(summary(r),'caster animation')
      assert [v[4] for v in rows[timing:r['defender_end']]]==[v[0] for v in be],(summary(r),'victim animation')
      for age,(_,dx,flag) in enumerate(be):
       row=rows[timing+age]
       if flag&64:
        expected=-dx if not face else dx
        assert row[8]-row[7]==expected,(summary(r),age,'linked placement',row,expected)
       elif age:
        previous=rows[timing+age-1];expected=-dx if previous[10] else dx
        # Landing turn is applied before the new root delta.
        if flag&16:expected=-dx if row[10] else dx
        assert row[8]-previous[8]==expected,(summary(r),age,'released velocity',row,previous,expected)
      fields+=len(ae)+len(be);cases.append(summary(r))
  for port in range(2):
   for face in range(2):
    r=run(a,a,port,face,0,back=1)
    for age,(_,dx,flag) in enumerate(expand(ref[name][3])):
     row=r['trace'][timing+age]
     if flag&64:
      expected=128+dx if not face else -128-dx
      assert row[8]-row[7]==expected and row[10]==face,(summary(r),age,'back-facing pivot')
    cases.append(summary(r))
    for escape in range(1,timing+2):
     r=run(a,a,port,face,0,escape=escape)
     wanted=escape>=timing
     assert (r['contact']!=999)==wanted,(summary(r),'escape window')
     if not wanted:assert r['whiff_end']==ref[name][0]['fields'],(summary(r),'whiff recovery')
     if not wanted:
      cue=json.loads((out/'sound-reference.json').read_text())['guard_effects'][name][4]
      dynamic=[row[0] for row in r['trace'][:r['whiff_end']] if row[11]==252+port]
      assert dynamic==([timing+cue['delay']] if cue else []),(summary(r),'missed-grab sound',dynamic,cue)
     cases.append(summary(r))
    for turn in range(1,timing+2):
     r=run(a,a,port,face,1,turn=turn);row=r['trace'][timing]
     desired=1 if turn>timing else 0
     assert row[5]==ref[name][desired+1]['clip'],(summary(r),'live direction',row)
     cases.append(summary(r))
    for b in range(13):
     maximum=ranges[a][b]//2
     for gap in (maximum,maximum+1):
      r=run(a,b,port,face,0,gap=gap)
      assert bool(r['started'])==(gap==maximum),(summary(r),'pair range',maximum)
      cases.append(summary(r))
  print('Verified guard breaks',name,flush=True)
 for port in range(2):
  for face in range(2):
   values=(0,0,port,face,1,0,0,10,0)
   r=json.loads(subprocess.check_output([str(exe),*map(str,values),'punish'],text=True));r['input']=list(values);r['follow_up']=True
   assert r['hp'][1]<252 and r['defender_end']<3+ref['haohmaru'][4]['fields'],(summary(r),'released stagger not punishable')
   cases.append(summary(r))
 result=dict(passed=True,cases=cases,exact_rom_animation_fields=fields,rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
 (out/('guard-native-preview.json' if args.preview else 'guard-native-checks.json')).write_text(json.dumps(result,indent=2)+'\n')
 print('Verified',len(cases),'paired guard-break cases and',fields,'ROM fields')
if __name__=='__main__':main()
