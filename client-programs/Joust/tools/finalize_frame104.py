"""Archive verified frame/attract build 104 before pruning generated outputs."""
from pathlib import Path
import hashlib,json,re,shutil
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom);paired=read(n/'frame-room104/result.json');attract=read(n/'attract104-final/result.json');unit=read(n/'frame104-assembly.json')
assert paired['rom_sha256']==attract['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps']) and paired['uart_errors']==0
assert attract['two_ai_players'] and attract['wave']==20 and attract['initial_enemies']==6 and attract['peak_birds']>=8
assert all(attract[x] for x in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert unit['cases']==1024 and unit['full_ram_matches'] and unit['zero_register']
assert 'all four skills passed' in Path('/tmp/joust104-host.log').read_text()
assert Path('/tmp/joust104-offline/JOUST78.elf').exists()
old=read(n/'iteration233-verification.json')
for name,want in old['shared_kernel_hashes_unchanged'].items():assert sha(Path('/mnt/c/uzebox-master/kernel')/name)==want
image=rom.read_bytes();assert image[61952:]==(n/'iteration233-build103/JOUST78.UZE').read_bytes()[61952:]
program=0;base=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:base=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+base+address:512+base+address+count]==r[4:4+count];program+=count
assert program==61294 and len(image)==187904
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2128','RAM tiles: 54','Stack space: 240'))
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust104-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust104-'+('video' if backend=='spi' else 'synth')+'.log').read_text()
 if backend=='spi':log+='\n'+Path('/tmp/joust104-attract-video.log').read_text()
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in t and 'pace_misses=0' in t and 'logic-field image-hold failures=0' in t
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1])))
 assert '54 additional sprite cells; all slots 0..53 referenced' in log
assert 'attract wave20 peak_normal_birds=8 peak_admitted_birds=8' in (n/'attract_video_check.txt').read_text()
dest=n/'iteration234-build104';dest.mkdir(exist_ok=True)
for p in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'frame104-assembly.json',n/'frame-room104/result.json',n/'attract104-final/result.json',n/'attract_preview.png',n/'attract_video_check.txt'):
 shutil.copy2(p,dest/(p.parent.name+'-'+p.name if p.name=='result.json' else p.name))
for name in ('build','frame','video','attract-video','attract-final','room','host','synth','offline'):shutil.copy2('/tmp/joust104-'+name+'.log',dest/(name+'.log'))
for rel in ('README.md','docs/iteration_234_frame_assembly_and_attract.md','src/game.c','joust_frontend.c','joust_frontend.h','tools/native_frame_avr.S','tools/build_native.py','default/Makefile','tests/native_frame_avr.c','tests/joust_frontend_test.c','tests/native_video_headless.c','tools/check_frame_assembly.py','tools/check_joust_attract.py','tools/check_joust_ui.py','tools/check_native_video.py','tools/finalize_frame104.py'):
 target=dest/'source'/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ROOT/rel,target)
report=dict(build=104,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,ram_tiles=54,fixed_sram=2128,stack_available=240,frame_asm_bytes=40,attract_asm_bytes=72,frontend_gate_c_bytes=806,unit=unit,attract=attract,paired=paired,video_fields=sum(m['fields'] for m in metrics),metrics=metrics,worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),peak_rendering_stack=max(m['stack'] for m in metrics),shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,appended_audio_and_scores_unchanged=True,offline_build_passed=True,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in dest.rglob('*') if p.is_file()}
(n/'iteration234-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_rendering_stack')},indent=2))
