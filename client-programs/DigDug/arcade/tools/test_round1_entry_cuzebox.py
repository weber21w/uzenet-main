#!/usr/bin/env python3
"""Compare opening timing/state against110 and verify the cosmetic walk/dig route."""
import hashlib,json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];build=root/'arcade/game-128k';elf=build/'DIGDUG-arcade-128k.elf'
areas=[('arcade_game_state',54),('arcade_enemies',88),('arcade_rocks',18),('arcade_inflate',8),('arcade_life',4),('arcade_progress',4),('arcade_fruit',5),('high_score',3)]
def check(elf,pad):
 rows=[]
 with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.run_to('ArcadeIntroStart');s.step_out();s.run_to('ArcadeFrame');s.command('SET_INPUT 0 0 900')
  active=None;music=None;done=None
  for field in range(600):
   regs=s.command('READ_REGS');state=s.read_many(areas);intro=s.memory('arcade_intro')[0];script=s.memory('arcade_demo',3);map=s.memory('vram',1008)
   if intro==0 and music is None:music=field
   if state['arcade_life'][0]==0 and intro==0 and active is None:active=field
   if script[:2]==[113,128] and done is None:done=field
   rows.append(dict(field=field,intro=intro,script=script,state=state,map=map))
   assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
   if active is not None and field>=active+32:break
   s.write('joypad1_status_lo',list(pad.to_bytes(2,'little')));s.step_out();s.run_to('ArcadeFrame')
  assert active is not None and music is not None
  usage=s.stack_usage()
 print(elf.name,pad,'music',music,'active',active,'visual done',done,flush=True)
 return dict(rows=rows,music=music,active=active,done=done,usage=usage)
results=[]
# Read-only independent emulator sessions; run the two baselines and two
# candidates together so field-by-field checks need no serial waiting.
pool=ThreadPoolExecutor(max_workers=4)
jobs={(pad,kind):pool.submit(check,path,pad) for pad in (0,0x140) for kind,path in (('old',build/'DIGDUG-arcade-128k-iter110.elf'),('new',elf))}
for pad in (0,0x140):
 old=jobs[pad,'old'].result();new=jobs[pad,'new'].result()
 assert old['music']==new['music'] and old['active']==new['active'],('Opening timing differs',old['music'],new['music'],old['active'],new['active'])
 assert new['done'] is not None and new['done']<new['music']
 assert len(old['rows'])==len(new['rows'])
 for a,b in zip(old['rows'],new['rows']):
  assert a['intro']==b['intro'] and a['state']==b['state'],('Native state differs',pad,a['field'],[(k,a['state'][k],b['state'][k]) for k in a['state'] if a['state'][k]!=b['state'][k]])
  if b['field']>=new['done']:assert a['map']==b['map'],('Terrain differs after entry',pad,b['field'])
 route=[r['script'][:2] for r in new['rows'][:new['done']+1]]
 assert all(113<=x<=193 and 8<=y<=128 and (x==113 or y==8) for x,y in route)
 assert all((x<=px and y>=py and px-x<=2 and y-py<=2) for (px,py),(x,y) in zip(route,route[1:]))
 if pad:
  assert any((r['state']['arcade_game_state'][2]&15)==6 for r in new['rows'][new['active']:]),'Held-left fixture was not sampled'
 # Native player position stays at the real start during the entire presentation.
 assert all(r['state']['arcade_game_state'][:2]==[113,128] for r in new['rows'][:new['active']])
 results.append(dict(pad=pad,compared_fields=len(new['rows']),music_end_field=new['music'],first_control_field=new['active'],entry_finished_field=new['done'],native_state_sha256=hashlib.sha256(json.dumps([r['state'] for r in new['rows']],sort_keys=True).encode()).hexdigest(),route=route,**new['usage']))
pool.shutdown()
assert results[0]['native_state_sha256']!=results[1]['native_state_sha256'],'Held-input run did not exercise different gameplay'
result=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),uze_sha256=hashlib.sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256((build/'DIGDUG-arcade-128k-iter110.elf').read_bytes()).hexdigest(),cases=results,native_state_and_first_control_identical=True,original_terrain_restored_before_music_ends=True,producer_overruns=0,sound_underruns=0,scope='Normal interrupts; two complete openings and32 controlled fields vs frozen110. Neutral and held-left/pump inputs. Does not claim a full TAS replay.',observed_stack_bytes=max(r['observed_stack_bytes'] for r in results),untouched_gap_bytes=min(r['untouched_gap_bytes'] for r in results))
(build/'cuex-round1-entry.json').write_text(json.dumps(result,indent=2)+'\n')
print('Round1 entry: PASS (identical native state, music/READY/first-control fields and post-entry terrain; cosmetic route finishes before music)')
