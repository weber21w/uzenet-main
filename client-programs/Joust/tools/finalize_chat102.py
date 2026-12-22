"""Preserve verified build-102 evidence without publishing."""
from pathlib import Path
import json,hashlib,re,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom)
paired=read(n/'chat-room102-patched/result.json');sd=read(n/'chat-sd102/result.json')
assert paired['rom_sha256']==sd['rom_sha256']==digest
assert paired['authenticated_chat_received'] and paired['chat_final_next_consumed'] and paired['chat_glyphs_verified']
assert paired['matched_states']>=200 and paired['uart_errors']==0 and all(paired['quit'])
assert paired['back_quit_menu'] and paired['host_progress_preserved']
assert sd['sd_persistence'] and sd['reset_persistence'] and sd['eeprom_untouched'] and sd['audio_and_rom_untouched']
old=read(n/'iteration231-verification.json')
for name,want in old['shared_kernel_hashes_unchanged'].items():assert sha(Path('/mnt/c/uzebox-master/kernel')/name)==want
assert rom.read_bytes()[61952:]==(n/'iteration231-build101/JOUST78.UZE').read_bytes()[61952:]
program=0;base=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:base=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:
  assert rom.read_bytes()[512+base+address:512+base+address+count]==r[4:4+count];program+=count
assert program==61440 and len(rom.read_bytes())==187904
budget=(n/'sram_budget.txt').read_text()
assert all(x in budget for x in ('Fixed SRAM: 2128','RAM tiles: 54','Stack space: 240'))
unit=read(n/'chat-assembly.json');query=read(n/'net-queries98-assembly.json')
assert unit['decoder_cases']==105472 and unit['frame_op_cases']==131072 and query['cases']==132096
metrics=[]
for directory,backend,expected in ((n,'spi',17),(Path('/tmp/joust102-synth'),'synth',2)):
 cases=('chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title'.split() if backend=='spi' else ['chat','maxpool'])
 for scene in cases:
  text=(directory/(scene+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in text and 'pace_misses=0' in text and 'logic-field image-hold failures=0' in text
  metrics.append(dict(backend=backend,scene=scene,fields=int(re.search(r'frames=(\d+) bad_sync',text)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',text)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',text)[1]),stack=int(re.search(r'stack high-water=(\d+)',text)[1]),guard=int(re.search(r'untouched_guard=(\d+)',text)[1])))
 text=Path('/tmp/joust102-'+('video' if backend=='spi' else 'synth')+'.log').read_text()
 for scene in cases:assert scene+' source-sprite reference: 0 mismatches' in text
 assert '54 additional sprite cells; all slots 0..53 referenced' in text
assert 'chat raster rows=6344 prefix_mask=03ffffff pixel_hold_phases=9 mismatches=0' in Path('/tmp/joust102-synth.log').read_text()
report=dict(build=102,published=False,public_build=59,rom_sha256=digest,program_bytes=program,application_flash_free=0,ram_tiles=54,fixed_sram=2128,stack_available=240,stack_reserve=240,video_fields=sum(m['fields'] for m in metrics),scene_metrics=metrics,unit=unit,query=query,paired=paired,sd=sd,appended_tail_unchanged=True,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],hardware_tested=False,incoming_chat_only=True)
report.update(requires_firmware_patch='patches/firmware-dropin-chat.patch',shared_firmware_edited=False,private_emulator_firmware_patched=True,offline_build_passed=Path('/tmp/joust102-offline/JOUST78.elf').exists())
negative=Path('/tmp/joust102-room-verified.log').read_text()
assert 'Matching completed states: 192' in negative and 'AssertionError: (True, False, False)' in negative
report['unpatched_firmware_discards_chat']=True
dest=n/'iteration232-build102';dest.mkdir(exist_ok=True)
for p in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'sram_budget.txt',n/'video_config.h',n/'chat-assembly.json',n/'net-queries98-assembly.json'):shutil.copy2(p,dest/p.name)
for name in ('video','synth','room-patched','sd','chat','query','build'):
 p=Path('/tmp/joust102-'+name+'.log')
 if p.exists():shutil.copy2(p,dest/p.name)
for directory in ('chat-room102-patched','chat-sd102'):shutil.copy2(n/directory/'result.json',dest/(directory+'.json'))
shutil.copy2('/tmp/joust102-room-verified.log',dest/'unpatched-firmware-negative.log')
shutil.copy2(ROOT/'patches/firmware-dropin-chat.patch',dest/'firmware-dropin-chat.patch')
for relative in ('joust_chat.c','joust_chat.h','joust_frontend.c','joust_net.c','joust_net.h','joust_native.c','default/Makefile','tools/build_native.py','tools/native_chat_avr.S','tools/native_chat_raster_avr.inc','tools/native_score_raster.py','tools/native_net_queries_avr.S','tools/native_net_queries_avr.h','tests/native_chat_avr.c','tests/native_video_headless.c','tools/check_chat_assembly.py','tools/check_native_video.py','tools/check_joust_room.py','tools/build_chat_test_emulator.py','docs/iteration_232_chat_footer.md'):
 target=dest/'source'/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ROOT/relative,target)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in dest.rglob('*') if p.is_file()}
(n/'iteration232-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(dict(rom_sha256=digest,video_fields=report['video_fields'],worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),peak_stack=max(m['stack'] for m in metrics)),indent=2))
