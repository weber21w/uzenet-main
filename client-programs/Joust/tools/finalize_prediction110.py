"""Archive the verified standalone prediction orchestration conversion."""
from pathlib import Path
import hashlib,json,re,shutil
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom)
paired=read(n/'room110/result.json');attract=read(n/'attract110/result.json')
audio=read(n/'audio110/result.json');unit=read(n/'preview110-assembly.json');queue=read(n/'net_preview110-assembly.json')
assert unit['cases']==32768 and queue['cases']==65536 and queue['complete_network_state'] and queue['guarded_outputs'] and unit['full_ram_matches'] and unit['zero_register'] and unit['ordered_callbacks'] and unit['carry_preserved']
assert Path('/tmp/joust110-offline/JOUST78.elf').exists()
assert 'Host prediction motion and guard suites passed under ASan/UBSan' in Path('/tmp/joust110-host.log').read_text()
assert paired['rom_sha256']==attract['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry'])
assert all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps']) and paired['uart_errors']==0
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[x] for x in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2
assert audio['synth_effects_checked']==19
probes=[attract,*paired['stack_probes'],audio['True'],audio['False']]
for probe in probes:
 assert probe['stack_measured_from_main'] and probe['stack_guard']==16 and probe['stack_available']==176
 assert probe['untouched_stack']>=16 and probe['peak_stack']+probe['untouched_stack']==176
old=read(n/'iteration239-verification.json')
for name,want in old['shared_kernel_hashes_unchanged'].items():assert sha(Path('/mnt/c/uzebox-master/kernel')/name)==want
image=rom.read_bytes();assert image[61952:]==(n/'iteration239-build109/JOUST78.UZE').read_bytes()[61952:]
program=0;base=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:base=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+base+address:512+base+address+count]==r[4:4+count];program+=count
assert program==61338 and len(image)==187904
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2128','RAM tiles: 56','Stack space: 176'))
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust110-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust110-'+('video' if backend=='spi' else 'synth')+'.log').read_text()
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in t and 'pace_misses=0' in t and 'logic-field image-hold failures=0' in t
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1])))
 assert '56 additional sprite cells; all slots 0..55 referenced' in log
assert min(m['guard'] for m in metrics)>=16
dest=n/'iteration240-build110';dest.mkdir(exist_ok=True)
for p in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):
 shutil.copy2(p,dest/p.name)
for folder in ('room110','attract110','audio110'):shutil.copy2(n/folder/'result.json',dest/(folder+'-result.json'))
for name in ('build','video','attract','room','synth','audio','preview','net-preview','host','offline'):shutil.copy2('/tmp/joust110-'+name+'.log',dest/(name+'.log'))
shutil.copy2(n/'preview110-assembly.json',dest/'preview110-assembly.json')
shutil.copy2(n/'net_preview110-assembly.json',dest/'net_preview110-assembly.json')
for name in cases:shutil.copy2(n/(name+'_video_check.txt'),dest/(name+'_video_check.txt'))
shutil.copy2('/tmp/joust110-synth/maxpool_video_check.txt',dest/'synth_maxpool_video_check.txt')
for rel in ('README.md','docs/iteration_240_prediction_control_assembly.md','joust_prediction.c','joust_prediction.h','joust_net.c','tools/native_net_queries_avr.h','joust_frontend.c','tools/native_prediction_control_avr.S','tools/native_net_preview_avr.S','tests/native_preview_control_avr.c','tests/native_net_preview_avr.c','tools/check_preview_control_assembly.py','tools/check_net_preview_assembly.py','tools/build_native.py','default/Makefile','tools/stack_probe.py','tools/check_native_video.py','tests/native_video_headless.c','tools/check_joust_attract.py','tools/check_joust_room.py','tools/check_audio_runtime.py','tools/finalize_prediction110.py'):
 target=dest/'source'/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ROOT/rel,target)
report=dict(build=110,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,ram_tiles=56,fixed_sram=2128,stack_available=176,required_test_guard=16,attract=attract,paired=paired,audio=audio,unit=unit,queue=queue,preview_build_asm_bytes=352,preview_step_asm_bytes=382,net_preview_asm_bytes=138,native_prediction_assembly=True,offline_build_passed=True,host_frontend_passed=True,video_fields=sum(m['fields'] for m in metrics),metrics=metrics,worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),peak_stack=max([m['stack'] for m in metrics]+[p['peak_stack'] for p in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[p['untouched_stack'] for p in probes]),shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,appended_audio_and_scores_unchanged=True,fixture_address_wrapping_fixed=True,full_pool_source_pixel_verified=True,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in dest.rglob('*') if p.is_file()}
(n/'iteration240-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','ram_tiles','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
