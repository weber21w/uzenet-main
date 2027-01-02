"""Verify current-ROM validation, clean rebuild, fixed assembly and one-file packaging.

This certifies a scoped development build. Missing retail data and hardware
validation explicitly prevent a full UMK3 parity/completion claim.
"""
import argparse,hashlib,json,os,re,struct,subprocess,sys,zlib
from pathlib import Path
from check_release_matrix import MATRIX,case_checker
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--clean',type=Path,required=True);a=p.parse_args();out=a.candidate.resolve();clean=a.clean.resolve()
 uze=(out/'UMK3.UZE').read_bytes();rom=(out/'MK.bin').read_bytes();payload=(out/'UMK3.ALL').read_bytes();sha=digest(out/'UMK3.UZE')
 assert uze[:7]==b'UZEBOX\1' and uze[512:512+len(rom)]==rom
 assert len(rom)<=61440 and uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
 assert uze[61952:]==payload and len(uze)==61952+len(payload),'Assets must be in the single padded UZE'
 assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
 assert struct.unpack_from('<I',uze,405)[0]==len(payload)
 assert 'dependency=UMK3.ALL' in (out/'gameinfo.properties').read_text()
 assert 'BYTE sp[12]="UMK3    UZE"' in (out/'pff.c').read_text()
 assert clean!=out and digest(clean/'UMK3.UZE')==sha,'Independent full build must match byte for byte'
 assert (clean/'MK.bin').read_bytes()==rom and (clean/'UMK3.ALL').read_bytes()==payload
 build=json.loads((out/'build.json').read_text());fresh=json.loads((clean/'build.json').read_text())
 assert build['uze_sha256']==fresh['uze_sha256']==sha and build['build_sources']==fresh['build_sources']
 for path,expected in build['build_sources'].items():assert digest(ROOT/path)==expected,('Build source changed',path)
 known=[]
 if (out/'known-gaps.json').exists():
  gaps=json.loads((out/'known-gaps.json').read_text());assert gaps['uze_sha256']==sha
  for gap in gaps['items']:
   negative=json.loads((out/gap['report']).read_text());assert negative['uze_sha256']==sha and negative['passed'] is False
   known.append(gap)
 checks={}
 def checked(name):
  d=json.loads((out/name).read_text());assert d.get('passed') is True and d.get('uze_sha256')==sha,('Failed, absent or stale report',name)
  checks[name]=dict(passed=True,uze_sha256=sha);return d
 for lane in MATRIX:
  for name,options in lane:
   d=checked(name+'-checks.json');scenario=d['release_scenario'];assert scenario['name']==name and scenario['options']==options
   assert d['stack_guard_ok'] and d['stack_reserve_ok'] and d['stack_guard_bytes']==16,('Stack reserve failed',name)
   for group in ('native_shards','robot_air_shards'):
    if group not in d:continue
    parts=[]
    for shard in d[group]:
     part=checked(shard['report']);parts.append(part)
     part_scenario=part['release_scenario'];assert part_scenario['name']+'-checks.json'==shard['report'] and part_scenario['options']==shard['options']
     assert part['stack_guard_planted'] and part['stack_guard_ok'] and part['stack_reserve_ok'] and part['stack_guard_bytes']==16
     for path,expected in part_scenario['checker_sources'].items():
      if case_checker(path,shard['options']):assert digest(ROOT/path)==expected,('Part checker changed',path)
    if group=='native_shards':
     assert [s['fighter'] for s in d[group]]==[1,2,3,5,6,4,7,8]
     rows=[r for s,part in zip(d[group],parts) for r in part['native']['cases'] if r.get('fighter')==s['fighter']]
     rows.append(dict(test='offscreen launch clips and restores actor pixels'))
     assert d['native']['cases']==rows and len(rows)==481
    else:
     assert [s['component'] for s in d[group]]==['cyrax','smoke','recovery']
     assert d['feature']['cases']==[r for part in parts for r in part['feature']['cases']]
   if name=='native':assert len(d['native']['cases'])==481,'All8 native multipart/reaction matrices and clipping required'
   if name=='throws' and 'throw_shards' in d:
    body=checked(d['cyrax_body_trace_report']);assert body['stack_guard_ok'] and body['stack_reserve_ok']
    assert [s['fighter'] for s in d['throw_shards']]==[1,2,3,5,6,4,7,8]
    shard_cases=[]
    for s in d['throw_shards']:
     part=checked(s['report'])
     shard_scenario=part['release_scenario']
     assert shard_scenario['name']=='throws-fighter-'+str(s['fighter']) and shard_scenario['options']==s['options']
     for path,expected in shard_scenario['checker_sources'].items():
      if case_checker(path,s['options']):assert digest(ROOT/path)==expected,('Throw checker changed since validation',path)
     assert part['stack_guard_planted'] and part['stack_guard_ok'] and part['stack_reserve_ok'] and part['stack_guard_bytes']==16
     shard_cases.extend(part['throws']['cases'])
    assert d['throws']['cases']==shard_cases,'Throw aggregate must contain every checked shard case'
   if name=='forming':assert d['feature']['smoke'] is False,'Full forming matrix required'
   if name=='freeze-blast':
    fx=d['feature'];assert len(fx['cases'])==40 and fx['painted_pixels']>0
    assert [r['effects'] for r in fx['cases'] if 'display_hz' in r]==[1,3,6]
   if name=='freeze-pause':assert d['feature']['logic_and_effect_frozen'] and d['feature']['captured_descriptors_preserved']
   if name=='freeze-cadence':assert [r['burst_drawing'] for r in d['feature']['cases']]==[False,True]
   if name=='pause-pixels':
    assert [(r['stage'],r['choice']) for r in d['feature']['cases']]==[(s,c) for s in range(11) for c in range(3)] and d['feature']['logic_frozen_while_paused'],'All pause palettes/choices required'
   if name=='quick-audio':
    records=d['feature']['cases'];entries=[r for r in records if r['test']=='normal entry and next sleep']
    assert [(r['fighter'],r['player'],r['kind']) for r in entries]==[(f,p,k) for f in (1,2,3,5,6,4,7,8) for p in (0,1) for k in range(12)]
    assert len(records)==210,'All normal entries, jab chains and announcer checks required'
   if name=='quick-audio-dual':assert len(d['feature']['cases'])==16,'Both dispatch orders for all8 fighters required'
   if name=='normal-data':assert len(d['native']['cases'])==96,'All8 normal-rule ABIs required'
   if name=='blood-pixels':assert len(d['feature']['cases'])==64 and d['feature']['painted_pixels']>500,'Full blood/oil compositor coverage required'
   if name=='quick-priority':assert len(d['feature']['cases'])==3,'Free-lane, busy-lane and real jab-repeat impact checks required'
   if name=='cpu-combos':
    assert [(r['fighter'],r['mirror'],r['starter']) for r in d['feature']['cases']]==[(f,m,k) for f in (1,2,3,5,6,4,7,8) for m in (False,True) for k in ('elbow','knee')],'All8 CPU combo starters/directions required'
    assert all(r['native_difficulty']==4 and r['wait_and_accept']==[[1,2],[1,3],[1,4],[2,1]] and r['hits']>=2 and r['damage']>0 for r in d['feature']['cases'])
   if name=='hsync-audio':assert len(d['feature']['cases'])==9 and all(r['pwm_samples']==r['mixer_calls']==262 for r in d['feature']['cases'])
   if name=='music-loops':assert len(d['feature']['cases'])==9,'All three segments for all three fight themes required'
   if name=='audio-service':
    assert len(d['feature']['cases'])==9 and d['feature']['physical_release_latched'] and d['feature']['physical_resume_verified']
   if name=='wasted-release':
    records=d['feature']['cases']
    assert [(r['fighter'],r['player']) for r in records]==[(f,p) for f in (1,2,3,5,6,4,7,8) for p in (0,1)]
    assert all(r['requests']==(2 if r['fighter']==4 else 1 if r['fighter'] in (6,7,8) else 0) for r in records)
   if name=='wasted-air':
    records=d['feature']['cases']
    assert [(r['victim_fighter'],r['player'],r['face']) for r in records]==[(f,p,m) for f in (1,2,3,5,6,4,7,8) for p in (0,1) for m in (False,True)]
    assert all(r['native_voice_requests']==1 and r['voice_at_first_impact_only'] for r in records)
   if name=='voice-storage':
    voice=d['feature'];assert voice['voices_implemented'] and voice['warm_frozen_cache_checked']
    assert voice['stages']==11 and voice['pause_choices']==33 and voice['preserved_bytes']==58924 and len(voice['cases'])==26
   if name=='actor-clipping':assert len(d['feature']['cases'])==352 and d['feature']['frozen_cache_bytes_checked']
   if name=='natural-matches':
    matches=d['feature'];assert matches['complete_matches']==8 and matches['forced_damage'] is False
    assert [r['fighter'] for r in matches['cases']]==[1,2,3,5,6,4,7,8]
    assert all(r['forced_damage'] is False and r['wins'][1]>=2 for r in matches['cases'])
   if name=='cpu-plan':assert len(d['feature']['cases'])==4
   if name=='air-quick-audio':assert len(d['feature']['cases'])==196
   if name=='air-quick-dual':assert len(d['feature']['cases'])==16
   if name=='render-roster':
    rows=[r for r in d['feature']['cases'] if r['test']=='steady real presentations and simulation fields']
    assert [r['fighter'] for r in rows]==[1,2,3,5,6,4,7,8] and all(r['presentations']==120 for r in rows),'All eight render measurements required'
   if name=='swipe':assert d['stack_probe']['enabled'],'The reproduced deepest collision path requires an instruction-level stack probe'
   for path,expected in scenario['checker_sources'].items():
    if case_checker(path,options):assert digest(ROOT/path)==expected,('Checker changed since validation',path)
 cache=checked('bank63-write-avr-checks.json');assert cache['cases']==3048 and cache['checker_sha256']==digest(ROOT/'tools/check_bank63_write_avr.py')
 height=checked('draw-height-avr-checks.json');assert height['cases']==65536 and height['checker_sha256']==digest(ROOT/'tools/check_draw_height_avr.py')
 for name in ['row-blit-avr','hud-rows-avr','shot-phases-avr','loading','audio-priority-avr','damage-avr','protection-reactions-avr','coordinate-avr','height-selection-avr','ground-cache-avr','ground-all-avr','jump-poses-avr','flying-distance-avr','button-clock-avr','cooldowns-avr','bomb-paths-avr','copied-y-avr']:
  checked(name+'-checks.json')
 hud=checked('hud-rows-avr-checks.json');assert hud['cases']==1089 and hud['checker_sha256']==digest(ROOT/'tools/check_hud_rows_avr.py')
 font=json.loads((out/'timer-bits.json').read_text())
 if font['storage']=='resident_spi':
  assert font['cache_offset'] is None and font['row_read_bytes']==2
  assert hud['font_runtime_cache_offset'] is None and hud['intercepted_font_read_calls']==1688,'Every linked HUD glyph fetch must use its resident SPI table'
 else:
  assert hud['font_runtime_cache_offset']==444 and hud['intercepted_font_read_calls']==0
 if (out/'hud-bars.json').exists():assert (hud['intercepted_blitter_calls'],hud['intercepted_blitter_payload_bytes'])==(1382,40980)
 ground=checked('ground-all-avr-checks.json');assert ground['fighters']==[1,2,3,5,6,4,7,8] and ground['players']==[0,1] and ground['byte_ages']==[0,255]
 blood=checked('blood-origin-avr-checks.json');assert blood['cases']==131072 and blood['checker_sha256']==digest(ROOT/'tools/check_blood_origin_avr.py')
 cpu=checked('cpu-combos-avr-checks.json');assert cpu['cases']==3180 and cpu['port_levels']==[0,1,2,3,255] and not cpu['difficulty_is_constant'] and cpu['failures_by_port_level']=={str(n):0 for n in (0,1,2,3,255)}
 assert cpu['checker_sha256']==digest(ROOT/'tools/check_cpu_combos_avr.py')
 plan=checked('cpu-plan-avr-checks.json');assert plan['cases']==224 and plan['failures']==[] and plan['checker_sha256']==digest(ROOT/'tools/check_cpu_plan_avr.py')
 assert ground['cases']==147456 and ground['repeated_queries_without_spi']==73728
 assert ground['checker_sha256']==digest(ROOT/'tools/check_ground_all_avr.py'),'Eight-fighter ground checker changed'
 # Historical storage comparisons provide additional migration evidence but
 # are not needed to reproduce behavior checks from a fresh current build.
 for name in ('runtime-rules-avr','storage-migration','shot-storage'):
  if (out/(name+'-checks.json')).exists():checked(name+'-checks.json')
 hsync=checked('hsync-mixer-checks.json');assert hsync['cases']==2592 and hsync['pwm_cycle_from_entry']==171 and hsync['hsync_body_cycles']==240 and hsync['samples_per_field']==262
 assert hsync['checker_sha256']==digest(ROOT/'tools/check_hsync_mixer.py')
 assert hsync['c_reference_sha256']==digest(ROOT/'tools/reference/audio_mixer.c')
 assert hsync['c_binding_sha256']==digest(ROOT/'tools/umk3_audio_reference.py')
 resampling=checked('audio-resampling-checks.json');assert resampling['sample_rate']==15734 and len(resampling['clips'])==111 and resampling['checker_sha256']==digest(ROOT/'tools/check_audio_resampling.py')
 stream=checked('all-sync-stream-checks.json');assert stream['all_sync_slots'] is True
 guard=checked('fixed-asm-checks.json');assert guard['assembly_bytes']==2478
 for name in ('audio-stream-checks.json','audio-run-stream-checks.json','flip-samples-avr-checks.json'):
  audio=json.loads((out/name).read_text());assert audio['passed'] and audio['rom_sha256']==sha
  if name=='flip-samples-avr-checks.json':
   clips=json.loads((out/'audio.json').read_text())['clips']
   assert audio['sfx_clips']==[93,94] and audio['decoded_samples'][1:]==[clips[i]['bytes']*4 for i in (93,94)],'Both flip samples must be decoded completely'
  checks[name]=dict(passed=True,uze_sha256=sha)
 samples=checked('run-samples-avr-checks.json');assert samples['sample_ids']==[75,76,78,79,80,81,82,83,84,85,40]
 for item in samples['reports']:
  part=json.loads((out/item['report']).read_text());assert part['passed'] and part['rom_sha256']==sha and part['sfx_clips']==item['sfx_clips']
  checks[item['report']]=dict(passed=True,uze_sha256=sha)
 voice=checked('wasted-voice-avr-checks.json');assert voice['cases']==192 and voice['checker_sha256']==digest(ROOT/'tools/check_wasted_voice_avr.py')
 samples=checked('wasted-samples-avr-checks.json');assert samples['sample_ids']==[109,110,111,112,115,116,117,118,119,120,121,122]
 assert samples['all_sync_slots'] and samples['checker_sha256']==digest(ROOT/'tools/check_wasted_samples_avr.py') and samples['consumer_checker_sha256']==digest(ROOT/'tools/check_psx_audio.py')
 for item in samples['reports']:
  part=checked(item['report']);assert part['rom_sha256']==sha and part['sfx_clips']==item['sfx_clips'] and part['all_sync_slots']
  clips=json.loads((out/'audio.json').read_text())['clips'];assert part['decoded_samples'][1:]==[clips[i]['bytes']*4 for i in item['sfx_clips']]
 slow=checked('loading-slow-checks.json');assert slow['sd_preset']['timing_selection_name']=='SLOW' and len(slow['retry_faults'])==4
 assert all(r['rule']['fired']>0 for r in slow['retry_faults'])
 samples=checked('jump-samples-avr-checks.json');assert samples['sample_ids']==[86,87,89,90,92]
 for item in samples['reports']:
  part=json.loads((out/item['report']).read_text());assert part['passed'] and part['rom_sha256']==sha and part['sfx_clips']==item['sfx_clips']
  checks[item['report']]=dict(passed=True,uze_sha256=sha)
 samples=checked('quick-samples-avr-checks.json');assert samples['sample_ids']==[95,96,97,98,101,102,103,104,107,108]
 for item in samples['reports']:
  part=json.loads((out/item['report']).read_text());assert part['passed'] and part['rom_sha256']==sha and part['sfx_clips']==item['sfx_clips']
  clips=json.loads((out/'audio.json').read_text())['clips'];assert part['decoded_samples'][1:]==[clips[i]['bytes']*4 for i in item['sfx_clips']]
  checks[item['report']]=dict(passed=True,uze_sha256=sha)
 env={**os.environ,'UMK3_CHECK_ASSETS':str(out)}
 r=subprocess.run([sys.executable,'-m','unittest','discover','-s','tools','-p','test_*.py'],cwd=ROOT,env=env,capture_output=True,text=True)
 log=r.stdout+r.stderr;(out/'source-tests.log').write_text(log);assert r.returncode==0,'Current source tests failed'
 count=re.search(r'Ran (\d+) tests',log);assert count
 package=dict(passed=True,uze_sha256=sha,standalone_file='UMK3.UZE',file_bytes=len(uze),payload_bytes=len(payload),padding_bytes=61440-len(rom),clean_build_sha256=digest(clean/'UMK3.UZE'),code_crc32=hex(zlib.crc32(rom)&0xffffffff))
 (out/'package-checks.json').write_text(json.dumps(package,indent=2)+'\n')
 report=dict(passed=True,goal_complete=False,full_gameplay_parity=False,uze_sha256=sha,
  scope='Explicit current-ROM gameplay, graphics, controls, audio and native AVR arithmetic matrix; independent full export is identical. Required reports match this ROM; gameplay checker source hashes are verified.',
  reports=checks,gameplay_scenario_count=sum(map(len,MATRIX)),source_test_count=int(count[1]),source_test_log='source-tests.log',package='package-checks.json',
  flash_bytes=build['flash_bytes'],static_sram_bytes=build['static_sram_bytes'],stack_headroom_bytes=build['stack_headroom_bytes'],
  remaining=build['unfinished_gameplay']+[g['description'] for g in known],known_runtime_gaps=known,physical_hardware_tested=False)
 (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
