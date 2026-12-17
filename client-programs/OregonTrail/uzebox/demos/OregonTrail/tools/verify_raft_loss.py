#!/usr/bin/env python3
"""Production rolling/RNG/feature timing and exact player components."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from pathlib import Path
from raft_loss_host import ROOT,Work,party
from verify_party_raft import Loss
from raft_loss_features import FEATURES,features
from verify_raft_work import State
from build_raft_audio import trace,collision_player_queue

def main():
 path=ROOT/'tests/fixtures/raft_loss_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/loss_calibration.json').read_text());assert cal['source_fixture_sha256']==hashlib.sha256(path.read_bytes()).hexdigest();player=json.loads((ROOT/'tests/fixtures/raft_player_work.json').read_text());maximum=0;original_max=0;count=0
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'loss.so';subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-DOREGON_RAFT_LOSS_WORK=1','-DOREGON_RAFT_LOSS_TEST',*[str(ROOT/n)for n in ('raft_game.c','oregon_float.c','oregon_random.c','raft_loss_time.c')],'-o',str(so)],check=True);lib=C.CDLL(str(so));lib.OregonRaftApplyLossWork.argtypes=[C.POINTER(type(party(f['cases'][0]))),C.c_uint8,C.POINTER(Loss),C.POINTER(Work)];args=[C.POINTER(State),C.POINTER(type(party(f['cases'][0]))),C.c_uint8,C.c_uint8,C.POINTER(Loss),C.POINTER(Work)];lib.OregonRaftLossFeatures.argtypes=args+[C.POINTER(C.c_uint16)];lib.OregonRaftLossEstimate.argtypes=args;lib.OregonRaftLossEstimate.restype=C.c_uint32
  for original,entries in ((False,f['cases']),(True,f['original'])):
   for i,e in enumerate(entries):
    b=e['before'];s=b['scalars'];a=b['arrays'];p=party(e);n=int(s['NP']);state=State((32 if 'A$'in s else 0)|(128 if 'H1'in a else 0)|(256 if 'T$'in a else 0),e['variables']);w=Work();loss=Loss();kind=int(s['RO']!=-1);lib.OregonRaftApplyLossWork(C.byref(p),kind,C.byref(loss),C.byref(w))
    assert bytes(p.random_state).hex()==e['after']['random_state'] and list(p.items)==e['after']['arrays']['I']['values'][2:9],(original,i,'loss/RNG')
    assert list(p.condition)==e['after']['arrays'].get('H1',{}).get('values',[0]*5)[:5],(original,i,'H1')
    assert p.alive.bit_count()==int(e['after']['scalars']['NP']),(original,i,'population')
    assert w.random_calls==e['random_calls'],(original,i,'RND count')
    expected=features(e,w);out=(C.c_uint16*len(FEATURES))();args2=[C.byref(state),C.byref(p),n,kind,C.byref(loss),C.byref(w)];lib.OregonRaftLossFeatures(*args2,out);assert list(out)==[expected[name] for name in FEATURES],(original,i,'features',[(name,v,expected[name]) for name,v in zip(FEATURES,out)if v!=expected[name]])
    estimate=lib.OregonRaftLossEstimate(*args2);assert estimate==sum(expected[name]*weight for name,weight in zip(FEATURES,cal['weights']));err=abs(estimate-e['phase_cycles'][0])/17030;maximum=max(maximum,err)
    if original:original_max=max(original_max,err)
    if e['notes']:
     fresh='S1'not in s;slot=e['indices'].get('S1',e['variables']+sum(name not in s for name in ('A$','V','Z$')));mode=(int('T$'in e['after']['arrays'])|2*int('H1'in e['after']['arrays'])) if fresh else 4
     extra=sum(name.startswith('S') and idx>=55 and idx<slot for name,idx in e['indices'].items());lead=player['lead_by_slot'][str(slot)][mode]+13*extra
     assert lead==e['notes'][0]['start']-e['phase_cycles'][0],(original,i,'player lead',lead,e['notes'][0]['start']-e['phase_cycles'][0],slot,mode,extra)
     rel=[dict(start=q['start']-e['notes'][0]['start'],end=q['end']-e['notes'][0]['start'],pitch=q['pitch'],duration=q['duration'])for q in e['notes']];assert rel==player['body']['notes']
     assert e['phase_cycles'][1]-e['notes'][0]['start']==player['body']['cpu_cycles']
    else:assert e['phase_cycles'][1]-e['phase_cycles'][0]==5022
    count+=1
 events,cycles=collision_player_queue();assert len(events)==168 and cycles==541025 and sum(n for _,n in events)==8323
 for q in player['body']['notes']:assert q['end']-q['start']==trace(q['pitch'],q['duration'])[0]
 report=dict(status='PASS',source_boundary_cases=len(f['cases']),unaltered_original_paths=len(f['original']),loss_and_rng_match=True,actual_rng_call_counts_match=True,max_roll_error_fields=maximum,original_max_roll_error_fields=original_max,exact_player_setup_components=50,exact_player_notes=84,player_events=len(events),player_cpu_cycles=cycles,player_samples=8323,source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),scope='Actual C loss/work features plus original-instruction rolling/player oracle. Roll clocks calibrated; player generic setup/body exact on fixtures. Waveform duty/analog, arbitrary heap GC and pre-input dialog rendering remain open.')
 (ROOT/'tests/results/raft_loss_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));assert maximum<.5 and original_max<.1
if __name__=='__main__':main()
