"""Check resident sweep packing against the saved pre-change assets."""
import hashlib,json,struct,runpy,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'sweep-recovery-opt';B=D/'baseline'
if json.loads((O/'assets.json').read_text()).get('sprite_storage')=='unified-packed':
 # Current storage uses exact native pixels; retain the legacy layout check
 # below for historical candidates only.
 runpy.run_path(str(R/'tools/check_native_sweep_pixels.py'),run_name='__main__')
 sys.exit(0)
old=json.loads((B/'assets.json').read_text());new=json.loads((O/'assets.json').read_text())
before=(B/'MK.DAT').read_bytes();after=(O/'MK.DAT').read_bytes();base=len(old['poses'])
assert before[:16]==after[:16]
assert before[old['pose_offset']:old['pose_offset']+base*3840]==after[new['pose_offset']:new['pose_offset']+base*3840]
for p in old['combat_poses']:
 a=p['offset'];n=(p['width']+4)*p.get('height',84)
 if a<len(before):assert before[a:a+n]==after[a:a+n]
aliases={p['pose']:p for p in new['sweep_resident_aliases']}
for pid,(a,b) in enumerate(zip(old['combat_poses'],new['combat_poses']),base):
 if pid not in aliases:assert a==b,pid
 else:
  alias=aliases[pid];source=old['combat_poses'][alias['source']-base]
  assert all(b[k]==source[k] for k in ('offset','width'))
  assert b.get('height',84)==source.get('height',84)
  assert b['x_offset']==source['x_offset']+alias['dx']
  assert b['y_offset']==source.get('y_offset',0)+alias['dy']
layout=json.loads((O/'sweep-recovery-layout.json').read_text());tables=layout['tables'];raw=(O/'JUMP_REACTION.DAT').read_bytes();jump=json.loads((O/'jump-reaction-installed.json').read_text());rows=0
for f in range(7):
 a=tables['addresses'][f][2];n=tables['lengths'][f][2]
 for t,expected in enumerate(jump['sequences'][f]):
  code,dx=struct.unpack_from('<Hb',after,a+t*3)
  assert [code&2047,code>>11,dx]==expected;rows+=1
 a=tables['addresses'][f][3];n=tables['lengths'][f][3];dictionary=struct.unpack_from('<16H',after,a);events=[]
 for t,(pid,_,height) in enumerate(layout['sweep_sequences'][f]):
  code=after[a+32+t];assert dictionary[code&15]==pid and height==0
  if code>>4:events.append((t,57+(code>>4)))
 ref=json.loads((O/'sweep-recovery-reference.json').read_text())['cases'][f]
 event=next(r['field']-ref['contact'] for r in ref['events'] if r['field']>=ref['contact'])
 clips=json.loads((O/'audio-cues.json').read_text())['sweep_impact_clip_ids']
 assert events==[(event,clips[f])]
old_audio=json.loads((B/'audio.json').read_text());audio=json.loads((O/'audio.json').read_text());ba=(B/'AUDIO.DAT').read_bytes();aa=(O/'AUDIO.DAT').read_bytes()
for a,b in zip(old_audio['clips'],audio['clips']):
 assert a['name']==b['name'] and a['bytes']==b['bytes']
 assert ba[a['disk_offset']:a['disk_offset']+a['bytes']]==aa[b['disk_offset']:b['disk_offset']+b['bytes']]
front=(B/'FRONT.DAT').read_bytes();current=(O/'FRONT.DAT').read_bytes();at=next(i for i,(a,b) in enumerate(zip(front,current)) if a!=b)
removed=len(front)-len(current);assert removed==2266 and front[at+removed:]==current[at:]
assert audio['cues_slot']+audio['cues_bytes']+4==new['punch_extra']['slot']
assert len(audio['clips'])==len(old_audio['clips'])+3
build=json.loads((O/'build.json').read_text());baseline=json.loads((B/'build.json').read_text())
assert build['static_sram_bytes']==baseline['static_sram_bytes']
assert build['rollback']['snapshot_bytes']==baseline['rollback']['snapshot_bytes']
report=dict(passed=True,rom_sha256=build['uze_sha256'],all_existing_sprite_payloads_unchanged=True,base_images=base,resident_combat_images=sum(p['offset']<len(before) for p in old['combat_poses']),descriptor_aliases=len(aliases),diagonal_rows_losslessly_packed=rows,prior_audio_clips_unchanged=len(old_audio['clips']),frontend_removed_duplicate_jump_bytes=removed,new_audio_bytes=len(aa)-len(ba),asset_growth_bytes=build['asset_bytes']-baseline['asset_bytes'],static_sram_growth_bytes=0,rollback_growth_bytes=0,cue_guard_bytes=4,reaction_table_bytes_free=layout['remaining_table_bytes'],exact_native_sweep_art=False)
(D/'asset-integrity.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
