"""Audit source process timing; explicitly report unresolved runtime schedules.

This is evidence analysis, not an additional gameplay-parity release gate.
The native RAM word 8882 is observed by address. The later CPU hook identifies
it as controller P2 hold age; it is not a global simulation clock. Partial
updates can appear before its value changes. The saved D5 at AD18 is the actual carry count.
"""
import hashlib,json
from collections import Counter
from pathlib import Path
from capture_reference import EXPECTED
from torpedo_health_reference import calendar,reference
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
sha=lambda b:hashlib.sha256(b).hexdigest()
r=json.loads((O/'native-torpedo-clock-reference.json').read_text());assert r['source_sha256']==EXPECTED
rom=next((R/'assets').glob('*.md')).read_bytes();assert sha(rom)==EXPECTED
assert rom[0xad0e:0xad10]==bytes.fromhex('7a1f') # MOVEQ #31,D5
assert rom[0xad34:0xad38]==bytes.fromhex('51cdffda') # DBRA D5,AD10
expected={(f,root,face,phase,hp) for f in range(7) for root in ((482,582,682) if f==2 else (582,)) for face in (0,1) for phase in range(4) for hp in (1,12,120)}
assert len(r['cases'])==len(expected)==216 and {(c['fighter'],c['root'],c['facing'],c['phase'],c['hp']) for c in r['cases']}==expected
core_sha=sha((R/'tools/vendor/genesis_plus_gx_libretro.so').read_bytes())
for f,p in enumerate(r['provenance']):
 assert p['sha256']==EXPECTED and not p.get('rom_patches') and not p['patches'] and p['core_sha256']==core_sha
 assert p['resume_sha256']==sha((R/f'build/throw-pair-{f}-4/final.state').read_bytes())
prior={(c['fighter'],c['initial_hp']):c for c in reference['cases'] if c['root']==582 and c['shot'] is None}
names=json.loads((O/'assets.json').read_text())['fighters'];canonical=0;health_fields=0;carry_fields=0;paused=0;later_partial=[];different=[];cases=[];stops=Counter();resets=[]
for c in r['cases']:
 q=c['trace'];a=c['contact'];b=c['recoil'];assert c['carry']==a and q[a]['owner_d5']==31 and q[a]['hp']==c['hp']-1
 assert all((q[t]['video_clock']-q[t-1]['video_clock'])&65535==1 for t in range(1,len(q)))
 for t in range(1,a):
  if q[t]['counter_8882']<q[t-1]['counter_8882']:resets.append([c['fighter'],c['root'],c['facing'],c['phase'],c['hp'],t])
 pause=[]
 for t in range(a+1,b):
  p,z=q[t-1:t+1];assert p['owner_pc']==z['owner_pc']==0xad18 and p['owner_wait']==z['owner_wait']==1
  delta=(z['counter_8882']-p['counter_8882'])&65535;assert delta in (0,1,2)
  assert p['owner_d5']-z['owner_d5']==int(bool(delta)),('Source carry update count',c,t)
  if not delta:
   assert all(z[k]==p[k] for k in z if k not in ('field','counter_8882','video_clock'))
   pause.append(t-a);paused+=1
  carry_fields+=1
 left=q[b-1]['owner_d5'];assert b-a==32-left+len(pause)
 stop='counter-exhausted' if left==0 else 'early-release-with-counter-remaining';stops[stop]+=1
 # A nonzero observed counter delta corresponds to one HP debit while pending,
 # even when its numeric delta is two. This remains observational, not a rule
 # for freezing every subsystem in the AVR engine.
 hp=c['hp']-1;minimum=max(0,c['hp']-23)
 for t in range(a+1,len(q)):
  p,z=q[t-1:t+1];delta=(z['counter_8882']-p['counter_8882'])&65535
  if delta:hp=max(minimum,hp-1)
  assert z['hp']==hp,('Source pending health',c['fighter'],c['root'],c['facing'],c['phase'],c['hp'],t-a)
  health_fields+=1
  if t>=b and not delta:
   changes=[k for k in z if k not in ('field','counter_8882','video_clock') and z[k]!=p[k]]
   if changes:later_partial.append(dict(case=[c['fighter'],c['root'],c['facing'],c['phase'],c['hp']],field=t-a,changed=changes))
 events=[t-a for t in range(a,len(q)) if q[t]['hp']<q[t-1]['hp']];assert len(events)==min(c['hp'],23) and events[0]==0
 installed=calendar(c['fighter'],c['hp']);difference=events!=installed
 if difference:different.append(dict(case=[c['fighter'],c['root'],c['facing'],c['phase'],c['hp']],native=events,current_canonical_schedule=installed))
 if c['root']==582 and c['facing']==c['phase']==0:
  old=prior[names[c['fighter']],c['hp']];assert old['contact']==a and old['recoil']==b
  keys=('hp','x','xf','y','yf','owner_x','owner_xf','owner_y','owner_yf','pose','owner_pose','pc','owner_pc','camera')
  assert all(all(old['trace'][t][k]==z[k] for k in keys) for t,z in enumerate(q))
  assert not difference;canonical+=1
 cases.append(dict(case=[c['fighter'],c['root'],c['facing'],c['phase'],c['hp']],held_video_fields=b-a,held_process_updates=32-left,paused_fields=pause,remaining_counter_before_release=left,exit=stop,native_damage_fields=events,canonical_damage_schedule_matches=not difference))
assert canonical==21 and paused>0 and later_partial and resets
uze=sha((O/'MORTALK1.UZE').read_bytes());v=json.loads((O/'validation.json').read_text());assert v['passed'] and v['complete'] and v['rom_sha256']==uze and len(v['checks']) in (60,61,62) and not any(v['checks'].values())
report=dict(passed=True,scope='Source-clock audit only; this does not establish broader runtime timing parity or change firmware',rom_sha256=uze,source_sha256=EXPECTED,reference_sha256=sha((O/'native-torpedo-clock-reference.json').read_bytes()),source_cases=216,canonical_cases_reproduced=canonical,carry_fields_checked=carry_fields,pending_health_fields_checked=health_fields,paused_carry_fields=paused,release_types=dict(stops),current_canonical_damage_schedule_matches=len(cases)-len(different),current_canonical_damage_schedule_differences=different,partial_updates_without_counter_advance=later_partial,startup_counter_resets=len(resets),full_runtime_parity_established=False,cases=cases)
(O/'native-torpedo-clock-audit.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:report[k] for k in ('passed','scope','rom_sha256','source_cases','canonical_cases_reproduced','carry_fields_checked','pending_health_fields_checked','paused_carry_fields','release_types','current_canonical_damage_schedule_matches','full_runtime_parity_established')},indent=2))
print('Unresolved damage schedules:',len(different),'partial-update counterexamples:',len(later_partial))
