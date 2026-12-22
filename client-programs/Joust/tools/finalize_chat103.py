"""Preserve build-103 punctuation and rendering evidence; no publishing."""
from pathlib import Path
import hashlib,json,re,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom);paired=read(n/'chat-room103/result.json')
assert paired['rom_sha256']==digest and paired['matched_states']>=200
assert paired['authenticated_chat_received'] and paired['chat_glyphs_verified'] and paired['chat_final_next_consumed'] and paired['chat_bytes']==20
assert paired['uart_errors']==0 and all(paired['quit']) and paired['host_progress_preserved'] and paired['back_quit_menu']
assert rom.read_bytes()[61952:]==(n/'iteration232-build102/JOUST78.UZE').read_bytes()[61952:]
previous=read(n/'iteration232-verification.json')
for name,want in previous['shared_kernel_hashes_unchanged'].items():assert sha(Path('/mnt/c/uzebox-master/kernel')/name)==want
program=0;base=0;image=rom.read_bytes()
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:base=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+base+address:512+base+address+count]==r[4:4+count];program+=count
assert program==61234 and len(image)==187904
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2128','RAM tiles: 54','Stack space: 240'))
unit=read(n/'chat-assembly.json');coverage=read(n/'render-helpers63-assembly.json');visitors=read(n/'background-visitors76-assembly.json')
assert unit['decoder_cases']==105472 and unit['frame_op_cases']==131072 and coverage['cases']==35798 and visitors['cases']==143950
metrics=[];scenes='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title'.split()
for folder,backend,cases in ((n,'video',scenes),(Path('/tmp/joust103-synth'),'synth',['chat','maxpool'])):
 log=Path('/tmp/joust103-'+backend+'.log').read_text()
 for scene in cases:
  t=(folder/(scene+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in t and 'pace_misses=0' in t and 'logic-field image-hold failures=0' in t
  assert scene+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=scene,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1])))
 assert '54 additional sprite cells; all slots 0..53 referenced' in log
 assert 'chat raster rows=6344 prefix_mask=03ffffff pixel_hold_phases=9 mismatches=0' in log
dest=n/'iteration233-build103';dest.mkdir(exist_ok=True)
for p in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'chat-assembly.json',n/'render-helpers63-assembly.json',n/'background-visitors76-assembly.json',n/'partition38/result.json',n/'chat-room103/result.json'):
 target=dest/(p.parent.name+'-'+p.name if p.name=='result.json' else p.name);shutil.copy2(p,target)
for name in ('build','chat','coverage','visitors','partition','video','synth','room','offline'):shutil.copy2('/tmp/joust103-'+name+'.log',dest/(name+'.log'))
for rel in ('README.md','docs/iteration_233_chat_punctuation.md','tools/share_native_rows.py','tools/build_native.py','tools/native_background_visitors_avr.S','tools/native_sprite_coverage_avr.S','tools/native_chat_avr.S','joust_chat.c','joust_frontend.c','joust_native.c','default/Makefile','tests/native_render_helpers_avr.c','tests/native_partition_coverage_avr.c','tests/native_video_headless.c','tools/check_render_helpers_assembly.py','tools/check_background_visitors_assembly.py','tools/check_joust_room.py','tools/finalize_chat103.py'):
 target=dest/'source'/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ROOT/rel,target)
shutil.copy2(n/'kernel/joust_native_asset_banks.h',dest/'joust_native_asset_banks.h')
report=dict(build=103,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,ram_tiles=54,fixed_sram=2128,stack_available=240,table_bytes_saved=398,coverage_query_extra_cycles=20,video_fields=sum(m['fields'] for m in metrics),metrics=metrics,unit=unit,coverage=coverage,visitors=visitors,paired=paired,appended_audio_and_scores_unchanged=True,requires_firmware_patch='patches/firmware-dropin-chat.patch',shared_firmware_edited=False,private_emulator_firmware_patched=True,shared_kernel_hashes_unchanged=previous['shared_kernel_hashes_unchanged'],offline_build_passed=Path('/tmp/joust103-offline/JOUST78.elf').exists(),hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in dest.rglob('*') if p.is_file()}
(n/'iteration233-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(dict(rom_sha256=digest,flash_free=report['flash_free'],video_fields=report['video_fields'],matched_states=paired['matched_states']),indent=2))
