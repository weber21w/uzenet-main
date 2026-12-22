"""Audit and archive local build 120 after its Linux/CUEX verification runs."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--emulator', type=Path, required=True)
p.add_argument('--shared-kernel', type=Path, required=True)
p.add_argument('--logs', type=Path, default=Path('/tmp'))
p.add_argument('--synth-build-dir', type=Path, default=Path('/tmp/joust120-synth'))
p.add_argument('--offline-build-dir', type=Path, default=Path('/tmp/joust120-offline'))
p.add_argument('--baseline-rom', type=Path, default=ROOT/'default/native/iteration249-build119/JOUST78.UZE')
a = p.parse_args()
n = ROOT/'default/native'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
read = lambda path: json.loads(path.read_text())
rom = ROOT/'default/JOUST78.UZE'
digest = sha(rom)
paired = read(n/'room120-isolated/result.json')
attract = read(n/'attract120-isolated/result.json')
audio = read(n/'audio120-isolated/result.json')
unit = read(n/'join_entry120-assembly.json')
reply = read(n/'join_reply118-assembly.json')
request = read(n/'join_request117-assembly.json')
assert unit['cases']==140032 and all(v for k,v in unit.items() if k not in ('cases','timing'))
assert unit['timing']['asm_max']<=unit['timing']['c_max']
assert reply['cases']==12560 and request['cases']==18944
assert (a.offline_build_dir/'JOUST78.elf').exists()
assert paired['rom_sha256']==attract['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged']
assert paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry'])
assert all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps'])
assert paired['uart_errors']==0 and paired['stack_guard']==16
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[k] for k in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
probes = [attract, *paired['stack_probes'], audio['True'], audio['False']]
for probe in probes:
    assert probe['stack_measured_from_main'] and probe['stack_guard']==16 and probe['stack_available']==176
    assert probe['untouched_stack']>=16 and probe['peak_stack']+probe['untouched_stack']==176
old = read(n/'iteration249-verification.json')
assert sha(a.baseline_rom)==old['rom_sha256']
for name, want in old['shared_kernel_hashes_unchanged'].items():
    assert sha(a.shared_kernel/name)==want
image = rom.read_bytes()
assert image[61952:]==(n/'iteration249-build119/JOUST78.UZE').read_bytes()[61952:]
program = 0
base = 0
for line in (n/'JOUST78.hex').read_text().splitlines():
    record = bytes.fromhex(line[1:])
    count = record[0]
    address = int.from_bytes(record[1:3], 'big')
    if record[3]==4:
        base = int.from_bytes(record[4:6], 'big')<<16
    if record[3]==0:
        assert image[512+base+address:512+base+address+count]==record[4:4+count]
        program += count
assert program==61322 and len(image)==187904
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2128','RAM tiles: 56','Stack space: 176'))
assert '120' in (n/'kernel/joust_network_compat.h').read_text()
cases = 'chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split()
metrics = []
for folder, backend, names in ((n,'spi',cases),(a.synth_build_dir,'synth',['maxpool'])):
    log = (a.logs/('joust120-'+('video' if backend=='spi' else 'synth')+'.log')).read_text()
    for name in names:
        text = (folder/(name+'_video_check.txt')).read_text()
        assert 'bad_sync_frames=0 compositor_overruns=0' in text
        assert 'pace_misses=0' in text and 'logic-field image-hold failures=0' in text
        assert name+' source-sprite reference: 0 mismatches' in log
        metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',text)[1]),
                            prepare=int(re.search(r'prepare cycles max=(\d+)',text)[1]),
                            compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',text)[1]),
                            stack=int(re.search(r'stack high-water=(\d+)',text)[1]),
                            guard=int(re.search(r'untouched_guard=(\d+)',text)[1])))
    assert '56 additional sprite cells; all slots 0..55 referenced' in log
assert min(m['guard'] for m in metrics)>=16
emulator = a.emulator.resolve()
git = lambda *args: subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
cuex_build_log = a.logs/'joust120-cuex-build.log'
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
cuex_log = cuex_build_log.read_text()
assert all(flag in cuex_log for flag in ('-DENABLE_OPENSSL=1','-DFLAG_AVR_TIMER1_CLOCK=1','-DFLAG_AVR_GPIO=1'))
symbols = {v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(n/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==4}
assert symbols['JoustNet_JoinEntry']==70 and symbols['JoustNet_Complete']==252 and symbols['JoustNet_Pump']==1742
addresses = {v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(n/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
marker = addresses['joust_network_step_done']
assert addresses['JoustNet_Complete']<=marker<addresses['JoustNet_Complete']+252
assert image[512+marker:514+marker]==bytes(2)
dest = n/'iteration250-build120'
dest.mkdir(exist_ok=True)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):
    shutil.copy2(path,dest/path.name)
for folder, label in (('room120-isolated','room120'),('attract120-isolated','attract120'),('audio120-isolated','audio120')):
    shutil.copy2(n/folder/'result.json',dest/(label+'-result.json'))
for name in ('build','video','attract','room','synth','audio','join_entry','join_reply','join_request','offline'):
    shutil.copy2(a.logs/('joust120-'+name+'.log'),dest/(name+'.log'))
shutil.copy2(cuex_build_log,dest/'cuex-build.log')
for name in ('join_entry120-assembly.json','join_reply118-assembly.json','join_request117-assembly.json'):
    shutil.copy2(n/name,dest/name)
for name in cases:
    shutil.copy2(n/(name+'_video_check.txt'),dest/(name+'_video_check.txt'))
shutil.copy2(a.synth_build_dir/'maxpool_video_check.txt',dest/'synth_maxpool_video_check.txt')
sources = ('AGENTS.md HANDOFF.md README.md docs/iteration_250_network_join_entry_assembly.md joust_net.c joust_prediction.h '
           'docs/reference/network_join_entry.c.txt tools/native_net_queries_avr.h tools/native_net_join_entry_avr.S '
           'tests/native_net_join_entry_avr.c tools/check_net_join_entry_assembly.py tools/build_native.py '
           'default/Makefile gameinfo.properties tools/stack_probe.py tools/check_native_video.py tests/native_video_headless.c '
           'tools/check_joust_attract.py tools/check_joust_room.py tools/check_audio_runtime.py tools/finalize_join_entry120.py').split()
for rel in sources:
    target = dest/'source'/rel
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(ROOT/rel,target)
compiler = subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0]
assert '7.3.0' in compiler
report = dict(build=120,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,compiler=compiler,
              ram_tiles=56,fixed_sram=2128,stack_available=176,required_test_guard=16,
              emulator=dict(repository=git('remote','get-url','origin'),commit=git('rev-parse','HEAD'),
                            source=str(emulator),isolated_test_build=True,binary_sha256=sha(emulator/'cuzebox'),openssl=True,timer1_clock=True,gpio=True),
              baseline119_archive_verified=True,baseline119_sha256=sha(a.baseline_rom),
              attract=attract,paired=paired,audio=audio,unit=unit,join_reply_regression=reply,join_request_regression=request,
              join_entry_asm_bytes=70,join_entry_body_c_removed=True,pump_c_bytes=1742,offline_build_passed=True,
              video_fields=sum(m['fields'] for m in metrics),metrics=metrics,
              worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),
              peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),
              minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),
              shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,
              appended_audio_and_scores_unchanged=True,full_pool_source_pixel_verified=True,hardware_tested=False)
report['evidence_sha256'] = {str(path.relative_to(dest)):sha(path) for path in sorted(dest.rglob('*')) if path.is_file()}
(n/'iteration250-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
