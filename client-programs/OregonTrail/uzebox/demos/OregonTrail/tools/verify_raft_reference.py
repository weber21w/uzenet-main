#!/usr/bin/env python3
"""Execute FLOAT ticks/losses continuously against an unmodified original run."""
import argparse,ctypes as C,hashlib,json,subprocess,tempfile,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from compare_tas_gameplay import party_from_original
from party_wire import Party,Raft
from verify_party_raft import Loss
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--capture',default='raft');args=ap.parse_args()
 capture=ROOT/'tests/build/tas-replay'/args.capture;manifest=json.loads((capture/'replay_manifest.json').read_text())
 assert manifest['core_modified'] is False and manifest['raft_trace']
 for n in ['snapshots.zip','rng.tsv']:assert hashlib.sha256((capture/n).read_bytes()).hexdigest()==manifest['capture_files'][n]
 with zipfile.ZipFile(capture/'snapshots.zip') as z:
  def at(n):return variables(z.read(n))
  ticks=[];pending=None
  for name in z.namelist():
   if not name.startswith('raft/'):continue
   if name.endswith('_1070.bin'):
    if pending is None:pending=at(name)
   elif name.endswith('_1170.bin') and pending is not None:
    after=at(name)
    assert after['scalars']['TC']==pending['scalars']['TC']+1,name
    ticks.append((name.rsplit('_',1)[0],pending,after));pending=None
  assert len(ticks)>=200
  with tempfile.TemporaryDirectory() as d:
   so=Path(d)/'raft.so';subprocess.run(['cc','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'raft_game.c'),str(ROOT/'oregon_float.c'),str(ROOT/'oregon_random.c'),'-o',str(so)],check=True)
   lib=C.CDLL(str(so));ptr=C.POINTER(Party);rp=C.POINTER(Raft)
   lib.OregonRaftBegin.argtypes=[ptr];lib.OregonRaftInit.argtypes=[rp]
   lib.OregonRaftTick.argtypes=[rp,ptr,C.c_int8];lib.OregonRaftApplyLoss.argtypes=[ptr,C.c_uint8,C.POINTER(Loss)]
   lib.OregonRaftFinishLoss.argtypes=[ptr]
   p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['the_dalles']['state'])
   lib.OregonRaftBegin(C.byref(p));r=Raft();lib.OregonRaftInit(C.byref(r));collisions=0
   for base,before,after in ticks:
    s=before['scalars'];a=after['scalars'];v=after['arrays']
    assert r.tick==int(s['TC']),(base,r.tick,s['TC'])
    assert bytes(p.random_state).hex()==before['random_state'],(base,'seed before',bytes(p.random_state).hex(),before['random_state'])
    key=a.get('KE',0);key=-1 if key in (136,139) else (1 if key in (138,149) else 0)
    lib.OregonRaftTick(C.byref(r),C.byref(p),key)
    assert bytes(p.random_state).hex()==after['random_state'],(base,'seed after',bytes(p.random_state).hex(),after['random_state'])
    assert r.tick==a['TC'] and r.position==a['HP'] and r.direction==a['DI'],(base,'motion',r.tick,r.position,r.direction,a)
    for i in range(2):
     assert r.rock_x[i]==v['RX']['values'][i] and r.rock_y[i]==v['RY']['values'][i],(base,'rock',i,list(r.rock_x),list(r.rock_y),v)
     assert r.rock_active[i]==v['FL']['values'][i],(base,'rock active',i,list(r.rock_active),v['FL'])
    assert r.sign_active==v['FL']['values'][2] and r.trail_active==v['FL']['values'][3],(base,'sign/trail')
    if r.sign_active:assert (r.sign_x,r.sign_y)==(a['SX'],a['SY']),(base,'sign')
    if r.trail_active:assert (r.trail_x,r.trail_y)==(a['TX'],a['TY']),(base,'trail')
    x=84+8*r.position;y=5*r.position-6
    assert (a['X1'],a['Y1'],a['X2'],a['Y2'])==(x+(6 if r.moved else 0),y+(18 if r.moved else 0),x+(26 if r.moved else 35),y+25),(base,'raft box')
    collision=0 if not a['CO'] else (1 if a['RO']==-1 else 2+int(a['RO']))
    assert r.collision==collision,(base,'collision',r.collision,collision)
    if collision:
     collisions+=1
     if collision>1:r.rock_active[collision-2]=0
     loss=Loss();lib.OregonRaftApplyLoss(C.byref(p),1 if collision>1 else 0,C.byref(loss))
     expected=at(base+'_750.bin');iv=expected['arrays']['I']['values']
     assert list(p.items)==[int(n) for n in iv[2:9]],(base,'loss inventory',list(p.items),iv[2:9])
     assert bytes(p.random_state).hex()==expected['random_state'],(base,'loss RNG',bytes(p.random_state).hex(),expected['random_state'])
     assert list(p.condition)==[int(n) for n in expected['arrays']['H1']['values'][:5]],(base,'H1',list(p.condition),expected['arrays']['H1'])
     lib.OregonRaftFinishLoss(C.byref(p));r.moved=1
     name=base+'_770.bin'
     if name in z.namelist():
      expected=at(name);count=int(expected['scalars']['NP'])
      assert p.alive.bit_count()==count,(base,'population',p.alive,count)
      assert [n.value.decode() for n in p.names[:count]]==expected['arrays']['N$']['values'][:count],(base,'names')
   missed=0
   for name in z.namelist():
    if not name.startswith('raft/') or not name.endswith('_950.bin'):continue
    before=at(name.rsplit('_',1)[0]+'_1070.bin');after=at(name)
    assert r.tick==before['scalars']['TC']
    lib.OregonRaftTick(C.byref(r),C.byref(p),0);assert r.outcome==2 and r.tick==after['scalars']['TC']
    assert bytes(p.random_state).hex()==after['random_state']
    loss=Loss();lib.OregonRaftApplyLoss(C.byref(p),2,C.byref(loss))
    after=at(name.replace('_950.bin','_960.bin'))
    assert bytes(p.random_state).hex()==after['random_state']
    assert list(p.items)==[int(n) for n in after['arrays']['I']['values'][2:9]]
    missed+=1
   result={'status':'PASS','missed_landings':missed,'source_movie_sha256':manifest['movie_sha256'],
    'source_snapshots_sha256':manifest['capture_files']['snapshots.zip'],
    'ticks':len(ticks),'collisions':collisions,'initial_rng':ticks[0][1]['random_state'],
    'final_rng':bytes(p.random_state).hex(),'remaining_population':p.alive.bit_count(),
    'later_state_or_rng_injections':0,'scope':'Original no-direction FLOAT branch; logical ticks/losses, not field timing'}
   (ROOT/('tests/results/raft_stationary_native.json' if args.capture=='raft-stationary' else 'tests/results/raft_original_native.json')).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
